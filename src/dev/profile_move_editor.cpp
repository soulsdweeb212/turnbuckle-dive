// The Profile Move Editor window (src/dev/profile_move_editor.h).
//
// What it lists: the entries of 0x1C7's move table that can be given another profile's move, each the own entry of a
// move (move_set_lead): by default the grapples, strikes, turnbuckle moves and dives (src/dev/move_entries.h), and
// with "All moves" the rest too (taunts, poses, counters). Each shows the move it holds now, with a field for its name
// and its move id beside it, and the profile it comes from. The names are the Move Viewer's (td-move-info.json,
// src/dev/move_info.h), kept by move id: a name given in either window shows in both, wherever the move is.
//
// What it changes: "From" offers each profile whose table has a move in that entry that 0x1C7 can take
// (move_set_check): only wrestlers' profiles, and no strong B grapple of a profile whose B grapples make a combo.
// Choosing one gives 0x1C7 that move (move_set_put), which is still refused when its hold finds no free hold entry;
// the window then says why. "Its own" puts 0x1C7's own move back. Each change is written to the file at once:
//
//   "profiles": { "0x1C7": { "moves": { "0x012": { "from": "0x1B2" } } } }
//
// Any other profile in the section is kept as it is, but only 0x1C7's moves change.
#include "profile_move_editor.h"

#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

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

        if (lead < 0 || from <= 0) {
            std::printf("profile move editor: the change of entry %s is not as the port writes it; left out\n",
                        item.key().c_str());
            continue;
        }
        move_set_add(lead, static_cast<uint16_t>(from));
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
        int lead;
        uint16_t from;

        move_set_get(i, &lead, &from);
        moves[Hex(static_cast<unsigned>(lead))]["from"] = Hex(from);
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
        ImGui::TextWrapped("Gives profile 0x1C7 moves of other profiles, each in the entry it has there, with the "
                           "reversals that go with it and its hold. Only character 0x20A (Giant-Stinger) fights with "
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

    // Gives entry `lead` profile `from`'s move (0: its own back) and keeps the set in the file.
    void Put(int lead, uint16_t from) {
        const char* why = move_set_put(lead, from);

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
        ImGui::TableSetupColumn("From", ImGuiTableColumnFlags_WidthFixed, 220.0f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 44.0f);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        for (int entry = 0; entry < MOVE_SET_ENTRIES; entry++) {
            if (move_set_lead(entry) != entry) {
                continue;
            }
            EntryKind k = KindOf(entry, MOVE_SET_PROFILE);
            uint16_t from = move_set_from(entry);
            const char* problem = from != 0 ? move_set_problem(entry) : nullptr;
            uint16_t source = problem == nullptr ? from : 0; // whose move the entry holds: 0 for 0x1C7's own
            std::string id = Hex(static_cast<unsigned>(entry));
            std::string move = MoveIn(source != 0 ? source : static_cast<uint16_t>(MOVE_SET_PROFILE), entry);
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
            DrawMove(entry, source != 0 ? source : static_cast<uint16_t>(MOVE_SET_PROFILE));
            if (problem != nullptr) {
                ImGui::PushStyleColor(ImGuiCol_Text, kRed);
                ImGui::TextWrapped("Its own, as profile 0x%03X's cannot be given: %s.", from, problem);
                ImGui::PopStyleColor();
            }
            ImGui::TableNextColumn();
            DrawFrom(entry, from);
            ImGui::TableNextColumn();
            if (ImGui::Button("Show")) {
                MoveViewerShow(MOVE_SET_PROFILE, entry);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    // The move entry `entry` holds now, the one in profile `profile`'s table: a field for its name, and its move id.
    // What is typed is kept when the field is left (td-move-info.json, as the Move Viewer keeps it, with the move's
    // notes as they are).
    void DrawMove(int entry, uint16_t profile) {
        uint16_t move;
        char id[16];

        if (!move_set_move_id(profile, entry, &move)) {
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

    // The choice of where entry `entry`'s move comes from: 0x1C7 itself, or a profile that has a move there.
    void DrawFrom(int entry, uint16_t from) {
        std::string preview = from != 0 ? MoveViewerProfileName(from) : "Its own";

        ImGui::SetNextItemWidth(-FLT_MIN);
        if (!ImGui::BeginCombo("##from", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
            return;
        }
        if (ImGui::Selectable(("Its own: " + MoveIn(MOVE_SET_PROFILE, entry)).c_str(), from == 0) && from != 0) {
            Put(entry, 0);
        }
        for (uint16_t p = kFirstProfile; p <= kLastProfile; p += 3) {
            if (p == MOVE_SET_PROFILE || move_set_check(entry, p) != nullptr) {
                continue;
            }
            ImGui::PushID(p);
            if (ImGui::Selectable((MoveViewerProfileName(p) + ": " + MoveIn(p, entry)).c_str(), from == p) &&
                from != p) {
                Put(entry, p);
            }
            ImGui::PopID();
        }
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
