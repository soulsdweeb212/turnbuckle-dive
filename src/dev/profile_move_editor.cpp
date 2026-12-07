// The Profile Move Editor window (src/dev/profile_move_editor.h).
//
// The edited move profiles (src/move_set.h): five profiles of the game, each played only by a character the original
// game never puts in a match, that the player can give moves of other profiles. "Use the edited move profiles" says
// whether the game gets them (off at first, so each can be set up first); the choice under it picks the one to edit.
// Each has a name, which Extra Characters shows in its "Move Profile" list, and a wrestler's profile it starts from: its
// values, moves and animations. All five start from Giant-Stinger's, 0x1C7 (0x1C7 its own): the four others are
// managers' and valets' profiles, whose own values keep a character outside the ring, and with a wrestler's it wrestles
// in the ring.
//
// What it lists: the entries of the move table that can be given another profile's move, each the own entry of a move
// (move_set_lead): by default the grapples, strikes, turnbuckle moves and dives (src/dev/move_entries.h), and with
// "All moves" the rest too (taunts, poses, counters). Each shows the move it holds now, with a field for its name and
// its move id beside it, and the profile it comes from. The names are the Move Viewer's (td-move-info.json,
// src/dev/move_info.h), kept by move id: a name given in either window shows in both, wherever the move is.
//
// What it changes: "From" offers the moves the entry can take (move_set_check): those of the same entry of other
// profiles, and those of the other entries of its group (move_set_group: a front grapple takes any front grapple's move
// with reversals, a weak A front grapple only a weak A one's, a special only the same special's), each entry under a
// heading of its own, the row's own first, with a field that finds a profile or a move. Only wrestlers' profiles are
// offered, and no strong B grapple where a combo is in the way. Choosing one gives the profile that move
// (move_set_put), which is still refused when its hold finds no free hold entry; the window then says why. "Its own"
// puts back the move of the profile it starts from. Each change is written to the file at once, the name only when
// there is one, the base only when it is not Giant-Stinger's ("base" left out), and "entry" when the move comes from
// another entry than the key's:
//
//   "profiles": { "0x152": { "name": "Big Man", "base": "0x1EE",
//                            "moves": { "0x012": { "from": "0x1B2" },
//                                       "0x003": { "from": "0x137", "entry": "0x017" } } } }
//
// A profile in the section that is none of the five is kept as it is, but not used. Whether they are on is a setting,
// "gProfileMoveEditor.Enabled", as Extra Characters keeps its own.
#include "profile_move_editor.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <imgui.h>
#include <nlohmann/json.hpp>

#include "ship/config/ConsoleVariable.h"
#include "ship/window/Window.h"
#include "ship/window/gui/Gui.h"
#include "ship/window/gui/GuiWindow.h"

extern "C" {
#include "game.h"
}
#include "extra_file.h"
#include "move_entries.h"
#include "move_info.h"
#include "move_set.h"
#include "move_viewer.h"

namespace td {
namespace {

constexpr const char* kSection = "profiles";
constexpr const char* kAllMovesSetting = "gProfileMoveEditor.AllMoves";
constexpr const char* kEnabledSetting = "gProfileMoveEditor.Enabled";
constexpr const char* kSlotSetting = "gProfileMoveEditor.Profile"; // the one shown, 0 to 4
constexpr uint16_t kFirstProfile = 0x12B; // the wrestlers' profiles: 0x12B, 0x12E, ... 0x20C
constexpr uint16_t kLastProfile = 0x20C;
const ImVec4 kRed(1.0f, 0.45f, 0.4f, 1.0f);

std::string Hex(unsigned v) {
    char text[16];

    std::snprintf(text, sizeof text, "0x%03X", v);
    return text;
}

// A number as the file writes it ("0x012"), or -1.
int ParseHex(const std::string& text) {
    if (text.size() < 3 || text[0] != '0' || (text[1] != 'x' && text[1] != 'X')) {
        return -1;
    }
    char* end = nullptr;
    long v = std::strtol(text.c_str() + 2, &end, 16);

    return end != nullptr && *end == 0 && v >= 0 && v <= 0xFFFF ? static_cast<int>(v) : -1;
}

// One profile of the file into slot `slot`: its name, its base and its changes.
void LoadProfile(int slot, const std::string& key, const nlohmann::json& profile) {
    if (!profile.is_object()) {
        std::printf("profile move editor: profile %s is not as the port writes it; it keeps the game's\n", key.c_str());
        return;
    }
    if (profile.contains("name") && profile["name"].is_string()) {
        move_set_set_name(slot, profile["name"].get<std::string>().c_str());
    }
    if (profile.contains("base")) {
        int base = profile["base"].is_string() ? ParseHex(profile["base"].get<std::string>()) : -1;

        if (base <= 0) {
            std::printf("profile move editor: the base of profile %s is not as the port writes it; left out\n",
                        key.c_str());
        } else {
            move_set_set_base(slot, static_cast<uint16_t>(base));
        }
    }
    if (!profile.contains("moves")) {
        return;
    }
    if (!profile["moves"].is_object()) {
        std::printf("profile move editor: the moves of profile %s are not as the port writes them; it keeps its own\n",
                    key.c_str());
        return;
    }
    for (const auto& item : profile["moves"].items()) {
        const nlohmann::json& change = item.value();
        int lead = ParseHex(item.key());
        int from = change.is_object() && change.contains("from") && change["from"].is_string()
                       ? ParseHex(change["from"].get<std::string>())
                       : -1;
        int entry = !change.is_object() || !change.contains("entry") ? lead // the same entry
                    : change["entry"].is_string()                       ? ParseHex(change["entry"].get<std::string>())
                                                                        : -1;

        if (lead < 0 || from <= 0 || entry < 0) {
            std::printf("profile move editor: the change of entry %s of profile %s is not as the port writes it; left "
                        "out\n",
                        item.key().c_str(), key.c_str());
            continue;
        }
        move_set_add(slot, lead, static_cast<uint16_t>(from), entry);
    }
}

// The file's profiles into the edited move profiles.
void LoadFile() {
    std::string problem;
    nlohmann::json file = ExtraFileRead(&problem);

    if (!problem.empty()) {
        std::printf("profile move editor: %s; the edited move profiles keep the game's\n", problem.c_str());
        return;
    }
    if (!file.contains(kSection)) {
        return;
    }
    const nlohmann::json& profiles = file[kSection];

    if (!profiles.is_object()) {
        std::printf("profile move editor: its \"%s\" are not as the port writes them; the edited move profiles keep "
                    "the game's\n",
                    kSection);
        return;
    }
    for (const auto& item : profiles.items()) {
        int profile = ParseHex(item.key());
        int slot = profile > 0 ? move_set_slot_of_profile(static_cast<uint16_t>(profile)) : -1;

        if (slot < 0) {
            std::printf("profile move editor: %s is none of the profiles that can be edited; the file keeps it, but it "
                        "is not used\n",
                        item.key().c_str());
            continue;
        }
        LoadProfile(slot, item.key(), item.value());
    }
}

// The edited move profiles into the file: each that has a name, a base other than 0x1C7 or a move given, and none
// of the others (the section is taken out when nothing is in it).
void SaveFile() {
    std::string problem;
    nlohmann::json file = ExtraFileRead(&problem);
    nlohmann::json section = file.contains(kSection) && file[kSection].is_object() ? file[kSection]
                                                                                    : nlohmann::json::object();

    for (int slot = 0; slot < MOVE_SET_SLOTS; slot++) {
        uint16_t own = move_set_profile(slot);
        uint16_t base = move_set_base(slot);
        std::string key = Hex(own);
        nlohmann::json moves = nlohmann::json::object();

        for (int i = 0; i < move_set_count(slot); i++) {
            int lead, entry;
            uint16_t from;

            move_set_get(slot, i, &lead, &from, &entry);
            nlohmann::json& change = moves[Hex(static_cast<unsigned>(lead))];

            change["from"] = Hex(from);
            if (entry != lead) {
                change["entry"] = Hex(static_cast<unsigned>(entry));
            }
        }
        bool named = move_set_name(slot)[0] != 0;
        bool based = base != MOVE_SET_DEFAULT_BASE;

        if (!named && !based && moves.empty()) {
            section.erase(key);
            continue;
        }
        nlohmann::json& profile = section[key];

        if (!profile.is_object()) {
            profile = nlohmann::json::object(); // changed by hand into something else: written anew
        }
        if (named) {
            profile["name"] = move_set_name(slot);
        } else {
            profile.erase("name");
        }
        if (based) {
            profile["base"] = Hex(base);
        } else {
            profile.erase("base");
        }
        if (!moves.empty()) {
            profile["moves"] = moves;
        } else {
            profile.erase("moves");
        }
    }
    ExtraFileWrite(kSection, section.empty() ? nlohmann::json() : section);
}

// A move as the window names it: the name given to it here or in the Move Viewer, else its move id.
std::string MoveName(uint16_t move) {
    const MoveInfo* info = FindMoveInfo(move);

    return info != nullptr && !info->name.empty() ? info->name : "move " + Hex(move);
}

// The move in entry `entry` of profile `profile`'s own table, by name; "(no move)" for none.
std::string MoveIn(uint16_t profile, int entry) {
    uint16_t move;

    return move_set_move_id(profile, entry, &move) ? MoveName(move) : "(no move)";
}

// A profile of the five as the window names it: its number and characters, and the name given to it.
std::string SlotLabel(int slot) {
    std::string label = MoveViewerProfileName(move_set_profile(slot));
    const char* name = move_set_name(slot);

    if (name[0] != 0) {
        label += std::string(" - ") + name;
    }
    return label;
}

class ProfileMoveEditorWindow : public Ship::GuiWindow {
  public:
    ProfileMoveEditorWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                            const std::shared_ptr<Ship::Window>& window)
        : Ship::GuiWindow(cvars, window, "gProfileMoveEditorShown", false, kProfileMoveEditorWindow, ImVec2(760, 600),
                          ImGuiWindowFlags_None),
          mCvars(cvars) {
    }

  protected:
    void UpdateElement() override {
    }

    void DrawElement() override {
        ImGui::TextWrapped("Edits five profiles, each played only by a character the game never puts in a match. Each "
                           "starts from Giant-Stinger's profile, or another wrestler's (its values, moves and "
                           "animations), so a manager or valet that plays one wrestles in the ring, and takes moves of "
                           "other profiles, with the reversals that go with them and their holds. An entry takes the "
                           "move of the same entry, or of another entry of the same kind: a front grapple any front "
                           "grapple's with reversals, a weak A front grapple only a weak A one's, a special only the "
                           "same special's. Extra Characters can give one you changed to a character in a place "
                           "(\"Move Profile\"). A change shows from the next match, and Show plays the move in the Move "
                           "Viewer.");
        bool on = move_set_enabled() != 0;

        if (ImGui::Checkbox("Use the edited move profiles", &on)) {
            move_set_enable(on ? 1 : 0);
            mCvars->SetInteger(kEnabledSetting, on ? 1 : 0);
            mCvars->Save();
        }
        if (!on) {
            ImGui::SameLine();
            ImGui::TextDisabled("Off: the game plays these profiles as it has them.");
        }
        if (!move_set_readable()) {
            ImGui::TextWrapped("The profiles' moves can be read only when the game runs from its archive, as in the "
                               "player's launch; here every profile keeps the game's moves.");
            return;
        }
        if (!ImGui::IsAnyItemActive()) {
            MoveInfoRefresh(); // names given in the Move Viewer since, or in td-move-info.json by hand
        }
        int slot = std::clamp(mCvars->GetInteger(kSlotSetting, 0), 0, MOVE_SET_SLOTS - 1);

        DrawSlotChoice(slot);
        DrawName(slot);
        DrawBase(slot);
        const char* problem = move_set_base_problem(slot);

        if (problem != nullptr) {
            ImGui::PushStyleColor(ImGuiCol_Text, kRed);
            ImGui::TextWrapped("It keeps the game's profile: %s.", problem);
            ImGui::PopStyleColor();
        }
        bool all = mCvars->GetInteger(kAllMovesSetting, 0) != 0;

        ImGui::Separator();
        mFilter.Draw("Filter", 220.0f);
        ImGui::SameLine();
        if (ImGui::Checkbox("All moves", &all)) {
            mCvars->SetInteger(kAllMovesSetting, all ? 1 : 0);
            mCvars->Save();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(move_set_count(slot) == 0);
        if (ImGui::Button("Put every move back")) {
            ImGui::OpenPopup("Put every move back?");
        }
        ImGui::EndDisabled();
        DrawPutBack(slot);
        if (!mRefused.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kRed);
            ImGui::TextWrapped("%s", mRefused.c_str());
            ImGui::PopStyleColor();
        }
        DrawEntries(slot, all);
    }

  private:
    // Which of the five the window edits.
    void DrawSlotChoice(int slot) {
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 30);
        if (!ImGui::BeginCombo("Profile", SlotLabel(slot).c_str())) {
            return;
        }
        for (int s = 0; s < MOVE_SET_SLOTS; s++) {
            ImGui::PushID(s);
            if (ImGui::Selectable(SlotLabel(s).c_str(), s == slot) && s != slot) {
                mCvars->SetInteger(kSlotSetting, s);
                mCvars->Save();
                mRefused.clear();
                mNameEditing = false;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    // Its name: what Extra Characters shows for it. Kept when the field is left.
    void DrawName(int slot) {
        if (!mNameEditing || mNameSlot != slot) {
            std::snprintf(mName, sizeof mName, "%s", move_set_name(slot));
            mNameSlot = slot;
        }
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
        ImGui::InputTextWithHint("Name", "a name for this profile", mName, sizeof mName);
        if (ImGui::IsItemActivated()) {
            mNameEditing = true;
        }
        if (ImGui::IsItemDeactivated()) {
            mNameEditing = false;
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                move_set_set_name(slot, mName);
                SaveFile();
            }
        }
    }

    // The wrestler's profile it starts from: Giant-Stinger's at first (0x1C7's own for 0x1C7), or another wrestler's.
    // The managers' and valets' own are never offered: their values keep a character outside the ring.
    static std::string DefaultBaseLabel(int slot) {
        return slot == 0 ? "its own (" + Hex(MOVE_SET_DEFAULT_BASE) + ")"
                         : "Giant-Stinger's (" + Hex(MOVE_SET_DEFAULT_BASE) + ")";
    }

    void DrawBase(int slot) {
        uint16_t own = move_set_profile(slot);
        uint16_t base = move_set_base(slot);
        std::string preview = base == MOVE_SET_DEFAULT_BASE ? DefaultBaseLabel(slot)
                              : base == 0                   ? std::string("(none)")
                                                            : MoveViewerProfileName(base);

        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 30);
        bool open = ImGui::BeginCombo("Starts from", preview.c_str());

        ImGui::SetItemTooltip("Its values (speed, class, abilities, run-ins), moves and animations, which the moves\n"
                              "below change. Another starting profile keeps the moves given here.");
        if (!open) {
            return;
        }
        if (ImGui::Selectable(DefaultBaseLabel(slot).c_str(), base == MOVE_SET_DEFAULT_BASE) &&
            base != MOVE_SET_DEFAULT_BASE) {
            SetBase(slot, MOVE_SET_DEFAULT_BASE);
        }
        ImGui::SetItemTooltip("Giant-Stinger is Turnbuckle Dive's name for 0x20A, a wrestler the game never offers or\n"
                              "names (Extra Characters, **). Its profile is a complete wrestler's, so a manager or\n"
                              "valet that starts from it wrestles in the ring.");
        for (uint16_t p = kFirstProfile; p <= kLastProfile; p += 3) {
            if (p == own || p == MOVE_SET_DEFAULT_BASE || move_set_base_check(p) != nullptr) {
                continue;
            }
            ImGui::PushID(p);
            if (ImGui::Selectable(MoveViewerProfileName(p).c_str(), p == base) && p != base) {
                SetBase(slot, p);
            }
            if (p == base && ImGui::IsWindowAppearing()) {
                ImGui::SetScrollHereY();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    void SetBase(int slot, uint16_t base) {
        move_set_set_base(slot, base);
        mRefused.clear();
        SaveFile();
    }

    // Asks before every move goes back, since the changes would be lost.
    void DrawPutBack(int slot) {
        if (!ImGui::BeginPopupModal("Put every move back?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            return;
        }
        ImGui::Text("Each of the %d entries given another profile's move gets the move of the profile it starts from "
                    "back.",
                    move_set_count(slot));
        if (ImGui::Button("Put them back")) {
            move_set_clear(slot);
            SaveFile();
            mRefused.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Keep them")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    // Gives entry `lead` the move of profile `from`'s entry `entry` (`from` 0: its own back) and keeps the profiles in
    // the file.
    void Put(int slot, int lead, uint16_t from, int entry) {
        const char* why = move_set_put(slot, lead, from, entry);

        if (why != nullptr) {
            mRefused = "Entry " + Hex(static_cast<unsigned>(lead)) + " keeps its move: " + why + ".";
            return;
        }
        mRefused.clear();
        SaveFile();
    }

    void DrawEntries(int slot, bool all) {
        uint16_t base = move_set_base(slot);

        if (!ImGui::BeginTable("entries", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
            return;
        }
        ImGui::TableSetupColumn("Entry", ImGuiTableColumnFlags_WidthFixed, 44.0f);
        ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthFixed, 76.0f);
        ImGui::TableSetupColumn("What it is", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Move", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("From", ImGuiTableColumnFlags_WidthFixed, 250.0f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 44.0f);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        for (int entry = 0; entry < MOVE_SET_ENTRIES; entry++) {
            if (move_set_lead(entry) != entry) {
                continue;
            }
            EntryKind k = KindOf(entry, base);
            int fromEntry;
            uint16_t from = move_set_from(slot, entry, &fromEntry);
            const char* problem = from != 0 ? move_set_problem(slot, entry) : nullptr;
            uint16_t source = problem == nullptr ? from : 0; // whose move the entry holds: 0 for the base's own
            int sourceEntry = source != 0 ? fromEntry : entry;  // and in which of its entries
            std::string id = Hex(static_cast<unsigned>(entry));
            std::string move = MoveIn(source != 0 ? source : base, sourceEntry);
            std::string origin = source != 0 ? MoveViewerProfileName(source) : "";

            if (!all && !Listed(k.kind) && from == 0) {
                continue;
            }
            if (mFilter.IsActive() && !mFilter.PassFilter(id.c_str()) && !mFilter.PassFilter(k.what) &&
                !mFilter.PassFilter(kKindNames[k.kind]) && !mFilter.PassFilter(move.c_str()) &&
                !mFilter.PassFilter(origin.c_str())) {
                continue;
            }
            ImGui::PushID(entry);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(id.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kKindNames[k.kind]);
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", k.what);
            ImGui::TableNextColumn();
            DrawMove(entry, source != 0 ? source : base, sourceEntry);
            if (problem != nullptr) {
                ImGui::PushStyleColor(ImGuiCol_Text, kRed);
                ImGui::TextWrapped("Its own, as the move of profile 0x%03X's entry 0x%03X cannot be given: %s.", from,
                                   fromEntry, problem);
                ImGui::PopStyleColor();
            }
            ImGui::TableNextColumn();
            DrawFrom(slot, entry, from, fromEntry);
            ImGui::TableNextColumn();
            if (ImGui::Button("Show")) {
                MoveViewerShow(move_set_profile(slot), entry);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    // The move entry `entry` holds now, the one in entry `sourceEntry` of profile `profile`'s table: a field for its
    // name, and its move id. What is typed is kept when the field is left (td-move-info.json, as the Move Viewer keeps
    // it, with the move's notes as they are).
    void DrawMove(int entry, uint16_t profile, int sourceEntry) {
        uint16_t move;
        char id[16];

        if (!move_set_move_id(profile, sourceEntry, &move)) {
            ImGui::TextDisabled("(no move)");
            return;
        }
        if (!MoveInfoProblem().empty()) {
            ImGui::TextWrapped("%s", MoveName(move).c_str()); // the file cannot be used: no names, none written
            return;
        }
        NameField& field = mNames[entry];

        if (!field.editing) {
            const MoveInfo* info = FindMoveInfo(move);

            std::snprintf(field.text, sizeof field.text, "%s", info != nullptr ? info->name.c_str() : "");
            field.move = move;
        }
        std::snprintf(id, sizeof id, "0x%03X", move);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(id).x -
                                ImGui::GetStyle().ItemSpacing.x);
        ImGui::InputTextWithHint("##name", "a name for this move", field.text, sizeof field.text);
        if (ImGui::IsItemActivated()) {
            field.editing = true;
        }
        if (ImGui::IsItemDeactivated()) {
            field.editing = false;
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                const MoveInfo* info = FindMoveInfo(field.move);

                SetMoveInfo(field.move, { field.text, info != nullptr ? info->notes : std::string() });
            }
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", id);
    }

    // The choice of where entry `entry`'s move comes from (now profile `from`'s entry `fromEntry`): its own (the
    // base's), or a profile with a move it can take there, in the same entry or in another of its group
    // (move_set_group). With a group, each entry has a heading, the row's own first. The field at the top keeps the
    // moves whose profile, move or heading has what is typed.
    void DrawFrom(int slot, int entry, uint16_t from, int fromEntry) {
        uint16_t base = move_set_base(slot);
        std::string preview = from == 0 ? std::string("Its own") : MoveViewerProfileName(from);

        if (from != 0 && fromEntry != entry) {
            preview += ", " + Hex(static_cast<unsigned>(fromEntry));
        }
        uint16_t group[16];
        int count = std::min(move_set_group(entry, group, 16), 16);

        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SetNextWindowSizeConstraints(ImVec2(count > 1 ? 520.0f : 0.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
        bool open = ImGui::BeginCombo("##from", preview.c_str());

        if (!open && from != 0) {
            // The whole of it, which the column may cut: the profile, and the entry with what it is.
            ImGui::SetItemTooltip("From %s, its entry 0x%03X: %s", MoveViewerProfileName(from).c_str(), fromEntry,
                                  KindOf(fromEntry, from).what);
        }
        if (!open) {
            return;
        }
        bool appearing = ImGui::IsWindowAppearing();

        if (appearing) {
            mFind.Clear();
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##find", "find a profile or a move", mFind.InputBuf,
                                     IM_ARRAYSIZE(mFind.InputBuf))) {
            mFind.Build();
        }
        if (ImGui::Selectable(("Its own: " + MoveIn(base, entry)).c_str(), from == 0) && from != 0) {
            Put(slot, entry, 0, entry);
        }
        // What the list shows: the moves offered, each entry's after its heading, those the field keeps.
        struct Choice {
            int entry;
            uint16_t profile; // 0 for a heading
            std::string text;
        };
        std::vector<Choice> choices;

        for (int g = 0; g < count; g++) {
            EntryKind k = KindOf(group[g], base);
            std::string heading = Hex(group[g]) + " " + k.what + (group[g] == entry ? " (this entry)" : "");
            bool headingKept = mFind.PassFilter(heading.c_str());
            size_t first = choices.size();

            if (count > 1) {
                choices.push_back({ group[g], 0, heading });
            }
            for (uint16_t p = kFirstProfile; p <= kLastProfile; p += 3) {
                if (move_set_check(slot, entry, p, group[g]) != nullptr) {
                    continue;
                }
                std::string text = MoveViewerProfileName(p) + ": " + MoveIn(p, group[g]);

                if (headingKept || mFind.PassFilter(text.c_str())) {
                    choices.push_back({ group[g], p, text });
                }
            }
            if (count > 1 && choices.size() == first + 1) {
                choices.pop_back(); // a heading with nothing under it
            }
        }
        if (choices.empty()) {
            ImGui::TextDisabled("%s", mFind.IsActive() ? "No move has that."
                                                       : "No other profile has a move it can take here.");
            ImGui::EndCombo();
            return;
        }
        float rows = 0.0f;

        for (const Choice& c : choices) {
            rows += c.profile == 0 ? ImGui::GetFrameHeightWithSpacing() : ImGui::GetTextLineHeightWithSpacing();
        }
        float height =
            std::min(rows, ImGui::GetTextLineHeightWithSpacing() * 18.0f) + ImGui::GetStyle().WindowPadding.y;

        if (ImGui::BeginChild("##choices", ImVec2(0.0f, height))) {
            for (const Choice& c : choices) {
                if (c.profile == 0) {
                    ImGui::SeparatorText(c.text.c_str());
                    continue;
                }
                bool chosen = from == c.profile && fromEntry == c.entry;

                ImGui::PushID(c.entry * 0x1000 + c.profile);
                if (ImGui::Selectable(c.text.c_str(), chosen) && !chosen) {
                    Put(slot, entry, c.profile, c.entry);
                    ImGui::CloseCurrentPopup();
                }
                if (chosen && appearing) {
                    ImGui::SetScrollHereY();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::EndCombo();
    }

    // An entry's name field: what it shows, the move it names, and whether it is being typed into (then what is typed
    // stays until the field is left).
    struct NameField {
        char text[96] = "";
        uint16_t move = 0;
        bool editing = false;
    };

    std::shared_ptr<Ship::ConsoleVariable> mCvars;
    NameField mNames[MOVE_SET_ENTRIES];
    char mName[MOVE_SET_NAME] = ""; // the profile's name field, and the slot it shows, while it is typed into
    int mNameSlot = -1;
    bool mNameEditing = false;
    ImGuiTextFilter mFilter;
    ImGuiTextFilter mFind; // the field in the list under "From"
    std::string mRefused; // why the last move chosen could not be given, until the next choice
};

} // namespace

void AddProfileMoveEditorWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                                const std::shared_ptr<Ship::Window>& window) {
    move_set_start(D_80030570);
    move_set_enable(cvars->GetInteger(kEnabledSetting, 0) != 0 ? 1 : 0);
    LoadFile();
    window->GetGui()->AddGuiWindow(std::make_shared<ProfileMoveEditorWindow>(cvars, window));
}

} // namespace td
