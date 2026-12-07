// The Extra Characters window (src/dev/extra_characters_window.h).
//
// What it keeps where:
// - The settings file (turnbuckle-dive.cfg.json): gExtraCharacters.Enabled, 1 when the places are in use, and
//   gExtraCharacters.Place1 to Place10, the character id in each place, 0 for none: places 1 to 4 are on nWo Red, 5 to
//   7 on EWF, 8 to 10 on DAW.
// - td-extra-characters.json, beside it, its "characters" section (src/dev/extra_file.h): what the user changed of
//   each character (its name, height and weight, the wrestler it borrows its moves from, the character whose head
//   it wears) and the costumes the game's Costume Change
//   menu gave it, which the save has no room for (port.h, port_extra_costumes_changed): for each costume its long and
//   short names and its look, the four values the save keeps of a costume, as hexadecimal digits. A name's byte past ~
//   (a symbol of the menu's keyboard) is written \xHH, as is a backslash. An entry left out, or a text left empty,
//   means the character's default. Deleting the file gives every character its defaults back. The file holds only the
//   user's own text and choices.
// A change takes effect between two of the game's frames while the menus run (ExtraCharactersGameFrame); during a
// match it waits until the match ends, because a match looks the name entries up as it goes.
//
// The stand-ins (extra_stand_in: 0x806, 0x807, 0x903, 0x904, 0x905), whose names in the game's data are of someone
// they do not show, have a * after their names wherever the window lists them, and a note saying who each one is.
// Giant-Stinger (0x20A), whose name is Turnbuckle Dive's, has ** and a footnote saying why (kGiantStingerNote), which
// its section shows too.
#include "extra_characters_window.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>

#include <imgui.h>
#include <nlohmann/json.hpp>

#include "ship/config/ConsoleVariable.h"
#include "ship/window/Window.h"
#include "ship/window/gui/Gui.h"
#include "ship/window/gui/GuiWindow.h"

#include "extra_file.h"
#include "move_set.h"

extern "C" {
#include "extra_characters.h"
#include "game_vars.h"
}

namespace td {

namespace {

constexpr const char* kEnabled = "gExtraCharacters.Enabled";

// Giant-Stinger: the game has no name for 0x20A, so its name is the user's (2026-12-03). The window marks it with **.
constexpr uint16_t kGiantStinger = 0x20A;
constexpr const char* kGiantStingerNote =
    "** Giant-Stinger is Turnbuckle Dive's name for 0x20A, a wrestler the game never offers or names: Sting's head "
    "model with The Giant's single-arm singlet. A complete-ish wrestler with a look and profile of its own (0x1C7), it "
    "was the template Extra Characters began with, and the edited move profiles start from its profile.";

std::string PlaceCvar(int place) {
    return "gExtraCharacters.Place" + std::to_string(place + 1);
}

std::string Hex(unsigned id) {
    char text[8];

    std::snprintf(text, sizeof(text), "0x%03X", id);
    return text;
}

// The name of a select page, as its logo reads (docs/CHARACTERS.md, "The groups").
const char* PageName(int page) {
    switch (page) {
    case 2:
        return "nWo Red";
    case 8:
        return "EWF";
    case 9:
        return "DAW";
    default:
        return "?";
    }
}

const char* KindName(int kind) {
    switch (kind) {
    case EXTRA_KIND_MANAGER:
        return "manager";
    case EXTRA_KIND_VALET:
        return "valet";
    default:
        return "no name in the game";
    }
}

// A character's long name as the menus show it: the window's name, else the default one, else its id.
std::string LongName(uint16_t id) {
    ExtraCharacter c;
    char name[EXTRA_TEXT];

    extra_character_get(id, &c);
    if (c.name[0] == '\0' || extra_name_check(c.name) != nullptr) {
        extra_character_defaults(id, &c);
    }
    extra_long_name(c.name, name, sizeof(name));
    return name[0] != '\0' ? std::string(name) : Hex(id);
}

// A name with a * after it when the character is a stand-in (extra_stand_in), ** when it is Giant-Stinger.
std::string Marked(uint16_t id, const std::string& name) {
    const char* who;
    char game[EXTRA_TEXT];

    if (id == kGiantStinger) {
        return name + " **";
    }
    return extra_stand_in(id, &who, game, sizeof(game)) ? name + " *" : name;
}

// The note on a marked name: for a stand-in the game's own name for it, and who it is; for Giant-Stinger where its name
// comes from; empty for any other character.
std::string CharacterNote(uint16_t id) {
    const char* who;
    char game[EXTRA_TEXT];
    char name[EXTRA_TEXT];
    ExtraCharacter fallback;

    if (id == kGiantStinger) {
        return kGiantStingerNote;
    }
    if (!extra_stand_in(id, &who, game, sizeof(game))) {
        return "";
    }
    extra_character_defaults(id, &fallback);
    extra_long_name(fallback.name, name, sizeof(name));
    std::string note = "* The game's data names it " + std::string(game[0] != '\0' ? game : "(not loaded yet)") +
                       ", but it " + who + ": a stand-in.";

    if (game[0] != '\0' && name[0] != '\0' && std::strcmp(game, name) != 0) {
        note += " Turnbuckle Dive names it " + std::string(name) + ".";
    }
    return note;
}

// A stand-in's note as the tooltip of the item drawn last. Giant-Stinger's note is too long for one: it is the footnote
// under the places and the note in its section (the user, 2026-12-07).
void NoteTooltip(uint16_t id) {
    std::string note = id == kGiantStinger ? std::string() : CharacterNote(id);

    if (!note.empty()) {
        ImGui::SetItemTooltip("%s", note.c_str());
    }
}

// The settings, read from the settings file.
void ReadSettings(const std::shared_ptr<Ship::ConsoleVariable>& cvars, int* enabled, uint16_t places[EXTRA_PLACES]) {
    *enabled = cvars->GetInteger(kEnabled, 0) != 0;
    for (int p = 0; p < EXTRA_PLACES; p++) {
        int id = cvars->GetInteger(PlaceCvar(p).c_str(), 0);

        places[p] = extra_candidate_kind(static_cast<uint16_t>(id)) >= 0 ? static_cast<uint16_t>(id) : 0;
    }
}

// A costume's name as td-extra-characters.json writes it: a byte from space to ~ as itself, any other byte and the
// backslash as \xHH.
std::string EscapeName(const char* name) {
    std::string text;

    for (const char* p = name; *p != '\0'; p++) {
        unsigned char ch = static_cast<unsigned char>(*p);

        if (ch >= 0x20 && ch <= 0x7E && ch != '\\') {
            text += static_cast<char>(ch);
        } else {
            char code[5];

            std::snprintf(code, sizeof(code), "\\x%02X", ch);
            text += code;
        }
    }
    return text;
}

// And back, into a name of `size` bytes with its end; false when the text is longer.
bool UnescapeName(const std::string& text, char* out, size_t size) {
    size_t n = 0;

    for (size_t i = 0; i < text.size(); i++) {
        char ch = text[i];

        if (ch == '\\' && i + 3 < text.size() && text[i + 1] == 'x' &&
            std::isxdigit(static_cast<unsigned char>(text[i + 2])) &&
            std::isxdigit(static_cast<unsigned char>(text[i + 3]))) {
            ch = static_cast<char>(std::strtoul(text.substr(i + 2, 2).c_str(), nullptr, 16));
            i += 3;
        }
        if (n + 1 >= size) {
            return false;
        }
        out[n++] = ch;
    }
    out[n] = '\0';
    return true;
}

// A name the game's font has, for the window: a symbol past ~ shows as ?.
std::string ShowName(const char* name) {
    std::string text;

    for (const char* p = name; *p != '\0'; p++) {
        unsigned char ch = static_cast<unsigned char>(*p);

        text += ch >= 0x20 && ch <= 0x7E ? static_cast<char>(ch) : '?';
    }
    return text;
}

// The file's "characters" section into the characters' data.
void LoadFile() {
    std::string problem;
    nlohmann::json file = ExtraFileRead(&problem);

    if (!problem.empty() || (file.contains("characters") && !file["characters"].is_object())) {
        std::printf("extra characters: %s; every character keeps its defaults\n",
                    problem.empty() ? "its \"characters\" are not as the port writes them" : problem.c_str());
        return;
    }
    if (!file.contains("characters")) {
        return;
    }
    for (auto& [key, value] : file["characters"].items()) {
        unsigned long id = std::strtoul(key.c_str(), nullptr, 16);
        ExtraCharacter c;

        if (id > 0xFFF || extra_candidate_kind(static_cast<uint16_t>(id)) < 0 || !value.is_object()) {
            continue;
        }
        std::memset(&c, 0, sizeof(c));
        extra_character_get(static_cast<uint16_t>(id), &c);
        // Empty means the default, which the game's tables give once they are loaded.
        c.name[0] = c.height[0] = c.weight[0] = '\0';
        auto text = [&value](const char* field, char* out) {
            if (value.contains(field) && value[field].is_string()) {
                std::snprintf(out, EXTRA_TEXT, "%s", value[field].get<std::string>().c_str());
            }
        };
        text("name", c.name);
        text("height", c.height);
        text("weight", c.weight);
        if (value.contains("movesFrom") && value["movesFrom"].is_string()) {
            const std::string from = value["movesFrom"].get<std::string>();
            c.moves_from = static_cast<uint16_t>(std::strtoul(from.c_str(), nullptr, 16));
        }
        if (value.contains("headFrom") && value["headFrom"].is_string()) {
            const std::string from = value["headFrom"].get<std::string>();
            c.head_from = static_cast<uint16_t>(std::strtoul(from.c_str(), nullptr, 16));
        }
        if (value.contains("costumes") && value["costumes"].is_array() && value["costumes"].size() == 4) {
            bool ok = true;

            for (int v = 0; v < 4 && ok; v++) {
                const auto& costume = value["costumes"][v];
                ExtraCostume* k = &c.costumes[v];

                ok = costume.is_object() && costume.contains("name") && costume["name"].is_string() &&
                     costume.contains("short") && costume["short"].is_string() && costume.contains("look") &&
                     costume["look"].is_string() && costume["look"].get<std::string>().size() == 8 &&
                     UnescapeName(costume["name"].get<std::string>(), k->name, sizeof(k->name)) &&
                     UnescapeName(costume["short"].get<std::string>(), k->short_name, sizeof(k->short_name));
                for (int b = 0; b < 4 && ok; b++) {
                    std::string digits = costume["look"].get<std::string>().substr(b * 2, 2);
                    char* end = nullptr;

                    k->look[b] = static_cast<uint8_t>(std::strtoul(digits.c_str(), &end, 16));
                    ok = end == digits.c_str() + 2;
                }
            }
            if (!ok) {
                std::printf("extra characters: the costumes of %s in %s are not as the port writes them; it keeps "
                            "the game's\n", key.c_str(), ExtraFilePath().c_str());
            }
            c.has_costumes = ok ? 1 : 0;
        }
        if (extra_saved_name(static_cast<uint16_t>(id), &c)) {
            char name[EXTRA_TEXT];

            extra_long_name(c.name, name, sizeof(name));
            std::printf("extra characters: %s's name in %s was the game's, saved before Turnbuckle Dive renamed it; "
                        "it is %s now\n", key.c_str(), ExtraFilePath().c_str(), name);
        }
        extra_character_set(static_cast<uint16_t>(id), &c);
    }
}

// The characters' data into the file's "characters" section: those the user changed, or whose costumes the game
// changed (ExtraFileWrite keeps the file's other sections).
void SaveFile() {
    nlohmann::json characters = nlohmann::json::object();

    for (int i = 0; i < EXTRA_CANDIDATES; i++) {
        uint16_t id = extra_candidate(i);
        ExtraCharacter c;

        if (!extra_character_get(id, &c)) {
            continue;
        }
        nlohmann::json entry = nlohmann::json::object();

        if (c.name[0] != '\0') {
            entry["name"] = c.name;
        }
        if (c.height[0] != '\0') {
            entry["height"] = c.height;
        }
        if (c.weight[0] != '\0') {
            entry["weight"] = c.weight;
        }
        entry["movesFrom"] = Hex(c.moves_from);
        entry["headFrom"] = Hex(c.head_from);
        if (c.has_costumes) {
            nlohmann::json costumes = nlohmann::json::array();

            for (int v = 0; v < 4; v++) {
                const ExtraCostume& k = c.costumes[v];
                char look[9];

                std::snprintf(look, sizeof(look), "%02X%02X%02X%02X", k.look[0], k.look[1], k.look[2], k.look[3]);
                costumes.push_back({ { "name", EscapeName(k.name) }, { "short", EscapeName(k.short_name) },
                                     { "look", look } });
            }
            entry["costumes"] = costumes;
        }
        characters[Hex(id)] = entry;
    }
    ExtraFileWrite("characters", characters);
}

// Only the characters the game's font has, space to ~.
int AsciiOnly(ImGuiInputTextCallbackData* data) {
    return data->EventChar >= 0x20 && data->EventChar <= 0x7E ? 0 : 1;
}

class ExtraCharactersWindow : public Ship::GuiWindow {
  public:
    ExtraCharactersWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                          const std::shared_ptr<Ship::Window>& window)
        : Ship::GuiWindow(cvars, window, "gExtraCharactersShown", false, kExtraCharactersWindow, ImVec2(520, 560),
                          ImGuiWindowFlags_None),
          mCvars(cvars) {
    }

  protected:
    void UpdateElement() override {
    }

    void DrawElement() override {
        int enabled;
        uint16_t places[EXTRA_PLACES];

        ReadSettings(mCvars, &enabled, places);
        ImGui::TextWrapped("Puts characters the game never offers under the wrestlers of three select pages: up to "
                           "4 on nWo Red, 3 on EWF and 3 on DAW. A manager or valet wrestles with the moves of the "
                           "wrestler it borrows them from; where it comes to ringside with the wrestler it manages, it "
                           "stays a manager. Any of them can wear another character's head.");
        bool on = enabled != 0;

        if (ImGui::Checkbox("Use the extra places", &on)) {
            mCvars->SetInteger(kEnabled, on ? 1 : 0);
            mCvars->Save();
            Push();
        }
        if (extra_characters_pending()) {
            ImGui::SameLine();
            ImGui::TextDisabled(game_vars_overlay() == 2 ? "(after this match)" : "(next frame)");
        }
        int lastPage = 0;

        for (int p = 0; p < EXTRA_PLACES; p++) {
            int page = extra_place_page(p);

            if (page != lastPage) {
                ImGui::SeparatorText((std::string(PageName(page)) + " (page " + std::to_string(page) + ")").c_str());
                lastPage = page;
            }
            DrawPlace(p, places);
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("* A named character that was never fully developed.");
        ImGui::TextDisabled("%s", kGiantStingerNote);
        ImGui::PopTextWrapPos();
        ImGui::SeparatorText("The characters in the places");
        bool any = false;

        for (int p = 0; p < EXTRA_PLACES; p++) {
            bool earlier = false;

            for (int q = 0; q < p; q++) {
                earlier |= places[q] == places[p];
            }
            if (places[p] != 0 && !earlier) {
                DrawCharacter(places[p], p);
                any = true;
            }
        }
        if (!any) {
            ImGui::TextDisabled("No place has a character yet.");
        }
    }

  private:
    // The settings to the game, which takes them at its next frame in the menus.
    void Push() {
        int enabled;
        uint16_t places[EXTRA_PLACES];

        ReadSettings(mCvars, &enabled, places);
        extra_characters_set(enabled, places);
    }

    void DrawPlace(int place, const uint16_t places[EXTRA_PLACES]) {
        uint16_t current = places[place];
        std::string label = "Place " + std::to_string(extra_place_row(place) + 1);
        std::string preview =
            current != 0 ? Marked(current, LongName(current)) + " (" + Hex(current) + ")" : std::string("(none)");

        ImGui::PushID(place);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 18);
        if (ImGui::BeginCombo(label.c_str(), preview.c_str())) {
            if (ImGui::Selectable("(none)", current == 0)) {
                SetPlace(place, 0);
            }
            // The managers and the valets, then the wrestlers with no name in the game, Giant-Stinger at their head
            // (the user, 2026-12-07). The game's own order (extra_candidate) puts Giant-Stinger first, and the numbers
            // the characters get follow it, so only the list changes.
            for (int unnamed = 0; unnamed < 2; unnamed++) {
                for (int i = 0; i < EXTRA_CANDIDATES; i++) {
                    uint16_t id = extra_candidate(i);
                    bool elsewhere = false;

                    if ((extra_candidate_kind(id) == EXTRA_KIND_UNNAMED) != (unnamed == 1)) {
                        continue;
                    }
                    for (int q = 0; q < EXTRA_PLACES; q++) {
                        elsewhere |= q != place && places[q] == id;
                    }
                    std::string item =
                        Marked(id, LongName(id) + " (" + Hex(id) + ", " + KindName(extra_candidate_kind(id)) + ")");

                    if (ImGui::Selectable(item.c_str(), current == id,
                                          elsewhere ? ImGuiSelectableFlags_Disabled : ImGuiSelectableFlags_None)) {
                        SetPlace(place, id);
                    }
                    NoteTooltip(id);
                }
            }
            ImGui::EndCombo();
        } else if (current != 0) {
            NoteTooltip(current);
        }
        ImGui::PopID();
    }

    void SetPlace(int place, uint16_t id) {
        mCvars->SetInteger(PlaceCvar(place).c_str(), id);
        mCvars->Save();
        Push();
    }

    // One character's own data: name, height, weight, the wrestler whose moves it borrows and the character whose head
    // it wears.
    void DrawCharacter(uint16_t id, int place) {
        ExtraCharacter c;
        ExtraCharacter fallback;
        bool own = extra_character_get(id, &c) != 0;

        extra_character_defaults(id, &fallback);
        ImGui::PushID(id);
        // The header shows the character's name, which changes as the player types a new one. ImGui knows a header by
        // its text unless a fixed key follows ###, and a header it does not know starts closed: without the key, every
        // letter typed into Name closed the section.
        std::string header = Marked(id, LongName(id)) + " (" + Hex(id) + ", number " +
                             std::to_string(extra_candidate_number(id)) + ", " + PageName(extra_place_page(place)) +
                             ")###character";

        if (ImGui::CollapsingHeader(header.c_str())) {
            bool changed = false;
            bool renamed = DrawText(id, 0, "Name", c.name, fallback.name, extra_name_check);

            ImGui::TextDisabled("The short name goes between < and >: \"Giant-<Stinger>\" is Giant-Stinger, "
                                "\"Stinger\" for short.");
            std::string note = CharacterNote(id);

            if (!note.empty()) {
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 40);
                ImGui::TextDisabled("%s", note.c_str());
                ImGui::PopTextWrapPos();
            }
            if (renamed) {
                extra_rename_costumes(id, &c); // a new name renames the four costumes the game's menu changed
                changed = true;
            }
            changed |= DrawText(id, 1, "Height", c.height, fallback.height, extra_size_check);
            changed |= DrawText(id, 2, "Weight", c.weight, fallback.weight, extra_size_check);
            changed |= DrawMoveProfile(&c);
            changed |= DrawHeadModel(id, &c);
            if (c.has_costumes) {
                ImGui::TextDisabled("Its costumes are as the game's Costume Change menu left them: %s / %s / %s / %s.",
                                    ShowName(c.costumes[0].name).c_str(), ShowName(c.costumes[1].name).c_str(),
                                    ShowName(c.costumes[2].name).c_str(), ShowName(c.costumes[3].name).c_str());
                ImGui::SetItemTooltip("A new name above renames all four; \"Back to the defaults\" gives back the "
                                      "game's costumes too.");
            }
            if (changed) {
                extra_character_set(id, &c);
                SaveFile();
            }
            if (own && ImGui::Button("Back to the defaults")) {
                extra_character_clear(id);
                for (int field = 0; field < 3; field++) {
                    mEdits.erase({ id, field });
                }
                SaveFile();
            }
        }
        ImGui::PopID();
    }

    // A text field. The game gets the text once it fits (check returns no message); an empty field means the default,
    // which shows greyed in it.
    bool DrawText(uint16_t id, int field, const char* label, char* value, const char* fallback,
                  const char* (*check)(const char*)) {
        auto found = mEdits.find({ id, field });
        char edit[EXTRA_TEXT];

        std::snprintf(edit, sizeof(edit), "%s", found != mEdits.end() ? found->second.c_str() : value);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
        bool typed = ImGui::InputTextWithHint(label, fallback, edit, sizeof(edit),
                                              ImGuiInputTextFlags_CallbackCharFilter, AsciiOnly);
        const char* problem = edit[0] != '\0' ? check(edit) : nullptr;

        if (problem != nullptr) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", problem);
        }
        if (!typed) {
            return false;
        }
        mEdits[{ id, field }] = edit;
        if (problem != nullptr || std::strcmp(edit, value) == 0) {
            return false;
        }
        std::snprintf(value, EXTRA_TEXT, "%s", edit);
        return true;
    }

    // Move Profile: whose profile, moves and animations it wrestles with. The edited move profiles the player changed
    // come first while they are on (move_set_offered), then its own and the wrestlers on the pages.
    bool DrawMoveProfile(ExtraCharacter* c) {
        uint16_t id;
        char name[EXTRA_TEXT];
        std::string preview = "its own";
        bool changed = false;
        int edited = move_set_slot_of_owner(c->moves_from);

        for (int i = 0; extra_page_wrestler(i, &id, name, sizeof(name)); i++) {
            if (id == c->moves_from) {
                preview = std::string(name) + " (" + Hex(id) + ")";
            }
        }
        if (edited >= 0) {
            preview = EditedLabel(edited) + (move_set_offered(edited) ? "" : " (not used: its default moves)");
        }
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
        if (ImGui::BeginCombo("Move Profile", preview.c_str())) {
            bool heading = false;

            for (int slot = 0; slot < MOVE_SET_SLOTS; slot++) {
                uint16_t owner = move_set_owner(slot);

                if (!move_set_offered(slot)) {
                    continue;
                }
                if (!heading) {
                    ImGui::SeparatorText("Edited move profiles");
                    heading = true;
                }
                ImGui::PushID(slot);
                if (ImGui::Selectable(EditedLabel(slot).c_str(), owner == c->moves_from)) {
                    c->moves_from = owner;
                    changed = true;
                }
                ImGui::PopID();
            }
            if (heading) {
                ImGui::SeparatorText("The game's");
            }
            if (ImGui::Selectable("its own", c->moves_from == 0)) {
                c->moves_from = 0;
                changed = true;
            }
            for (int i = 0; extra_page_wrestler(i, &id, name, sizeof(name)); i++) {
                if (ImGui::Selectable((std::string(name) + " (" + Hex(id) + ")").c_str(), id == c->moves_from)) {
                    c->moves_from = id;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("The profile, moves and animations it wrestles with; it keeps its own look, name and\n"
                              "sounds. A manager's or valet's own keep it outside the ring, with no grapples. Where it\n"
                              "comes to ringside with the wrestler it manages, it stays a manager.\n"
                              "The edited move profiles you changed come first while they are on (Profile Move\n"
                              "Editor).");
        return changed;
    }

    // An edited move profile as Move Profile names it: the name given to it, and its profile.
    static std::string EditedLabel(int slot) {
        const char* given = move_set_name(slot);

        return std::string(given[0] != 0 ? given : "Edited profile") + " (" + Hex(move_set_profile(slot)) + ")";
    }

    // Head Model: the character whose head it wears: any on the pages, a manager or a valet, but not itself (that is its
    // own).
    bool DrawHeadModel(uint16_t self, ExtraCharacter* c) {
        uint16_t id;
        char name[EXTRA_TEXT];
        std::string preview = "its own";
        bool changed = false;

        for (int i = 0; extra_head_donor(i, &id, name, sizeof(name)); i++) {
            if (id == c->head_from && id != self) {
                preview = Marked(id, name) + " (" + Hex(id) + ")";
            }
        }
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
        if (ImGui::BeginCombo("Head Model", preview.c_str())) {
            if (ImGui::Selectable("its own", c->head_from == 0 || c->head_from == self)) {
                c->head_from = 0;
                changed = true;
            }
            for (int i = 0; extra_head_donor(i, &id, name, sizeof(name)); i++) {
                if (id == self) {
                    continue;
                }
                ImGui::PushID(id);
                if (ImGui::Selectable((Marked(id, name) + " (" + Hex(id) + ")").c_str(), id == c->head_from)) {
                    c->head_from = id;
                    changed = true;
                }
                NoteTooltip(id);
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("The character whose head it wears: the face, hair and neck, and the skin tone they\n"
                              "give its body. The game's Costume Change menu then offers that character's heads.\n"
                              "Only the 3D model changes: the select screen's picture stays its own. A model\n"
                              "already on screen keeps its old head until the game builds it again.");
        return changed;
    }

    std::shared_ptr<Ship::ConsoleVariable> mCvars;
    std::map<std::pair<uint16_t, int>, std::string> mEdits; // each character's text fields as typed, until they fit
};

} // namespace

void AddExtraCharactersWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                              const std::shared_ptr<Ship::Window>& window) {
    int enabled;
    uint16_t places[EXTRA_PLACES];

    ReadSettings(cvars, &enabled, places);
    extra_characters_set(enabled, places);
    LoadFile();
    extra_characters_set_costume_hook(SaveFile);
    window->GetGui()->AddGuiWindow(std::make_shared<ExtraCharactersWindow>(cvars, window));
}

void ExtraCharactersGameFrame() {
    if (extra_characters_pending() && game_vars_overlay() == 1) {
        extra_characters_apply();
    }
}

} // namespace td
