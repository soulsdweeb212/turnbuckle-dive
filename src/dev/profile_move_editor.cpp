// The Profile Move Editor window (src/dev/profile_move_editor.h).
//
// What it lists: the entries of 0x1C7's move table that can be given another profile's move, each the own entry of a
// move (move_set_lead): by default the grapples, strikes, turnbuckle moves and dives (src/dev/move_entries.h), and
// with "All moves" the rest too (taunts, poses, counters). Each shows the move it holds now, with a field for its name
// and its move id beside it, and the profile it comes from. The names are the Move Viewer's (td-move-info.json,
// src/dev/move_info.h), kept by move id: a name given in either window shows in both, wherever the move is.
//
// What it changes: "From" offers the moves 0x1C7 can take in that entry (move_set_check): those of the same entry of
// other profiles, and those of the other entries of its group (move_set_group: a front grapple takes any front
// grapple's move with reversals, a weak A front grapple only a weak A one's, a special only the same special's), each
// entry under a heading of its own, the row's own first, with a field that finds a profile or a move. Only wrestlers'
// profiles are offered, and no strong B grapple of a profile whose B grapples make a combo. Choosing one gives 0x1C7
// that move (move_set_put), which is still refused when its hold finds no free hold entry; the window then says why.
// "Its own" puts 0x1C7's own move back. Each change is written to the file at once, with "entry" when the move comes
// from another entry than the key's:
//
//   "profiles": { "0x1C7": { "moves": { "0x012": { "from": "0x1B2" },
//                                       "0x003": { "from": "0x137", "entry": "0x017" } } } }
//
// Any other profile in the section is kept as it is, but only 0x1C7's moves change.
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

// The file's changes into the move set.
void LoadFile() {
    std::string problem;
    nlohmann::json file = ExtraFileRead(&problem);
    std::string key = Hex(MOVE_SET_PROFILE);

    if (!problem.empty()) {
        std::printf("profile move editor: %s; profile %s keeps its own moves\n", problem.c_str(), key.c_str());
        return;
    }
    if (!file.contains(kSection)) {
        return;
    }
    const nlohmann::json& profiles = file[kSection];

    if (!profiles.is_object()) {
        std::printf("profile move editor: its \"%s\" are not as the port writes them; profile %s keeps its own moves\n",
                    kSection, key.c_str());
        return;
    }
    for (const auto& item : profiles.items()) {
        if (item.key() != key) {
            std::printf("profile move editor: only the moves of profile %s can change; the file's %s is kept but not "
                        "used\n",
                        key.c_str(), item.key().c_str());
        }
    }
    if (!profiles.contains(key)) {
        return;
    }
    const nlohmann::json& profile = profiles[key];

    if (!profile.is_object() || !profile.contains("moves") || !profile["moves"].is_object()) {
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
            std::printf("profile move editor: the change of entry %s is not as the port writes it; left out\n",
                        item.key().c_str());
            continue;
        }
        move_set_add(lead, static_cast<uint16_t>(from), entry);
    }
}

// The move set into the file: 0x1C7's entry in the section, taken out when no move is given (and the section with it
// when nothing else is in it).
void SaveFile() {
    std::string problem;
    nlohmann::json file = ExtraFileRead(&problem);
    nlohmann::json section = file.contains(kSection) && file[kSection].is_object() ? file[kSection]
                                                                                    : nlohmann::json::object();
    nlohmann::json moves = nlohmann::json::object();

    for (int i = 0; i < move_set_count(); i++) {
        int lead, entry;
        uint16_t from;

        move_set_get(i, &lead, &from, &entry);
        nlohmann::json& change = moves[Hex(static_cast<unsigned>(lead))];

        change["from"] = Hex(from);
        if (entry != lead) {
            change["entry"] = Hex(static_cast<unsigned>(entry));
        }
    }
    if (moves.empty()) {
        section.erase(Hex(MOVE_SET_PROFILE));
    } else {
        nlohmann::json& profile = section[Hex(MOVE_SET_PROFILE)];

        if (!profile.is_object()) {
            profile = nlohmann::json::object(); // changed by hand into something else: written anew
        }
        profile["moves"] = moves;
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

class ProfileMoveEditorWindow : public Ship::GuiWindow {
  public:
    ProfileMoveEditorWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                            const std::shared_ptr<Ship::Window>& window)
        : Ship::GuiWindow(cvars, window, "gProfileMoveEditorShown", false, kProfileMoveEditorWindow, ImVec2(760, 560),
                          ImGuiWindowFlags_None),
          mCvars(cvars) {
    }

  protected:
    void UpdateElement() override {
    }

    void DrawElement() override {
        ImGui::TextWrapped("Gives profile 0x1C7 moves of other profiles, with the reversals that go with them and "
                           "their holds. An entry takes the move of the same entry, or of another entry of the same kind: a "
                           "front grapple any front grapple's with reversals, a weak A front grapple only a weak A "
                           "one's, a special only the same special's. Only character 0x20A (Giant-Stinger) fights with "
                           "0x1C7, so no other wrestler changes; Extra Characters puts him on a select page. A change "
                           "shows from the next match, and Show plays the move in the Move Viewer.");
        if (!move_set_readable()) {
            ImGui::TextWrapped("The profiles' moves can be read only when the game runs from its archive, as in the "
                               "player's launch; here profile 0x1C7 keeps its own moves.");
            return;
        }
        if (!ImGui::IsAnyItemActive()) {
            MoveInfoRefresh(); // names given in the Move Viewer since, or in td-move-info.json by hand
        }
        bool all = mCvars->GetInteger(kAllMovesSetting, 0) != 0;

        mFilter.Draw("Filter", 220.0f);
        ImGui::SameLine();
        if (ImGui::Checkbox("All moves", &all)) {
            mCvars->SetInteger(kAllMovesSetting, all ? 1 : 0);
            mCvars->Save();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(move_set_count() == 0);
        if (ImGui::Button("Put every move back")) {
            ImGui::OpenPopup("Put every move back?");
        }
        ImGui::EndDisabled();
        DrawPutBack();
        if (!mRefused.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kRed);
            ImGui::TextWrapped("%s", mRefused.c_str());
            ImGui::PopStyleColor();
        }
        DrawEntries(all);
    }

  private:
    // Asks before every move goes back, since the changes would be lost.
    void DrawPutBack() {
        if (!ImGui::BeginPopupModal("Put every move back?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            return;
        }
        ImGui::Text("Each of the %d entries given another profile's move gets 0x1C7's own move back.",
                    move_set_count());
        if (ImGui::Button("Put them back")) {
            move_set_clear();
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

    // Gives entry `lead` the move of profile `from`'s entry `entry` (`from` 0: its own back) and keeps the set in the
    // file.
    void Put(int lead, uint16_t from, int entry) {
        const char* why = move_set_put(lead, from, entry);

        if (why != nullptr) {
            mRefused = "Entry " + Hex(static_cast<unsigned>(lead)) + " keeps its move: " + why + ".";
            return;
        }
        mRefused.clear();
        SaveFile();
    }

    void DrawEntries(bool all) {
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
            EntryKind k = KindOf(entry, MOVE_SET_PROFILE);
            int fromEntry;
            uint16_t from = move_set_from(entry, &fromEntry);
            const char* problem = from != 0 ? move_set_problem(entry) : nullptr;
            uint16_t source = problem == nullptr ? from : 0; // whose move the entry holds: 0 for 0x1C7's own
            int sourceEntry = source != 0 ? fromEntry : entry;  // and in which of its entries
            std::string id = Hex(static_cast<unsigned>(entry));
            std::string move = MoveIn(source != 0 ? source : static_cast<uint16_t>(MOVE_SET_PROFILE), sourceEntry);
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
            DrawMove(entry, source != 0 ? source : static_cast<uint16_t>(MOVE_SET_PROFILE), sourceEntry);
            if (problem != nullptr) {
                ImGui::PushStyleColor(ImGuiCol_Text, kRed);
                ImGui::TextWrapped("Its own, as the move of profile 0x%03X's entry 0x%03X cannot be given: %s.", from,
                                   fromEntry, problem);
                ImGui::PopStyleColor();
            }
            ImGui::TableNextColumn();
            DrawFrom(entry, from, fromEntry);
            ImGui::TableNextColumn();
            if (ImGui::Button("Show")) {
                MoveViewerShow(MOVE_SET_PROFILE, entry);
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

    // The choice of where entry `entry`'s move comes from (now profile `from`'s entry `fromEntry`): 0x1C7 itself, or
    // a profile with a move 0x1C7 can take there, in the same entry or in another of its group (move_set_group). With a
    // group, each entry has a heading, the row's own first. The field at the top keeps the moves whose profile, move or
    // heading has what is typed.
    void DrawFrom(int entry, uint16_t from, int fromEntry) {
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
        if (ImGui::Selectable(("Its own: " + MoveIn(MOVE_SET_PROFILE, entry)).c_str(), from == 0) && from != 0) {
            Put(entry, 0, entry);
        }
        // What the list shows: the moves offered, each entry's after its heading, those the field keeps.
        struct Choice {
            int entry;
            uint16_t profile; // 0 for a heading
            std::string text;
        };
        std::vector<Choice> choices;

        for (int g = 0; g < count; g++) {
            EntryKind k = KindOf(group[g], MOVE_SET_PROFILE);
            std::string heading = Hex(group[g]) + " " + k.what + (group[g] == entry ? " (this entry)" : "");
            bool headingKept = mFind.PassFilter(heading.c_str());
            size_t first = choices.size();

            if (count > 1) {
                choices.push_back({ group[g], 0, heading });
            }
            for (uint16_t p = kFirstProfile; p <= kLastProfile; p += 3) {
                if (p == MOVE_SET_PROFILE || move_set_check(entry, p, group[g]) != nullptr) {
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
                                                       : "No other profile has a move 0x1C7 can take here.");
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
                    Put(entry, c.profile, c.entry);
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
    ImGuiTextFilter mFilter;
    ImGuiTextFilter mFind; // the field in the list under "From"
    std::string mRefused; // why the last move chosen could not be given, until the next choice
};

} // namespace

void AddProfileMoveEditorWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                                const std::shared_ptr<Ship::Window>& window) {
    move_set_start(D_80030570);
    LoadFile();
    window->GetGui()->AddGuiWindow(std::make_shared<ProfileMoveEditorWindow>(cvars, window));
}

} // namespace td
