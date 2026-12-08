// The developer match's window (docs/game-code/the-match.md, "The developer match"): the game's own picture, drawn by
// Fast3D from the display lists the game builds, and over it the Match Inspector, which shows the match as data: a
// table of the four wrestlers (state, animation, position, health, spirit, who holds whom) and a map of the ring from
// above, live, 30 frames a second. It can pause the match, run it one frame at a time and slow it down.
//
// How it runs: the developer match calls dev_inspector_frame after each frame the game hands over (port_present), on
// the game's own thread, while the game waits. It draws one window frame from the frame's display list, or several in
// slow motion, and while paused keeps drawing the same list without returning, so the game stays where it is and the
// memory the list points to does not change. The records are read through src/dev/dev_records.c, compiled with the game's settings; the inspector only
// reads them.
//
// Keys, in the window: F5 shows and hides the inspector, F6 pauses and resumes, F7 runs one frame and pauses, F8
// changes the slow motion (1, 2, 4, 8 window frames per game frame). F1 shows the menu bar: its Settings menu opens the
// Input Editor and holds the graphics settings; its Enhancements menu opens the Costume Colours
// (src/dev/costume_colours.cpp), Extra Characters (src/dev/extra_characters_window.cpp), the Profile Move Editor
// (src/dev/profile_move_editor.cpp) and the Sound Player (src/dev/sound_player.cpp) and holds how the game boots and
// the championship settings (a run's length, entrants of any group in the Cruiserweight title); its Debug menu opens
// this window, the Player Console, the Move Viewer (src/dev/move_viewer.cpp), the Sound Test and LibUltraShip's
// Console, Stats and Gfx Debugger. The console also takes the commands pause, step [frames], slowmo [factor] and reset.
#include "inspector.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#ifdef _WIN32
#include <process.h>
// Windows' GL/gl.h uses names (WINGDIAPI, APIENTRY) that <windows.h> defines.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <GL/gl.h>
#include <imgui.h>

#include "context.h"
#include "debug.h"
#include "dev_match.h"
#include "dev_pads.h"
#include "dev_records.h"
#include "fast/Fast3dWindow.h"
#include "fast/interpreter.h"
#include "frame.h"
#include "frame_blend.h"
#include "frame_scene.h"
#include "game_sdk.h"
#include "graphics_settings.h"
#include "costume_colours.h"
#include "championship_draw.h"
#include "extra_characters_window.h"
#include "profile_move_editor.h"
#include "move_viewer.h"
#include "pad_ports.h"
#include "screen_copy.h"
#include "player_console.h"
#include "audio/sound_output.h"
#include "sound_player.h"
#include "sound_test.h"
#include "libultraship/controller/controldeck/ControlDeck.h"
#include "libultraship/libultraship.h"
#include "libultraship/window/gui/InputEditorWindow.h"
#include "splash.h"
#include "ship/config/ConsoleVariable.h"
#include "ship/core/Context.h"
#include "ship/debug/Console.h"
#include "ship/window/gui/GameOverlay.h"
#include "ship/window/gui/Gui.h"
#include "ship/window/gui/GuiWindow.h"

extern "C" {
#include "game_vars.h" // game_vars_overlay
}

namespace {

// What the inspector asks of the match. Only the game's thread touches it: the window runs inside the game's hand-off.
struct Control {
    bool paused = false;
    int step = 0; // game frames still to run before pausing again
    int slow = 1; // how many times each picture is shown
};

Control gControl;
td::LibUltraShip gLus;
td::FrameBlender gBlender; // for 60 pictures a second
td::FrameRate gFrameRate;
int gArgc;            // the program's command line (dev_inspector_set_command), for Reset
char** gArgv;
bool gResetAsked;     // the F1 menu's Reset was chosen; the next window frame restarts the program
uint32_t gSkipUntil;  // game frames before this one are not drawn (dev_inspector_skip_frames)
std::string gShotPath; // --screenshot: the file, and the game frame to take it at
unsigned gShotFrame;
// The game frame count that the screenshots go by: the developer match's (dev_match_frames), or the developer boot's
// (dev_inspector_frames_from).
uint32_t (*gFrames)(void) = dev_match_frames;
std::string gShotPrefix; // --screenshot-every: the files' prefix, the interval, and the next frame to save
unsigned gShotEvery;
unsigned gShotNext;
std::string gCaptureDir; // --capture-match-frames: the folder, and the match frames still to capture
std::vector<unsigned> gCaptureFrames;
std::string gDumpPath; // --dump-frame: the frame, and the file to list its display list in
unsigned gDumpFrame;

// The colours of the four wrestlers, in the table's headers and on the ring map.
const ImVec4 kSlotColour[DEV_WRESTLERS] = { { 1.0f, 0.85f, 0.2f, 1.0f },
                                            { 0.4f, 0.75f, 1.0f, 1.0f },
                                            { 0.6f, 1.0f, 0.5f, 1.0f },
                                            { 1.0f, 0.5f, 0.6f, 1.0f } };

void TogglePause() {
    gControl.paused = !gControl.paused;
    gControl.step = 0;
}

void Step(int frames) {
    gControl.paused = true;
    gControl.step = frames > 0 ? frames : 1;
}

void CycleSlowMotion() {
    gControl.slow = gControl.slow >= 8 ? 1 : gControl.slow * 2;
}

class MatchInspector : public Ship::GuiWindow {
  public:
    using Ship::GuiWindow::GuiWindow;

  protected:
    // LibUltraShip calls this for every registered window at every window frame, shown or not, so the keys work with
    // the inspector closed too.
    void UpdateElement() override {
        if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) {
            ToggleVisibility();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F6, false)) {
            TogglePause();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F7, false)) {
            Step(1);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_F8, false)) {
            CycleSlowMotion();
        }
        if (gControl.paused) {
            // TextDraw draws only for the frame it is called in (a notification would fade), so it is called at each.
            gLus.window->GetGui()->GetGameOverlay()->TextDraw(20.0f, 20.0f, true, ImVec4(1, 1, 1, 1), "PAUSED");
        }
    }

    void DrawElement() override {
        DevWrestler w[DEV_WRESTLERS];
        DevMatch m;

        dev_records_read(w, &m);
        ImGui::Text("frame %u   match frame %u   phase %d (%s)   seed %08X", gFrames(), m.match_frame,
                    static_cast<int>(m.phase), dev_phase_name(m.phase), m.seed);
        if (ImGui::Button(gControl.paused ? "Resume (F6)" : "Pause (F6)")) {
            TogglePause();
        }
        ImGui::SameLine();
        if (ImGui::Button("Step (F7)")) {
            Step(1);
        }
        ImGui::SameLine();
        if (ImGui::Button("Slow motion (F8)")) {
            CycleSlowMotion();
        }
        ImGui::SameLine();
        ImGui::Text("x%d", gControl.slow);

        DrawTable(w);
        DrawRing(w);
        ImGui::SameLine();
        ImGui::BeginGroup();
        DrawSwitches();
        ImGui::EndGroup();
        DrawOrder();
    }

  private:
    // The draw groups, as the match uses them (seen by hiding each one at a time), and the switches that hide them.
    // A switch takes effect from the next frame the game hands over: F7 shows it while paused.
    static constexpr struct {
        int group;
        const char* what;
    } kGroups[] = {
        { 0, "arena: crowd, stage, signs" }, { 3, "ring posts and turnbuckles" }, { 4, "wrestlers and ropes" },
        { 5, "HUD" },                        { 6, "ring mat" },
    };

    static void DrawSwitches() {
        ImGui::TextUnformatted("Draw groups");
        uint32_t mask = dev_match_hidden_groups();
        for (const auto& g : kGroups) {
            bool shown = !(mask & (1u << g.group));
            if (ImGui::Checkbox((std::to_string(g.group) + ": " + g.what).c_str(), &shown)) {
                mask = shown ? mask & ~(1u << g.group) : mask | (1u << g.group);
                dev_match_hide_groups(mask);
            }
        }
    }

    // The scene's work blocks in the game's depth order (dev_records_draw_blocks): what decides which object covers
    // which, since the match draws without a depth buffer.
    static void DrawOrder() {
        static DevDrawBlock blocks[512];
        if (!ImGui::CollapsingHeader("Draw order (depth sort)")) {
            return;
        }
        size_t n = dev_records_draw_blocks(blocks, 512);
        n = std::min<size_t>(n, 512);
        uint32_t mask = dev_match_hidden_groups();
        ImGui::Text("%zu work blocks, farthest first", n);
        if (!ImGui::BeginTable("order", 6,
                               ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                               ImVec2(0.0f, 240.0f))) {
            return;
        }
        ImGui::TableSetupScrollFreeze(0, 1);
        for (const char* name : { "#", "group", "kind", "depth", "z", "drawn" }) {
            ImGui::TableSetupColumn(name);
        }
        ImGui::TableHeadersRow();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(n));
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
                const DevDrawBlock& b = blocks[i];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%d", i);
                ImGui::TableNextColumn();
                ImGui::Text("%u", b.group);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(b.mesh ? (b.flat ? "mesh 2D" : "mesh") : (b.flat ? "list 2D" : "list"));
                ImGui::TableNextColumn();
                ImGui::Text("%.0f", b.depth);
                ImGui::TableNextColumn();
                ImGui::Text("%.0f", b.eye_z);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(b.hidden ? "hidden" : (b.group < 32 && (mask & (1u << b.group))) ? "switched off"
                                                                                                      : "yes");
            }
        }
        ImGui::EndTable();
    }

    template <typename Cell> static void Row(const char* name, const DevWrestler (&w)[DEV_WRESTLERS], Cell cell) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(name);
        for (int slot = 0; slot < DEV_WRESTLERS; slot++) {
            ImGui::TableNextColumn();
            if (w[slot].character != -1) {
                cell(w[slot]);
            }
        }
    }

    static void DrawTable(const DevWrestler (&w)[DEV_WRESTLERS]) {
        if (!ImGui::BeginTable("wrestlers", 1 + DEV_WRESTLERS, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
            return;
        }
        ImGui::TableSetupColumn("");
        for (int slot = 0; slot < DEV_WRESTLERS; slot++) {
            ImGui::TableSetupColumn(("wrestler " + std::to_string(slot)).c_str());
        }
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        ImGui::TableNextColumn();
        for (int slot = 0; slot < DEV_WRESTLERS; slot++) {
            ImGui::TableNextColumn();
            ImGui::TextColored(kSlotColour[slot], "wrestler %d", slot);
        }
        Row("character", w, [](const DevWrestler& v) { ImGui::Text("0x%03X", static_cast<unsigned>(v.character)); });
        Row("state", w, [](const DevWrestler& v) { ImGui::Text("%02X %s", v.state, dev_state_name(v.state)); });
        Row("step", w, [](const DevWrestler& v) { ImGui::Text("%d", v.step); });
        Row("animation", w, [](const DevWrestler& v) { ImGui::Text("%04X frame %d", v.anim & 0xFFFF, v.frame); });
        Row("x y z", w, [](const DevWrestler& v) { ImGui::Text("%.0f %.0f %.0f", v.x, v.y, v.z); });
        Row("heading", w, [](const DevWrestler& v) { ImGui::Text("%.0f deg", v.heading * 360.0f / 4096.0f); });
        Row("health", w, [](const DevWrestler& v) { ImGui::Text("%d / %d", v.health, v.health_max); });
        Row("spirit", w, [](const DevWrestler& v) { ImGui::Text("%d", v.spirit); });
        Row("held by", w, [](const DevWrestler& v) {
            if (v.held_by < 0) {
                ImGui::TextUnformatted("-");
            } else {
                ImGui::Text("%d", v.held_by);
            }
        });
        Row("opponent", w, [](const DevWrestler& v) { ImGui::Text("%d", v.opponent); });
        ImGui::EndTable();
    }

    // The ring from above: x to the right, z up. The ring's inside is -200..200 on both; the map shows -400..400, so the
    // apron and the floor around the ring are in it too. Each wrestler is a dot with a line where it faces (heading 0
    // faces +z, 0x400 faces +x).
    static void DrawRing(const DevWrestler (&w)[DEV_WRESTLERS]) {
        const float size = 260.0f;
        const float range = 400.0f;
        ImVec2 origin = ImGui::GetCursorScreenPos();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        auto at = [&](float x, float z) {
            return ImVec2(origin.x + (x + range) / (2 * range) * size, origin.y + (range - z) / (2 * range) * size);
        };

        ImGui::Dummy(ImVec2(size, size));
        draw->AddRectFilled(at(-range, range), at(range, -range), IM_COL32(30, 30, 40, 255));
        draw->AddRectFilled(at(-200, 200), at(200, -200), IM_COL32(70, 70, 90, 255));
        draw->AddRect(at(-200, 200), at(200, -200), IM_COL32(220, 220, 220, 255));
        for (int slot = 0; slot < DEV_WRESTLERS; slot++) {
            const DevWrestler& v = w[slot];
            if (v.character == -1 || !std::isfinite(v.x) || !std::isfinite(v.z)) {
                continue;
            }
            float angle = v.heading * 6.2831853f / 4096.0f;
            ImU32 colour = ImGui::ColorConvertFloat4ToU32(kSlotColour[slot]);
            ImVec2 p = at(v.x, v.z);
            draw->AddLine(p, at(v.x + std::sin(angle) * 40.0f, v.z + std::cos(angle) * 40.0f), colour, 2.0f);
            draw->AddCircleFilled(p, 5.0f, colour);
        }
    }
};

// Reads the window's picture, just drawn and not shown yet, and saves it (--screenshot). OpenGL keeps the bottom row
// first, so the rows are turned over.
void SaveScreenshot(const std::string& path) {
    if (gLus.window->GetWindowBackendName() != "OpenGL") {
        std::printf("dev-match: --screenshot needs the OpenGL backend, not %s\n",
                    gLus.window->GetWindowBackendName().c_str());
        return;
    }
    uint32_t w = gLus.window->GetWidth();
    uint32_t h = gLus.window->GetHeight();
    std::vector<uint8_t> bottomUp(static_cast<size_t>(w) * h * 3);
    std::vector<uint8_t> rgb(bottomUp.size());

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h), GL_RGB, GL_UNSIGNED_BYTE, bottomUp.data());
    for (uint32_t y = 0; y < h; y++) {
        std::copy_n(bottomUp.data() + static_cast<size_t>(h - 1 - y) * w * 3, w * 3, rgb.data() + static_cast<size_t>(y) * w * 3);
    }
    if (td::SaveRgbPng(rgb, w, h, path.c_str())) {
        std::printf("dev-match: saved the window at frame %u to %s\n", gFrames(), path.c_str());
    }
}

// The settings file's name for the number of matches in a championship run (game_sdk_set_championship_matches).
constexpr const char* kChampionshipMatches = "gChampionshipMatches";
// The settings file's name for entrants of any group in the Cruiserweight title
// (game_sdk_set_cruiserweight_all_groups): 1 open, 0 (the default) as in the original game.
constexpr const char* kCruiserweightAllGroups = "gCruiserweightAllGroups";
// The settings file's name for the championship's Extended pool (src/championship_draw.h): 1 on, 0 (the default) the
// original game's opponents.
constexpr const char* kChampionshipExtendedPool = "gChampionshipExtendedPool";
// The settings file's name for the championship's opponent shuffle fix (src/championship_draw.h): 1 on, 0 (the
// default) the original game's draw.
constexpr const char* kChampionshipShuffleFix = "gChampionshipShuffleFix";
// The settings file's name for how the game boots (dev_inspector_boot_screen): DEV_BOOT_SCREEN_ORIGINAL or
// DEV_BOOT_SCREEN_TURNBUCKLE_DIVE.
constexpr const char* kBootScreen = "gBootScreen";

// The F1 menu's Settings menu, after the Input Editor: the graphics settings, in a submenu of their own.
void DrawSettings() {
    if (ImGui::BeginMenu("Graphics")) {
        td::DrawGraphicsSettings(gLus.window);
        ImGui::EndMenu();
    }
}

// The game's settings in the F1 menu's Enhancements menu, after its windows, each group in a submenu of its own. Each
// takes effect at once in the port and is saved to the settings file when the choice is made or the slider let go.
// The game reads the run's length when a championship run starts (every title: U.S., Cruiserweight, Tag Team, World),
// and the Cruiserweight title's groups as its select opens and when a player goes back to an earlier choice.
void DrawEnhancements() {
    auto cvars = gLus.ctx->GetChildren().GetFirst<Ship::ConsoleVariable>();

    // How the game starts, read when the program starts (so it applies from the next start or Reset).
    if (ImGui::BeginMenu("Boot")) {
        int boot = cvars->GetInteger(kBootScreen, DEV_BOOT_SCREEN_TURNBUCKLE_DIVE);
        bool changed = ImGui::RadioButton("Original: the legal screen", &boot, DEV_BOOT_SCREEN_ORIGINAL);

        changed |= ImGui::RadioButton("Turnbuckle Dive: the spinning cube", &boot, DEV_BOOT_SCREEN_TURNBUCKLE_DIVE);
        if (changed) {
            cvars->SetInteger(kBootScreen, boot);
            cvars->Save();
        }
        ImGui::TextDisabled("From the next start or Reset");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Championship")) {
        int matches = cvars->GetInteger(kChampionshipMatches, 9);

        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
        if (ImGui::SliderInt("Matches", &matches, 1, 9)) {
            cvars->SetInteger(kChampionshipMatches, matches);
            game_sdk_set_championship_matches(matches);
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            cvars->Save();
        }
        ImGui::SetItemTooltip("Matches in a championship run, the title match last (the original game: 9).\n"
                              "A shorter run leaves out the first contenders. It takes effect when a run starts.");

        bool allGroups = cvars->GetInteger(kCruiserweightAllGroups, 0) != 0;

        if (ImGui::Checkbox("Cruiserweight: all groups", &allGroups)) {
            cvars->SetInteger(kCruiserweightAllGroups, allGroups ? 1 : 0);
            cvars->Save();
            game_sdk_set_cruiserweight_all_groups(allGroups ? 1 : 0);
        }
        ImGui::SetItemTooltip("Lets a wrestler of any group enter the Cruiserweight title: its character select shows\n"
                              "the 9 pages the other titles show, in place of its two Cruiserweight pages. The\n"
                              "opponents are still the title's 14 cruiserweights (the original game: off). From the\n"
                              "next Cruiserweight run.");

        bool extended = cvars->GetInteger(kChampionshipExtendedPool, 0) != 0;

        if (ImGui::Checkbox("Extended pool", &extended)) {
            cvars->SetInteger(kChampionshipExtendedPool, extended ? 1 : 0);
            cvars->Save();
            championship_draw_set_extended_pool(extended ? 1 : 0);
        }
        ImGui::SetItemTooltip("Lets U.S., World and TV title runs also draw the EWF and DAW wrestlers, the seven the\n"
                              "game unlocks (once unlocked) where a title leaves them out, and the Extra Characters\n"
                              "that have in-ring wrestling move profiles; the Cruiserweight title the EWF and DAW\n"
                              "wrestlers; and the Tag Team title eight EWF and DAW teams. Together they come up about\n"
                              "as often as one group does, and every run is shuffled fairly (Fix opponent shuffle).\n"
                              "Off: the original game's opponents. From the next run.");

        // The shuffle fix. The Extended pool has it on too (src/championship_draw.h): while the pool is on the box shows
        // ticked and greyed, as Ship of Harkinian shows an option another implies, and the player's own choice is kept
        // for when the pool is off. Its note shows on a greyed box too.
        bool fix = cvars->GetInteger(kChampionshipShuffleFix, 0) != 0;
        bool shown = fix || extended;

        ImGui::BeginDisabled(extended);
        if (ImGui::Checkbox("Fix opponent shuffle", &shown) && !extended) {
            cvars->SetInteger(kChampionshipShuffleFix, shown ? 1 : 0);
            cvars->Save();
            championship_draw_set_shuffle_fix(shown ? 1 : 0);
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s%s",
                              "The game's shuffle does nothing when it has exactly 8, 16, 32 or 64 wrestlers or teams\n"
                              "to draw from: such a run always meets the same 8, in the game's order (a Tag Team run\n"
                              "with 16 teams left). On: the port shuffles every run's opponents fairly, from the same\n"
                              "wrestlers or teams. Off: the original game's draw. From the next run.",
                              extended ? "\nOn while the Extended pool is on." : "");
        }
        ImGui::EndMenu();
    }
}

// The F1 menu's Reset: the program starts again with its command line, as a console's reset button starts the game
// again from its boot. The game cannot be started over inside the program: its boot loop never returns, and its
// variables, filled from the ROM when the program starts, have changed since. The pad files are closed and the other
// files flushed, the window closes (which saves the settings), and the new program takes this one's place (execv; on
// Linux /proc/self/exe is the program's own file wherever it was started from). The new program boots as the Boot
// setting says, with or without the splash.
[[noreturn]] void Restart() {
    std::vector<char*> args(gArgv, gArgv + gArgc);

    std::printf("reset: starting the program again\n");
    args.push_back(nullptr);
    dev_pads_close();
    std::fflush(nullptr);
    dev_inspector_stop();
#if defined(_WIN32)
    _execv(args[0], args.data());
#elif defined(__linux__)
    execv("/proc/self/exe", args.data());
#else
    execvp(args[0], args.data());
#endif
    std::fprintf(stderr, "reset: could not start the program again (%s)\n", std::strerror(errno));
    std::_Exit(1);
}

// One window frame: the game's last frame, drawn by Fast3D from the frame's display list (game_sdk_frame), with the
// GUI on top; or the GUI alone when the hand-off drew nothing (RunGuiOnly). EndFrame waits for the next frame at the
// target rate. Textures the game changes in place are decoded again by Fast3D itself (LibUltraShip patch 0009).
// At 60 pictures a second a frame is drawn twice, the first time with other matrices in place of the list's and own as
// false: not the game's own picture, so no picture, list or monitor copy is taken from it.
void DrawWindowFrame(const td::Matrices& matrices = {}, bool own = true) {
    auto window = gLus.window;
    uint32_t count = 0;
    uint32_t tasks = 0;
    const void* frame = game_sdk_frame(&count, &tasks);

    window->HandleEvents();
    if (!WindowIsRunning()) {
        std::printf("dev-match: the window was closed\n");
        dev_inspector_stop();
        std::exit(0);
    }
    if (gResetAsked) {
        Restart();
    }
    // The steps of LibUltraShip's own frame (Fast3dWindow::DrawAndRunGraphicsCommands), so that a screenshot can read the
    // window after the GUI is drawn and before EndFrame shows it.
    window->GetMouseStateManager()->StartFrame();
    window->GetGui()->StartDraw();
    window->StartFrame();
    if (own && count != 0 && !gDumpPath.empty() && gFrames() >= gDumpFrame) {
        std::FILE* out = std::fopen(gDumpPath.c_str(), "w");

        if (out != nullptr) {
            uint32_t n = td::DumpDisplayList(static_cast<const Gfx*>(frame), out);
            std::fclose(out);
            std::printf("dev-match: frame %u: %u commands in %u tasks, listed in %s\n", gFrames(), n, tasks,
                        gDumpPath.c_str());
        }
        gDumpPath.clear();
    }
    std::string capture;
    if (own && count != 0 && !gCaptureFrames.empty()) {
        unsigned m = dev_records_match_frame();
        auto it = std::find(gCaptureFrames.begin(), gCaptureFrames.end(), m);
        if (it != gCaptureFrames.end()) {
            char name[32];
            std::snprintf(name, sizeof(name), "/port_%05u", m);
            capture = gCaptureDir + name;
            gCaptureFrames.erase(it);
            std::FILE* out = std::fopen((capture + ".txt").c_str(), "w");
            if (out != nullptr) {
                td::DumpDisplayList(static_cast<const Gfx*>(frame), out);
                std::fclose(out);
            }
        }
    }
    if (count != 0) {
        auto interp = window->GetInterpreterWeak().lock();
        td::Framebuffers framebuffers;

        // The Move Viewer's picture is drawn after the game's, into a framebuffer of its own (src/dev/move_viewer.h).
        const void* run = td::MoveViewerFrame(*interp, frame);

        interp->Run(static_cast<Gfx*>(const_cast<void*>(run)), matrices);
        if (own) {
            // The monitors of the menus and of some entrance sets show the frame before (src/screen_copy.h).
            game_sdk_framebuffers(framebuffers.at);
            td::CopyPictureForMonitors(*interp, static_cast<const Gfx*>(frame), framebuffers);
        }
    } else {
        window->RunGuiOnly();
    }
    window->GetGui()->EndDraw();
    if (own && !gShotPath.empty() && gFrames() >= gShotFrame) {
        SaveScreenshot(gShotPath);
        gShotPath.clear();
    }
    if (!capture.empty()) {
        SaveScreenshot(capture + ".png");
    }
    if (own && gShotEvery != 0 && count != 0 && gFrames() >= gShotNext) {
        char name[32];

        std::snprintf(name, sizeof(name), "-%05u.png", gFrames());
        SaveScreenshot(gShotPrefix + name);
        gShotNext = gFrames() - gFrames() % gShotEvery + gShotEvery;
    }
    window->EndFrame();
    dev_match_alive();
    // The Gfx Debugger's Debug button (F1, Debug, Gfx Debugger) holds this frame until its Resume Game button.
    if (own && count != 0) {
        td::HoldForGfxDebugger(window, static_cast<Gfx*>(const_cast<void*>(frame)), dev_match_alive);
    }
}

// Keeps the frame the game handed over, to blend the next one with, and says whether this one may be drawn twice.
bool ReadFrameForBlending() {
    uint32_t count = 0;
    uint32_t tasks = 0;
    auto cvars = gLus.ctx->GetChildren().GetFirst<Ship::ConsoleVariable>();
    bool wanted = td::ValidFrameRate(cvars->GetInteger(td::kFrameRate, 30)) == 60;
    bool sixty = gFrameRate.Sixty(wanted, gLus.window->GetCurrentRefreshRate());

    game_sdk_frame(&count, &tasks);
    if (!sixty || count == 0) {
        gBlender.Forget();
        return sixty;
    }
    frame_scene_read(&gBlender.Scene());
    gBlender.Next();
    return true;
}

void AddConsoleCommands() {
    auto console = gLus.ctx->GetChildren().GetFirst<Ship::Console>();
    if (console == nullptr) {
        return;
    }
    // LibUltraShip sends Ctrl+R to the console as "reset" (Gui::DrawMenu), so Ctrl+R resets too.
    console->AddCommand("reset", { [](std::shared_ptr<Ship::Console>, std::vector<std::string>, std::string*) {
                                      gResetAsked = true;
                                      return 0;
                                  },
                                   "Start the game again from its boot, as the F1 menu's Reset does",
                                   {} });
    console->AddCommand("pause", { [](std::shared_ptr<Ship::Console>, std::vector<std::string>, std::string*) {
                                      TogglePause();
                                      return 0;
                                  },
                                   "Pause or resume the match",
                                   {} });
    console->AddCommand("step", { [](std::shared_ptr<Ship::Console>, std::vector<std::string> args, std::string*) {
                                     Step(args.size() > 1 ? std::atoi(args[1].c_str()) : 1);
                                     return 0;
                                 },
                                  "Run some frames of the match, then pause",
                                  { { "frames", Ship::ArgumentType::NUMBER, true } } });
    console->AddCommand("slowmo", { [](std::shared_ptr<Ship::Console>, std::vector<std::string> args, std::string*) {
                                       int factor = args.size() > 1 ? std::atoi(args[1].c_str()) : 1;
                                       gControl.slow = factor < 1 ? 1 : factor > 16 ? 16 : factor;
                                       return 0;
                                   },
                                    "Show each frame of the match this many times (1 for normal speed)",
                                    { { "factor", Ship::ArgumentType::NUMBER, true } } });
}

} // namespace

extern "C" int dev_inspector_start(void) {
    td::PreferWslGpu();
    // A window big enough for the inspector, which LibUltraShip would otherwise move out into a window of its own.
    gLus = td::StartLibUltraShip("turnbuckle-dive", true, 1024, 720);
    if (gLus.window == nullptr) {
        return -1;
    }
    // The game's picture, 480x240 shown at 4:3 (src/context.h). The N64 runs a match at 30 frames a second; one window
    // frame per game frame keeps that speed, or two at 60 pictures a second (dev_inspector_frame).
    td::ShowGamePicture(gLus.window, false);
    gLus.window->SetTargetFps(30);
    auto cvars = gLus.ctx->GetChildren().GetFirst<Ship::ConsoleVariable>();
    gLus.window->GetGui()->AddGuiWindow(std::make_shared<MatchInspector>(
        cvars, gLus.window, "gMatchInspectorShown", false, "Match Inspector", ImVec2(560, 520), ImGuiWindowFlags_None));
    gLus.window->GetGui()->AddGuiWindow(std::make_shared<LUS::InputEditorWindow>(
        "gInputEditorShown", "Input Editor", gLus.ctx->GetChildren().GetFirst<LUS::ControlDeck>(), gLus.window));
    td::AddMoveViewerWindow(cvars, gLus.window);
    td::AddPlayerConsoleWindow(cvars, gLus.window);
    td::AddCostumeColoursWindow(cvars, gLus.window);
    td::AddExtraCharactersWindow(cvars, gLus.window);
    td::AddProfileMoveEditorWindow(cvars, gLus.window);
    td::AddSoundTestWindow(cvars, gLus.window);
    td::AddSoundPlayerWindow(cvars, gLus.window);
    // The game's Rumble Pak motors (src/game_sdk.c) start and stop the pads' rumble.
    game_sdk_set_rumble([](int channel, int on) {
        if (auto deck = gLus.ctx != nullptr ? gLus.ctx->GetChildren().GetFirst<LUS::ControlDeck>() : nullptr) {
            td::Rumble(*deck, channel, on != 0);
        }
    });
    // The game's settings, kept in the settings file: read now, and changed from the Enhancements menu.
    game_sdk_set_championship_matches(cvars->GetInteger(kChampionshipMatches, 9));
    game_sdk_set_cruiserweight_all_groups(cvars->GetInteger(kCruiserweightAllGroups, 0));
    championship_draw_set_extended_pool(cvars->GetInteger(kChampionshipExtendedPool, 0));
    championship_draw_set_shuffle_fix(cvars->GetInteger(kChampionshipShuffleFix, 0));
    td::AddDebugMenu(gLus.window,
                     { "Match Inspector", td::kPlayerConsoleWindow, td::kMoveViewerWindow,
                       td::kSoundTestWindow },
                     { "Input Editor" }, [] { gResetAsked = true; }, DrawSettings,
                     { td::kCostumeColoursWindow, td::kExtraCharactersWindow, td::kProfileMoveEditorWindow,
                       td::kSoundPlayerWindow },
                     DrawEnhancements);
    AddConsoleCommands();
    return 0;
}

// The controllers, as LibUltraShip's control deck maps them (keyboard or gamepad; F1, Settings, Input Editor changes the
// mapping), read once a frame just before the game goes on, so the game's pad reads of the next frame see them. Each
// game pad has a controller of its own (src/pad_ports.h); the game is told which controllers are plugged in and which
// have a Rumble Pak (dev_pads_set_window_ports).
void ReadPads() {
    auto deck = gLus.ctx->GetChildren().GetFirst<LUS::ControlDeck>();
    OSContPad pads[MAXCONTROLLERS] = {};

    if (deck != nullptr) {
        auto devices = deck->GetConnectedPhysicalDeviceManager();
        const unsigned plugged = td::RoutePads(*devices);
        dev_pads_set_window_ports(plugged, td::RumblePorts(*devices) & plugged);
        deck->WriteToPad(pads);
    }
    for (int i = 0; i < 4 && i < MAXCONTROLLERS; i++) {
        dev_pads_set_window(i, static_cast<uint16_t>(pads[i].button & 0xFFFF), pads[i].stick_x, pads[i].stick_y);
    }
}

extern "C" void dev_inspector_frame(void* user) {
    (void)user;
    if (gLus.window == nullptr) {
        return;
    }
    // Frames the window leaves out (dev_inspector_skip_frames): the game runs them at once, unseen.
    if (gFrames != nullptr && gFrames() < gSkipUntil) {
        gBlender.Forget();
        return;
    }
    td::PlayerConsoleGameFrame();
    td::ExtraCharactersGameFrame();
    if (game_vars_overlay() == 1) {
        championship_draw_frame(); // the championship's Extended pool picks between runs, while the menus run
    }
    // At 60 pictures a second, first the one halfway from the frame before; where nothing can be blended, this frame's
    // own in its place (src/frame_blend.h).
    auto start = std::chrono::steady_clock::now();
    bool sixty = ReadFrameForBlending();
    gLus.window->SetTargetFps(sixty ? 60 : 30);
    if (sixty) {
        td::Matrices halfway = gBlender.Blend(0.5f);

        for (int i = 0; i < gControl.slow; i++) {
            DrawWindowFrame(halfway, false);
        }
    }
    for (int i = 0; i < gControl.slow; i++) {
        DrawWindowFrame();
    }
    if (sixty && gControl.slow == 1) {
        std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;

        gFrameRate.FrameTook(took.count());
    }
    while (gControl.paused && gControl.step == 0) {
        DrawWindowFrame();
    }
    if (gControl.step > 0) {
        gControl.step--;
    }
    ReadPads();
}

extern "C" void dev_inspector_splash(const uint8_t* faces) {
    if (gLus.window == nullptr) {
        return;
    }
    // The splash turns its cube at 60 frames a second; the game's frames go at 30 (dev_inspector_frame).
    gLus.window->SetTargetFps(60);
    bool open = td::RunSplash(gLus.window, faces, [] {
        auto deck = gLus.ctx->GetChildren().GetFirst<LUS::ControlDeck>();
        OSContPad pads[MAXCONTROLLERS] = {};

        if (deck != nullptr) {
            deck->WriteToPad(pads);
        }
        for (int i = 0; i < MAXCONTROLLERS; i++) {
            if (pads[i].button != 0) {
                return true;
            }
        }
        return false;
    });
    if (!open) {
        std::printf("dev-boot: the window was closed\n");
        dev_inspector_stop();
        std::exit(0);
    }
    gLus.window->SetTargetFps(30);
}

extern "C" void dev_inspector_set_command(int argc, char** argv) {
    gArgc = argc;
    gArgv = argv;
}

extern "C" void dev_inspector_stop(void) {
    game_sdk_set_rumble(nullptr); // the controllers go with the context, which stops their rumble
    sound_output_close();         // the sound device goes with the context
    td::StopLibUltraShip(&gLus);
}

extern "C" void dev_inspector_screenshots(const char* prefix, unsigned every) {
    gShotPrefix = prefix;
    gShotEvery = every;
    gShotNext = every;
}

extern "C" void dev_inspector_capture(const char* dir, const unsigned* frames, unsigned count) {
    gCaptureDir = dir;
    gCaptureFrames.assign(frames, frames + count);
}

extern "C" void dev_inspector_dump(const char* path, unsigned frame) {
    gDumpPath = path;
    gDumpFrame = frame;
}

extern "C" int dev_inspector_open_sound(void) {
    return td::OpenSoundOutput(gLus.ctx);
}

extern "C" void dev_inspector_use_save_file(void) {
    std::string path = Ship::Context::GetPathRelativeToAppDirectory("turnbuckle-dive.sram");

    game_sdk_sram_file(path.c_str());
}

extern "C" int dev_inspector_boot_screen(void) {
    auto cvars = gLus.ctx->GetChildren().GetFirst<Ship::ConsoleVariable>();

    return cvars->GetInteger(kBootScreen, DEV_BOOT_SCREEN_TURNBUCKLE_DIVE) == DEV_BOOT_SCREEN_TURNBUCKLE_DIVE
               ? DEV_BOOT_SCREEN_TURNBUCKLE_DIVE
               : DEV_BOOT_SCREEN_ORIGINAL;
}

extern "C" void dev_inspector_skip_frames(uint32_t until) {
    gSkipUntil = until;
}

extern "C" void dev_inspector_frames_from(uint32_t (*frames)(void)) {
    gFrames = frames;
}

extern "C" void dev_inspector_screenshot(const char* path, unsigned frame) {
    gShotPath = path;
    gShotFrame = frame;
}
