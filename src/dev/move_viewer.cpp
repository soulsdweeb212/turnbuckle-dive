// The Move Viewer window (src/dev/move_viewer.h).
//
// What it plays: the window chooses a profile and an entry of its move table. The entry's animations are its part
// of the profile's animation list (src/dev/move_viewer_game.c reads both). Two stand-ins play
// them, always the same two: AKI man and THQ man (AKI man's other costume), because who plays a move does not change
// it; only the profile does. Choosing another profile keeps the entry, so one move can be seen in profile after
// profile. In a grapple, a counter or a hold (Paired below has the whole rule) the animations come in pairs: the first
// wrestler (the doer) plays +0, +2 ... and the second (the receiver) +1, +3 ..., one pair after the other (the
// decompilation's notes/move_viewer/slots_notes.md, "The exact rule"). A strike, a taunt, a dive or a top-rope move is
// one wrestler's, and each of its animations is a part of it. Before an entry is chosen, the first stands in the
// profile's pose of the menus (entry 0x0BB).
//
// How it plays it: the window keeps the frame to show and moves it on by the clock, 30 frames a second at normal speed
// (one frame of an animation per frame of the game, which runs at 30), so the move plays while the game is paused too.
// The receiver stands where the game puts it in that move (PlaceOf: the table move_places.inc, which
// tools/move_places.py measures in matches).
//
// How it shows it: in each window frame that draws the game, MoveViewerFrame asks for the picture of the two stand-ins
// at that frame (move_viewer_draw: the game's code poses and draws them in the viewer's own memory, only when something
// has changed) and runs its list after the game's frame, between G_SETFB and G_RESETFB: Fast3D draws it into a
// framebuffer of the viewer's own, which the window shows as an image. The game's own picture is drawn first, as
// always.
//
// What it lists: a wrestler's move table has 279 entries (docs/game-code/moves-and-characters.md, "Where the moves
// are"). kEntries below says what each entry is, from the game code that starts it; kComboEntries and kNoGrappleEntries
// say where two kinds of wrestler differ. Unless "All moves" is on, the list shows only the grapples, strikes,
// turnbuckle moves and dives the profile has: entries its move table fills.
//
// Names: the game has no names for its moves, but each has a number of its own, its move id (the entry's nameId), the
// same in every profile that has the move. A name and notes the user gives a move are kept by that number in
// td-move-info.json (src/dev/move_info.cpp), so they show wherever the move is: in the list, above the controls and
// under "Move information", which also has the move's values in this profile's table and the other entries that hold
// it.
#include "move_viewer.h"

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "fast/Fast3dWindow.h"
#include "fast/backends/gfx_rendering_api.h"
#include "fast/interpreter.h"
#include "ship/config/ConsoleVariable.h"
#include "ship/window/Window.h"
#include "ship/window/gui/Gui.h"
#include "ship/window/gui/GuiWindow.h"

#include "move_entries.h"
#include "move_fields.h"
#include "move_info.h"
#include "move_set.h"
#include "move_viewer_game.h"

namespace td {
namespace {

// Whether an entry's animations come in pairs, the doer's and the receiver's: grapples, counters, holds and the
// grapples of an opponent on the turnbuckle; and the entries beside the specials, which are specials done by or to the
// table's owner. Everything else is the doer's alone.
bool Paired(int entry, Kind kind) {
    if (entry >= 0x0EF && entry <= 0x10F) {
        return true; // holds
    }
    if (entry == 0x078 || entry == 0x079 || entry == 0x03B || entry == 0x03C || entry == 0x042 || entry == 0x043) {
        return true;
    }
    return kind == kGrapple || kind == kCounter;
}

// Where the game puts the receiver, from the doer's root, in the doer's terms: by move id (or entry) and step. The table
// is made by tools/move_places.py from matches (docs/game-code/moves-and-characters.md, "The Move Viewer"), sorted by
// key and step.
struct MovePlace {
    uint16_t key;
    uint8_t step;
    float forward;
    float side;
    uint16_t turn;
    float rise;
};
#include "move_places.inc"

template <size_t N>
const MovePlace* FindPlace(const MovePlace (&table)[N], int key, int step) {
    auto at = std::lower_bound(std::begin(table), std::end(table), std::make_pair(key, step),
                               [](const MovePlace& p, const std::pair<int, int>& k) {
                                   return std::make_pair(static_cast<int>(p.key), static_cast<int>(p.step)) < k;
                               });
    return at != std::end(table) && at->key == key && at->step == step ? at : nullptr;
}

// The place of step `step` of `key`, or of the latest step before it that the matches saw. The third and fourth steps
// of a hold, its rarer endings, are seldom seen; every ending of a hold starts where the hold has put the two (neither
// wrestler's code moves its root when an ending starts), as does the second step, the usual ending.
template <size_t N>
const MovePlace* FindStep(const MovePlace (&table)[N], int key, int step) {
    for (int s = step; s >= 0; s--) {
        if (const MovePlace* p = FindPlace(table, key, s)) {
            return p;
        }
    }
    return nullptr;
}

// For an entry no match played: older estimates, from the hips (the receiver's hips from the doer's at the first
// frame), measured in a few matches and from the game's code (the decompilation's notes/MasterIndexRevenge.md, "Move
// Viewer rework"). Turns are in 0x1000ths of a full turn, the receiver's way less the doer's.
MoveViewerPlace EstimatedPlace(int entry) {
    if ((entry >= 0x03D && entry <= 0x043) || entry == 0x079) {
        return { 1, 24.0f, 0.0f, 0, 0.0f }; // from behind: the receiver's hips just ahead of the doer's, the same way
    }
    switch (entry) {
    case 0x044: // reversals of a grapple from behind: the receiver just behind
    case 0x045:
        return { 1, -24.7f, 0.0f, 0, 0.0f };
    // Ground grapples: the downed one 130 (side A) or 150 (side B) ahead of the doer's place, lying one way or the
    // other; in a reversal the downed one is the doer, so the standing one is the receiver.
    case 0x0C4:
        return { 0, 130.0f, 0.0f, 0, 0.0f };
    case 0x0C5:
        return { 0, -130.0f, 0.0f, 0, 0.0f };
    case 0x0C6:
    case 0x0C7:
        return { 0, 130.0f, 0.0f, 0x800, 0.0f };
    case 0x0C8:
    case 0x0C9:
        return { 0, 150.0f, 0.0f, 0x800, 0.0f };
    case 0x0CA:
        return { 0, 150.0f, 0.0f, 0, 0.0f };
    case 0x0CB:
        return { 0, -150.0f, 0.0f, 0, 0.0f };
    default:
        return { 1, 77.4f, 1.2f, 0x800, 0.0f }; // in front: facing each other, the hips 77.4 apart
    }
}

uint16_t MoveIdOf(int entry);

// The profile whose entries an entry of `profile` is like: for an edited move profile that is set up, the wrestler's
// profile it starts from (src/move_set.h; a manager's own entries are other moves), else `profile` itself.
uint16_t KindProfile(uint16_t profile) {
    int slot = move_set_slot_of_profile(profile);

    return slot >= 0 && move_set_ready(slot) && move_set_base_problem(slot) == nullptr ? move_set_base(slot) : profile;
}

// Where the receiver starts in step `step` of entry `entry` of profile `profile`, the loaded one (MoveIdOf reads its
// table), and in *how a few words on where that comes from. The place of a step belongs to its move: the same move id
// starts the two at the same place in every profile, within a unit or two. So: the place the matches measured for the
// entry's move in that step, or in the latest step before it they saw; for a move no match played, the median of the
// entry's moves, or of another entry of the same kind (the reversals of one grapple, say); and for an entry no match
// played at all, the older estimates.
MoveViewerPlace PlaceOf(int entry, int step, uint16_t profile, const char** how) {
    const MovePlace* p = nullptr;
    uint16_t move = MoveIdOf(entry);

    if (move != MOVE_VIEWER_NO_MOVE) {
        *how = "as measured for this move in matches";
        p = FindPlace(kMovePlaces, move, step);
        if (p == nullptr) {
            *how = "as measured for an earlier step of this move in matches";
            p = FindStep(kMovePlaces, move, step - 1);
        }
    }
    if (p == nullptr) {
        *how = "no match played this move: as for the other moves of this entry";
        p = FindStep(kEntryPlaces, entry, step);
    }
    if (p == nullptr) {
        EntryKind k = KindOf(entry, KindProfile(profile));

        *how = "no match played this entry: as for another entry of its kind";
        for (int e = k.first; e <= k.last && p == nullptr; e++) {
            p = FindStep(kEntryPlaces, e, step);
        }
    }
    if (p == nullptr) {
        *how = "no match played this entry: an estimate";
        return EstimatedPlace(entry);
    }
    return { 0, p->forward, p->side, static_cast<int32_t>(p->turn), p->rise };
}

// The playing speeds: frames of the move per frame of the game (30 a second).
const float kSpeeds[] = { 1.0f, 0.5f, 0.25f, 0.125f };
const char* const kSpeedNames[] = { "Normal", "1/2", "1/4", "1/8" };
constexpr float kFramesPerSecond = 30.0f;

// The camera as the window starts it, and as "As at first" puts it back.
constexpr MoveViewerView kFirstView = { 0.0f, 10.0f, 400.0f, 95.0f, 45.0f };

constexpr uint16_t kFirstProfile = 0x1B2; // AKI man's
constexpr int kMenuPose = 0x0BB;          // what the first wrestler plays before an entry is chosen

// What the settings file keeps of the viewer, so that it comes back as it was.
constexpr const char* kProfileSetting = "gMoveViewer.Profile";
constexpr const char* kAllMovesSetting = "gMoveViewer.AllMoves";
constexpr const char* kEntrySetting = "gMoveViewer.Entry";
constexpr const char* kSpeedSetting = "gMoveViewer.Speed";
constexpr const char* kInTurnSetting = "gMoveViewer.InTurn";
constexpr const char* kInPlaceSetting = "gMoveViewer.InPlace";
constexpr const char* kViewSettings[5] = { "gMoveViewer.ViewTurn", "gMoveViewer.ViewTilt", "gMoveViewer.ViewDistance",
                                           "gMoveViewer.ViewHeight", "gMoveViewer.ViewFov" };

// What the viewer does, shared by the window (drawn in the GUI) and MoveViewerFrame. Both run on the game's thread
// while the game waits.
struct State {
    uint16_t profile = kFirstProfile;
    bool allMoves = false;
    int entry = -1;         // the entry chosen, -1 for none
    int step = 0;           // which of the entry's animations (or pairs of them)
    float position = 0.0f;  // the frame to show, with a fraction at slow speeds
    bool playing = true;
    int speed = 0;          // into kSpeeds
    bool inTurn = true;     // play the entry's animations one after another, rather than one of them again
    bool inPlace = true;    // keep the doer's hips over the middle, however far a move would carry the two
    MoveViewerView view = kFirstView;
    MoveViewerPlace place{}; // where the receiver starts in the step shown; the window can change it
    int placeEntry = -2;     // the entry, step and profile `place` is for, and where it comes from (PlaceOf)
    int placeStep = -1;
    uint16_t placeProfile = 0;
    const char* placeHow = "";
    uint16_t loaded = 0;     // the profile whose tables move_viewer_game.c has loaded
    uint32_t loadedChanges = 0; // move_set_changes() when they were loaded
    int listed = -2;         // the entry whose animations `anims` holds
    std::vector<uint16_t> anims;
    std::chrono::steady_clock::time_point last; // when the frame was moved on last
    bool clock = false;                          // `last` holds a time
};
State gState;
bool gScrollToEntry = false; // the list is to show the chosen entry (MoveViewerShow)

// The viewer's framebuffer, the picture last drawn and the list that runs the game's frame and then the picture.
struct Command {
    uintptr_t w0;
    uintptr_t w1;
};
static_assert(sizeof(Command) == 16, "a command of Fast3D's lists is 16 bytes");
struct Picture {
    int fb = -1;
    bool any = false;          // a picture has been drawn
    MoveViewerScene drawn{};   // the scene it shows
    const void* list = nullptr;
    Command root[5];
};
Picture gPicture;

std::shared_ptr<Ship::GuiWindow> gWindow;
std::shared_ptr<Ship::ConsoleVariable> gCvars;
std::shared_ptr<Fast::Fast3dWindow> gFast3dWindow;

void LoadSettings() {
    gState.profile = static_cast<uint16_t>(gCvars->GetInteger(kProfileSetting, kFirstProfile));
    if (gState.profile < MOVE_VIEWER_FIRST_PROFILE || gState.profile > MOVE_VIEWER_LAST_PROFILE ||
        (gState.profile - MOVE_VIEWER_FIRST_PROFILE) % 3 != 0) {
        gState.profile = kFirstProfile;
    }
    gState.allMoves = gCvars->GetInteger(kAllMovesSetting, 0) != 0;
    gState.entry = std::clamp(gCvars->GetInteger(kEntrySetting, -1), -1, MOVE_VIEWER_SLOTS - 1);
    gState.speed = std::clamp(gCvars->GetInteger(kSpeedSetting, 0), 0, static_cast<int>(IM_ARRAYSIZE(kSpeeds)) - 1);
    gState.inTurn = gCvars->GetInteger(kInTurnSetting, 1) != 0;
    gState.inPlace = gCvars->GetInteger(kInPlaceSetting, 1) != 0;
    float* view[5] = { &gState.view.turn, &gState.view.tilt, &gState.view.distance, &gState.view.height,
                       &gState.view.fov };
    const float first[5] = { kFirstView.turn, kFirstView.tilt, kFirstView.distance, kFirstView.height, kFirstView.fov };
    for (int i = 0; i < 5; i++) {
        *view[i] = gCvars->GetFloat(kViewSettings[i], first[i]);
    }
}

void SaveSettings() {
    gCvars->SetInteger(kProfileSetting, gState.profile);
    gCvars->SetInteger(kAllMovesSetting, gState.allMoves ? 1 : 0);
    gCvars->SetInteger(kEntrySetting, gState.entry);
    gCvars->SetInteger(kSpeedSetting, gState.speed);
    gCvars->SetInteger(kInTurnSetting, gState.inTurn ? 1 : 0);
    gCvars->SetInteger(kInPlaceSetting, gState.inPlace ? 1 : 0);
    const float view[5] = { gState.view.turn, gState.view.tilt, gState.view.distance, gState.view.height,
                            gState.view.fov };
    for (int i = 0; i < 5; i++) {
        gCvars->SetFloat(kViewSettings[i], view[i]);
    }
    gCvars->Save();
}

bool Shown() {
    return gWindow != nullptr && gWindow->IsVisible();
}

// The entry the stand-ins play: the one chosen, or the pose of the menus.
int ShownEntry() {
    return gState.entry >= 0 ? gState.entry : kMenuPose;
}

bool ShownPaired() {
    return gState.entry >= 0 && Paired(gState.entry, KindOf(gState.entry, KindProfile(gState.profile)).kind);
}

// Loads the profile's tables when it changes, or when the Profile Move Editor has changed an edited move profile
// (src/move_set.h), and the shown entry's animations when it changes. False while the scene cannot be made.
bool Ready() {
    bool changed =
        move_set_slot_of_profile(gState.profile) >= 0 && gState.loadedChanges != move_set_changes();

    if (gState.loaded != gState.profile || changed) {
        if (!move_viewer_load_profile(gState.profile)) {
            return false;
        }
        gState.loaded = gState.profile;
        gState.loadedChanges = move_set_changes();
        gState.listed = -2;
        gState.placeEntry = -2;
    }
    if (gState.listed != ShownEntry()) {
        uint16_t ids[64];
        int n = move_viewer_entry_animations(ShownEntry(), ids, IM_ARRAYSIZE(ids));

        gState.anims.assign(ids, ids + std::min(n, static_cast<int>(IM_ARRAYSIZE(ids))));
        gState.listed = ShownEntry();
        gState.step = 0;
        gState.position = 0.0f;
    }
    return true;
}

// How many steps the shown entry has: its animations, or their pairs.
int Steps() {
    int n = static_cast<int>(gState.anims.size());

    return ShownPaired() ? (n + 1) / 2 : n;
}

// The doer's and the receiver's animation in step `step` (0 for none).
void StepAnimations(int step, uint16_t out[2]) {
    size_t n = gState.anims.size();
    size_t doer = ShownPaired() ? static_cast<size_t>(step) * 2 : static_cast<size_t>(step);

    out[0] = doer < n ? gState.anims[doer] : 0;
    out[1] = ShownPaired() && doer + 1 < n ? gState.anims[doer + 1] : 0;
}

// A step's length in frames: the longer of its two animations.
int StepFrames(int step) {
    uint16_t a[2];

    StepAnimations(step, a);
    return std::max(move_viewer_animation_frames(a[0]), move_viewer_animation_frames(a[1]));
}

// Chooses entry `entry` and plays it from the start.
void Choose(int entry) {
    gState.entry = entry;
    gState.step = 0;
    gState.position = 0.0f;
    gState.playing = true;
    SaveSettings();
}

// Chooses profile `profile`, keeping the entry, whose animations in that profile play from the start.
void ChooseProfile(uint16_t profile) {
    gState.profile = profile;
    gState.step = 0;
    gState.position = 0.0f;
    gState.playing = true;
    SaveSettings();
}

// Moves the frame to show by `by` frames, into the next or the previous step past either end.
void Step(float by) {
    int steps = Steps();
    int frames = steps > 0 ? StepFrames(gState.step) : 0;

    if (frames <= 0) {
        gState.position = 0.0f;
        return;
    }
    gState.position += by;
    if (gState.position >= frames) {
        gState.position = 0.0f;
        if (gState.inTurn && steps > 1) {
            gState.step = (gState.step + 1) % steps;
        }
    } else if (gState.position < 0.0f) {
        if (gState.inTurn && steps > 1) {
            gState.step = (gState.step + steps - 1) % steps;
        }
        gState.position = static_cast<float>(std::max(0, StepFrames(gState.step) - 1));
    }
}

// The receiver's place in the step shown: the game's (PlaceOf), until the window changes it; the game's again for
// another step, entry or profile. It goes by the loaded profile, whose table gives the move: a profile just chosen is
// loaded when the scene is next made (Ready), and its place is worked out then.
const MoveViewerPlace& Place() {
    if (gState.placeEntry != gState.entry || gState.placeStep != gState.step || gState.placeProfile != gState.loaded) {
        gState.place = PlaceOf(gState.entry, gState.step, gState.loaded, &gState.placeHow);
        gState.placeEntry = gState.entry;
        gState.placeStep = gState.step;
        gState.placeProfile = gState.loaded;
    }
    return gState.place;
}

// The scene to draw now. False when there is nothing to draw.
bool Scene(MoveViewerScene* s) {
    if (!Ready() || Steps() == 0) {
        return false;
    }
    gState.step = std::clamp(gState.step, 0, Steps() - 1);
    std::memset(s, 0, sizeof(*s));
    StepAnimations(gState.step, s->anim);
    s->frame[0] = static_cast<int>(gState.position);
    s->frame[1] = static_cast<int>(gState.position);
    s->place = Place();
    s->keep_in_place = gState.inPlace ? 1 : 0;
    s->view = gState.view;
    return s->anim[0] != 0;
}

// The move id of entry `entry` of the loaded profile (move_fields.h, nameId); MOVE_VIEWER_NO_MOVE when it holds none.
uint16_t MoveIdOf(int entry) {
    uint32_t w[6];

    if (entry < 0 || !move_viewer_entry_words(entry, w)) {
        return MOVE_VIEWER_NO_MOVE;
    }
    return static_cast<uint16_t>(MoveFieldValue(kMoveFields[kMoveIdField], w));
}

// The name the user gave the move in entry `entry` of the loaded profile, "" for none.
const char* NameOf(int entry) {
    uint16_t move = MoveIdOf(entry);
    const MoveInfo* info = move != MOVE_VIEWER_NO_MOVE ? FindMoveInfo(move) : nullptr;

    return info != nullptr ? info->name.c_str() : "";
}

// The name and notes the window edits, those of move `move`. What is typed is kept (SaveTexts) when the field is left,
// and before the texts are taken for another move, so that none of it is lost.
struct Texts {
    uint16_t move = MOVE_VIEWER_NO_MOVE;
    unsigned changes = 0; // MoveInfoChanges when they were taken
    bool edited = false;  // typed into since they were last kept
    char name[96] = "";
    char notes[2048] = "";
};
Texts gTexts;

void SaveTexts() {
    if (gTexts.edited && gTexts.move != MOVE_VIEWER_NO_MOVE) {
        SetMoveInfo(gTexts.move, { gTexts.name, gTexts.notes });
    }
    gTexts.edited = false;
}

// The texts of move `move`, from the file, unless they are those already.
void TakeTexts(uint16_t move) {
    if (gTexts.move == move && gTexts.changes == MoveInfoChanges()) {
        return;
    }
    SaveTexts();
    const MoveInfo* info = FindMoveInfo(move);

    gTexts.move = move;
    gTexts.changes = MoveInfoChanges();
    std::snprintf(gTexts.name, sizeof gTexts.name, "%s", info != nullptr ? info->name.c_str() : "");
    std::snprintf(gTexts.notes, sizeof gTexts.notes, "%s", info != nullptr ? info->notes.c_str() : "");
}

// After a text field: notes that it was typed into, and keeps what it holds when it is left.
void Typed() {
    if (ImGui::IsItemEdited()) {
        gTexts.edited = true;
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        SaveTexts();
    }
}

// A profile as the list of profiles shows it: its number and the characters that play with it, those with a name
// first. A character the game has no name for (such as 0x20A, the only one with profile 0x1C7) shows its id.
std::string ProfileName(const MoveViewerCharacter* chars, int count, uint16_t profile) {
    char text[16];
    std::string s;
    int shown = 0;

    std::snprintf(text, sizeof text, "0x%03X", profile);
    s = text;
    for (int named = 1; named >= 0; named--) {
        for (int i = 0; i < count; i++) {
            if (chars[i].profile != profile || (chars[i].name[0][0] != 0) != (named != 0)) {
                continue;
            }
            if (shown == 3) {
                return s + ", ...";
            }
            s += shown == 0 ? "  " : ", ";
            if (named) {
                s += chars[i].name[0];
            } else {
                std::snprintf(text, sizeof text, "0x%03X", chars[i].id);
                s += text;
            }
            shown++;
        }
    }
    return s;
}

class MoveViewerWindow : public Ship::GuiWindow {
  public:
    using Ship::GuiWindow::GuiWindow;

  protected:
    void UpdateElement() override {
    }

    void DrawElement() override {
        int count = 0;
        const MoveViewerCharacter* chars = move_viewer_characters(&count);

        if (chars == nullptr) {
            ImGui::TextWrapped("The Move Viewer cannot make its scene yet: %s.", move_viewer_unavailable());
            return;
        }
        if (!Ready()) {
            ImGui::TextWrapped("The Move Viewer cannot load profile 0x%03X.", gState.profile);
            return;
        }
        // While no field is typed into: what was typed is kept (as when the window was closed with a field open), and
        // td-move-info.json is read again if it changed on disk, so that changes made to it by hand show.
        if (!ImGui::IsAnyItemActive()) {
            SaveTexts();
            MoveInfoRefresh();
        }
        DrawProfileChoice(chars, count);
        ImGui::SameLine();
        if (ImGui::Checkbox("All moves", &gState.allMoves)) {
            SaveSettings();
        }
        ImGui::SameLine();
        mFilter.Draw("Filter", 140.0f);
        ImGui::Separator();
        float listWidth = std::max(300.0f, ImGui::GetContentRegionAvail().x * 0.42f);

        if (ImGui::BeginChild("entries", ImVec2(listWidth, 0), ImGuiChildFlags_Borders)) {
            DrawEntries();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        if (ImGui::BeginChild("move", ImVec2(0, 0))) {
            std::string about = About();

            DrawPicture(about);
            DrawControls(about);
            DrawMoveInformation(chars, count);
        }
        ImGui::EndChild();
    }

  private:
    // The profile, from the list or one step at a time with the two arrows (the entry stays: ChooseProfile).
    void DrawProfileChoice(const MoveViewerCharacter* chars, int count) {
        const int steps = (MOVE_VIEWER_LAST_PROFILE - MOVE_VIEWER_FIRST_PROFILE) / 3 + 1;
        int at = (gState.profile - MOVE_VIEWER_FIRST_PROFILE) / 3;

        if (ImGui::ArrowButton("previous profile", ImGuiDir_Left)) {
            ChooseProfile(static_cast<uint16_t>(MOVE_VIEWER_FIRST_PROFILE + (at + steps - 1) % steps * 3));
        }
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        if (ImGui::ArrowButton("next profile", ImGuiDir_Right)) {
            ChooseProfile(static_cast<uint16_t>(MOVE_VIEWER_FIRST_PROFILE + (at + 1) % steps * 3));
        }
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::SetNextItemWidth(260.0f);
        if (!ImGui::BeginCombo("Profile", ProfileName(chars, count, gState.profile).c_str())) {
            return;
        }
        for (uint16_t p = MOVE_VIEWER_FIRST_PROFILE; p <= MOVE_VIEWER_LAST_PROFILE; p += 3) {
            if (ImGui::Selectable(ProfileName(chars, count, p).c_str(), p == gState.profile)) {
                ChooseProfile(p);
            }
        }
        ImGui::EndCombo();
    }

    void DrawEntries() {
        if (!ImGui::BeginTable("list", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
            return;
        }
        ImGui::TableSetupColumn("Entry", ImGuiTableColumnFlags_WidthFixed, 44.0f);
        ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthFixed, 76.0f);
        ImGui::TableSetupColumn("Move", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        for (int entry = 0; entry < MOVE_VIEWER_SLOTS; entry++) {
            EntryKind k = KindOf(entry, KindProfile(gState.profile));
            bool unfilled = !move_viewer_entry_filled(entry);
            bool empty = move_viewer_entry_animations(entry, nullptr, 0) == 0;
            char id[8];

            // Without "All moves", only the grapples, strikes, turnbuckle moves and dives this profile has.
            if (!gState.allMoves && (!Listed(k.kind) || empty || unfilled)) {
                continue;
            }
            std::snprintf(id, sizeof id, "0x%03X", entry);
            const char* name = unfilled ? "" : NameOf(entry);
            if (mFilter.IsActive() && !mFilter.PassFilter(id) && !mFilter.PassFilter(k.what) &&
                !mFilter.PassFilter(kKindNames[k.kind]) && (name[0] == 0 || !mFilter.PassFilter(name))) {
                continue;
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            // Grey: an entry with no animation cannot be chosen; one with no move can, to see its animations.
            if (empty) {
                ImGui::BeginDisabled();
            } else if (unfilled) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            }
            if (ImGui::Selectable(id, gState.entry == entry, ImGuiSelectableFlags_SpanAllColumns)) {
                Choose(entry);
            }
            if (gScrollToEntry && gState.entry == entry) {
                ImGui::SetScrollHereY(0.5f);
            }
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kKindNames[k.kind]);
            ImGui::TableNextColumn();
            if (empty || unfilled || name[0] == 0) {
                ImGui::TextUnformatted(empty ? "(no animation)" : unfilled ? "(no move in its move table)" : k.what);
            } else {
                // The user's name for the move, then what the entry is.
                ImGui::TextUnformatted(name);
                ImGui::SameLine();
                ImGui::TextDisabled("%s", k.what);
            }
            if (empty) {
                ImGui::EndDisabled();
            } else if (unfilled) {
                ImGui::PopStyleColor();
            }
        }
        gScrollToEntry = false;
        ImGui::EndTable();
    }

    // What the window says above the controls about the entry shown.
    static std::string About() {
        if (gState.entry < 0) {
            return "The pose of the menus. Choose a move in the list.";
        }
        EntryKind k = KindOf(gState.entry, KindProfile(gState.profile));
        // The holder's code (func_800CBE28) and the held one's (func_800CA758) play the hold, then one ending.
        bool hold = gState.entry >= 0x0EF && gState.entry <= 0x10F && Steps() > 1;
        char text[600];

        MoveSetOrigin origin;
        char given[120] = "";

        int slot = move_set_slot_of_profile(gState.loaded);

        if (slot >= 0 && move_set_origin(slot, gState.entry, &origin)) {
            std::snprintf(given, sizeof given, "\nGiven in the Profile Move Editor: a copy of entry 0x%03X of profile "
                          "0x%03X.", origin.entry, origin.from);
        }
        std::snprintf(text, sizeof text, "Entry 0x%03X, %s%s%s%s%s%s%s", gState.entry, kKindNames[k.kind],
                      k.what[0] != 0 ? ": " : "", k.what, given,
                      move_viewer_entry_filled(gState.entry) ? "" : "\nThis profile's move table holds no move here.",
                      ShownPaired() ? "" : "\nA move of one wrestler.",
                      hold ? "\nThe steps after the first are the hold's endings: the game plays one of them after the "
                             "first, the second unless the hold ends otherwise."
                           : "");
        return text;
    }

    // `about` is the text above the controls (About), which takes more lines when the window is narrow.
    void DrawPicture(const std::string& about) {
        // As big as fits above the controls, 4:3 as the game's picture: eight rows of buttons and fields, and the text.
        ImVec2 room = ImGui::GetContentRegionAvail();
        float controls = ImGui::GetFrameHeightWithSpacing() * 8.0f + ImGui::GetTextLineHeightWithSpacing() +
                         ImGui::CalcTextSize(about.c_str(), nullptr, false, room.x).y + ImGui::GetStyle().ItemSpacing.y;
        float height = std::max(90.0f, std::min(room.x * 0.75f, room.y - controls));
        ImVec2 size(height / 0.75f, height);
        auto interp = gFast3dWindow != nullptr ? gFast3dWindow->GetInterpreterWeak().lock() : nullptr;

        if (interp == nullptr || gPicture.fb < 0 || !gPicture.any) {
            ImGui::Dummy(size);
            return;
        }
        auto texture = reinterpret_cast<uintptr_t>(interp->mRapi->GetFramebufferTextureId(gPicture.fb));
        ImGui::Image(reinterpret_cast<ImTextureID>(texture), size);
    }

    void DrawControls(const std::string& about) {
        ImGui::TextWrapped("%s", about.c_str());
        DrawName();
        int steps = Steps();

        if (steps == 0) {
            ImGui::TextWrapped("This profile has no animation for this entry.");
            DrawView();
            return;
        }
        uint16_t a[2];
        int frames = StepFrames(gState.step);

        StepAnimations(gState.step, a);
        if (a[1] != 0) {
            ImGui::Text("Step %d of %d: animations 0x%04X and 0x%04X, frame %d of %d", gState.step + 1, steps, a[0],
                        a[1], static_cast<int>(gState.position) + 1, frames);
        } else {
            ImGui::Text("Animation %d of %d: 0x%04X, frame %d of %d", gState.step + 1, steps, a[0],
                        static_cast<int>(gState.position) + 1, frames);
        }
        if (ImGui::Button(gState.playing ? "Pause" : "Play")) {
            gState.playing = !gState.playing;
        }
        ImGui::SameLine();
        if (ImGui::Button("Start")) {
            gState.step = 0;
            gState.position = 0.0f;
        }
        ImGui::SameLine();
        if (ImGui::ArrowButton("back", ImGuiDir_Left)) {
            gState.playing = false;
            Step(-1.0f);
        }
        ImGui::SameLine();
        if (ImGui::ArrowButton("on", ImGuiDir_Right)) {
            gState.playing = false;
            Step(1.0f);
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop")) {
            Choose(-1);
        }
        ImGui::SetNextItemWidth(90.0f);
        if (ImGui::Combo("Speed", &gState.speed, kSpeedNames, IM_ARRAYSIZE(kSpeedNames))) {
            SaveSettings();
        }
        ImGui::SameLine();
        if (ImGui::Checkbox("Each animation in turn", &gState.inTurn)) {
            SaveSettings();
        }
        ImGui::SameLine();
        if (ImGui::Checkbox("Keep in place", &gState.inPlace)) {
            SaveSettings();
        }
        int frame = static_cast<int>(gState.position);

        if (frames > 1 && ImGui::SliderInt("Frame", &frame, 0, frames - 1)) {
            gState.playing = false;
            gState.position = static_cast<float>(frame);
        }
        DrawView();
        if (ShownPaired()) {
            DrawPlace();
        }
    }

    void DrawView() {
        if (!ImGui::CollapsingHeader("View")) {
            return;
        }
        // A slider's value is saved when it is let go.
        bool done = false;
        ImGui::SliderFloat("Turn", &gState.view.turn, -180.0f, 180.0f, "%.0f degrees");
        done = ImGui::IsItemDeactivatedAfterEdit() || done;
        ImGui::SliderFloat("Tilt", &gState.view.tilt, -10.0f, 89.0f, "%.0f degrees");
        done = ImGui::IsItemDeactivatedAfterEdit() || done;
        ImGui::SliderFloat("Distance", &gState.view.distance, 150.0f, 1500.0f, "%.0f");
        done = ImGui::IsItemDeactivatedAfterEdit() || done;
        ImGui::SliderFloat("Height", &gState.view.height, 0.0f, 250.0f, "%.0f");
        done = ImGui::IsItemDeactivatedAfterEdit() || done;
        ImGui::SliderFloat("Field of view", &gState.view.fov, 10.0f, 90.0f, "%.0f degrees");
        done = ImGui::IsItemDeactivatedAfterEdit() || done;
        if (ImGui::Button("As at first")) {
            gState.view = kFirstView;
            done = true;
        }
        if (done) {
            SaveSettings();
        }
    }

    // The move's id and its name, on one row under the text about the entry.
    static void DrawName() {
        uint16_t move = MoveIdOf(gState.entry);

        if (move == MOVE_VIEWER_NO_MOVE) {
            return;
        }
        TakeTexts(move);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Move 0x%03X", move);
        ImGui::SameLine();
        if (!MoveInfoProblem().empty()) {
            ImGui::TextDisabled("(no names: %s cannot be used; see Move information)", kMoveInfoFile);
            return;
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##name", "a name of your own for this move", gTexts.name, sizeof gTexts.name);
        Typed();
    }

    // The move's notes, the entries of every profile that hold it, and its values in this profile's table.
    void DrawMoveInformation(const MoveViewerCharacter* chars, int count) {
        uint32_t w[6];

        if (gState.entry < 0 || !ImGui::CollapsingHeader("Move information")) {
            return;
        }
        if (!move_viewer_entry_words(gState.entry, w)) {
            ImGui::TextWrapped("This profile's move table holds no move in entry 0x%03X.", gState.entry);
            return;
        }
        uint16_t move = static_cast<uint16_t>(MoveFieldValue(kMoveFields[kMoveIdField], w));

        TakeTexts(move);
        ImGui::TextWrapped("Move 0x%03X is the game's own number for this move, the same in every profile that has it. "
                           "Its name and notes are kept by that number in %s.",
                           move, MoveInfoPath().c_str());
        if (MoveInfoProblem().empty()) {
            ImGui::TextUnformatted("Notes");
            ImGui::InputTextMultiline("##notes", gTexts.notes, sizeof gTexts.notes,
                                      ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 5.0f));
            Typed();
        } else {
            ImGui::TextWrapped("That file %s, so the viewer shows nothing from it and does not write it, so that "
                               "nothing in it is lost. Mend it, or move it away to begin a new one.",
                               MoveInfoProblem().c_str());
        }
        DrawWhere(move, chars, count);
        DrawValues(w);
    }

    // The entries of every profile that hold move `move`. Choosing one shows it.
    void DrawWhere(uint16_t move, const MoveViewerCharacter* chars, int count) {
        const uint16_t(*ids)[MOVE_VIEWER_SLOTS] = move_viewer_move_ids();

        if (ids == nullptr) {
            return;
        }
        if (mWhereMove != move || mWhereChanges != move_set_changes()) {
            mWhere.clear();
            for (int p = 0; p < MOVE_VIEWER_PROFILES; p++) {
                for (int e = 0; e < MOVE_VIEWER_SLOTS; e++) {
                    if (ids[p][e] == move) {
                        mWhere.push_back({ static_cast<uint16_t>(MOVE_VIEWER_FIRST_PROFILE + 3 * p),
                                           static_cast<uint16_t>(e) });
                    }
                }
            }
            mWhereMove = move;
            mWhereChanges = move_set_changes();
        }
        int profiles = 0;

        for (size_t i = 0; i < mWhere.size(); i++) {
            profiles += i == 0 || mWhere[i].first != mWhere[i - 1].first ? 1 : 0;
        }
        ImGui::Text("In %d entr%s of %d profile%s:", static_cast<int>(mWhere.size()), mWhere.size() == 1 ? "y" : "ies",
                    profiles, profiles == 1 ? "" : "s");
        float rows = std::min(static_cast<float>(mWhere.size()), 6.0f) + 1.0f;
        ImVec2 size(0.0f, rows * ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().CellPadding.y * 2.0f);

        if (!ImGui::BeginTable("where", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter,
                               size)) {
            return;
        }
        ImGui::TableSetupColumn("Entry", ImGuiTableColumnFlags_WidthFixed, 50.0f);
        ImGui::TableSetupColumn("Profile", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        for (const auto& [profile, entry] : mWhere) {
            char id[24];

            std::snprintf(id, sizeof id, "0x%03X##%03X", entry, profile);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (ImGui::Selectable(id, profile == gState.profile && entry == gState.entry,
                                  ImGuiSelectableFlags_SpanAllColumns)) {
                if (profile != gState.profile) {
                    ChooseProfile(profile);
                }
                Choose(entry);
            }
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(ProfileName(chars, count, profile).c_str());
        }
        ImGui::EndTable();
    }

    // The move's values in this profile's table (move_fields.h), as the game unpacks them when the move starts.
    static void DrawValues(const uint32_t* w) {
        ImGui::Text("Its values in profile 0x%03X, entry 0x%03X:", gState.profile, gState.entry);
        if (!ImGui::BeginTable("values", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
            return;
        }
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 120.0f);
        ImGui::TableSetupColumn("Is", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("What it does", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        for (const MoveField& f : kMoveFields) {
            int32_t v = MoveFieldValue(f, w);
            bool hex = std::strcmp(f.name, "flags") == 0 || std::strcmp(f.name, "moveCode") == 0 ||
                       std::strcmp(f.name, "nameId") == 0 || std::strcmp(f.name, "unk38C") == 0;

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(f.name);
            ImGui::TableNextColumn();
            if (hex) {
                ImGui::Text("0x%X", static_cast<unsigned>(v));
            } else {
                ImGui::Text("%d", static_cast<int>(v));
            }
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", f.meaning[0] != 0 ? f.meaning : "(not known yet)");
        }
        ImGui::EndTable();
    }

    // Where the second wrestler starts in this step; not saved, the game's again for the next step or entry.
    void DrawPlace() {
        if (!ImGui::CollapsingHeader("Second wrestler's place")) {
            return;
        }
        Place();
        ImGui::TextWrapped("Where the game puts it: %s.", gState.placeHow);
        float turn = static_cast<float>(gState.place.turn) * 360.0f / 4096.0f;
        bool hips = gState.place.by_hips != 0;

        ImGui::SliderFloat("Ahead", &gState.place.forward, -300.0f, 300.0f, "%.1f");
        ImGui::SliderFloat("Aside", &gState.place.side, -150.0f, 150.0f, "%.1f");
        if (ImGui::SliderFloat("Facing", &turn, 0.0f, 359.0f, "%.0f degrees")) {
            gState.place.turn = static_cast<int32_t>(turn * 4096.0f / 360.0f + 0.5f) & 0xFFF;
        }
        ImGui::SliderFloat("Higher", &gState.place.rise, -150.0f, 150.0f, "%.1f");
        if (ImGui::Checkbox("From the hips", &hips)) {
            gState.place.by_hips = hips ? 1 : 0;
        }
        ImGui::SameLine();
        if (ImGui::Button("As the game places it")) {
            gState.place = PlaceOf(gState.entry, gState.step, gState.loaded, &gState.placeHow);
        }
    }

    ImGuiTextFilter mFilter;
    uint16_t mWhereMove = MOVE_VIEWER_NO_MOVE; // the move mWhere is for
    uint32_t mWhereChanges = 0;                // and move_set_changes() when it was made
    std::vector<std::pair<uint16_t, uint16_t>> mWhere; // the profiles and entries that hold it
};

} // namespace

void AddMoveViewerWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                         const std::shared_ptr<Ship::Window>& window) {
    gFast3dWindow = std::dynamic_pointer_cast<Fast::Fast3dWindow>(window);
    gCvars = cvars;
    LoadSettings();
    gWindow = std::make_shared<MoveViewerWindow>(cvars, window, "gMoveViewerShown", false, kMoveViewerWindow,
                                                 ImVec2(900, 640), ImGuiWindowFlags_None);
    window->GetGui()->AddGuiWindow(gWindow);
}

void MoveViewerShow(uint16_t profile, int entry) {
    if (gWindow == nullptr || profile < MOVE_VIEWER_FIRST_PROFILE || profile > MOVE_VIEWER_LAST_PROFILE ||
        (profile - MOVE_VIEWER_FIRST_PROFILE) % 3 != 0 || entry < 0 || entry >= MOVE_VIEWER_SLOTS) {
        return;
    }
    gState.profile = profile;
    Choose(entry);
    gScrollToEntry = true;
    gWindow->Show();
    ImGui::SetWindowFocus(kMoveViewerWindow);
}

std::string MoveViewerProfileName(uint16_t profile) {
    int count = 0;
    const MoveViewerCharacter* chars = move_viewer_characters(&count);

    return ProfileName(chars, count, profile);
}

const void* MoveViewerFrame(Fast::Interpreter& interp, const void* frame) {
    if (!Shown()) {
        gState.clock = false;
        return frame;
    }
    // The frame moves on by the time since the window frame before, at most a quarter of a second at once.
    auto now = std::chrono::steady_clock::now();
    float elapsed = gState.clock ? std::chrono::duration<float>(now - gState.last).count() : 0.0f;

    gState.last = now;
    gState.clock = true;
    MoveViewerScene scene;
    if (!Scene(&scene)) {
        gPicture.any = false; // nothing to play (this profile has no animation for the entry): no picture, not the last
        return frame;
    }
    if (gState.playing) {
        Step(std::min(elapsed, 0.25f) * kFramesPerSecond * kSpeeds[gState.speed]);
        Scene(&scene);
    }
    if (gPicture.fb < 0) {
        // The game's 480 x 240, at the size of the game's own picture in the window.
        gPicture.fb = interp.CreateFrameBuffer(480, 240, 480, 240, true, false);
    }
    if (!gPicture.any || std::memcmp(&scene, &gPicture.drawn, sizeof scene) != 0) {
        uint32_t count = 0;

        gPicture.list = move_viewer_draw(&scene, &count);
        gPicture.any = gPicture.list != nullptr;
        gPicture.drawn = scene;
    }
    if (gPicture.list == nullptr) {
        return frame;
    }
    // G_DL (the game's frame), G_SETFB, G_DL (the picture), G_RESETFB, G_ENDDL.
    gPicture.root[0] = { 0xDE000000u, reinterpret_cast<uintptr_t>(frame) };
    gPicture.root[1] = { 0x21000000u, static_cast<uintptr_t>(gPicture.fb) };
    gPicture.root[2] = { 0xDE000000u, reinterpret_cast<uintptr_t>(gPicture.list) };
    gPicture.root[3] = { 0x22000000u, 0 };
    gPicture.root[4] = { 0xDF000000u, 0 };
    return gPicture.root;
}

} // namespace td
