// The Move Viewer window (F1, Debug, Move Viewer): plays the moves of a wrestler's profile on two stand-in wrestlers in
// a scene of the window's own, on any screen of the game. It lists the 279 entries of the profile's move table
// (src/dev/move_entries.h), by default only the grapples, strikes, turnbuckle moves and dives the profile has; "All
// moves" lists every entry. It only shows: the Profile Move Editor (src/dev/profile_move_editor.h) changes moves. The
// stand-ins are always AKI man and THQ man, since who plays a move does not change it; choosing another profile keeps
// the entry, so one move can be seen profile after profile. The first stand-in plays the entry's animations, and in a
// grapple, a counter or a hold the second plays the other side. Both are built, posed and drawn by the game's own code,
// in memory of the viewer's own (src/dev/move_viewer_game.h), so the game plays on exactly as it would without the
// window. C++ only.
#ifndef TD_MOVE_VIEWER_H
#define TD_MOVE_VIEWER_H

#include <cstdint>
#include <memory>
#include <string>

namespace Fast {
class Interpreter;
} // namespace Fast

namespace Ship {
class ConsoleVariable;
class Window;
} // namespace Ship

namespace td {

// The window's name, for the Debug menu.
inline constexpr const char* kMoveViewerWindow = "Move Viewer";

// Adds the window to the program's GUI, hidden; "gMoveViewerShown" in the settings file remembers whether it is open.
void AddMoveViewerWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                         const std::shared_ptr<Ship::Window>& window);

// Opens the window on entry `entry` of profile `profile` (the Profile Move Editor's Show).
void MoveViewerShow(uint16_t profile, int entry);

// A profile as the window's list of profiles shows it: its number and the characters that fight with it, those with a
// name first ("0x137  Sting, ..."); its number alone while the viewer cannot make its scene yet.
std::string MoveViewerProfileName(uint16_t profile);

// Call in every window frame that draws the game's frame `frame` (a display list), on the game's thread while the game
// waits, after the GUI is drawn and before Interpreter::Run. Returns the list to run in its place: `frame` itself while
// the window is closed; else a list that runs `frame`, then the viewer's picture into a framebuffer of the viewer's own
// (G_SETFB, G_RESETFB), which the window shows. The viewer's list stays as it is until the next call.
const void* MoveViewerFrame(Fast::Interpreter& interp, const void* frame);

} // namespace td

#endif
