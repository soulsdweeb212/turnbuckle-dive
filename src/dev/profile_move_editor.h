// The Profile Move Editor window (F1, Enhancements, Profile Move Editor): gives profile 0x1C7, the one only character
// 0x20A (Giant-Stinger) fights with, moves of other profiles, from the same entry or from another of the same kind and
// shape (src/move_set.h says which, and how a move comes with its reversals and its hold). The changes are kept in td-extra-characters.json, its "profiles" section
// (src/dev/extra_file.h). Its Show button plays a move in the Move Viewer, which shows the changes but never makes
// them. C++ only.
#ifndef TD_PROFILE_MOVE_EDITOR_H
#define TD_PROFILE_MOVE_EDITOR_H

#include <memory>

namespace Ship {
class ConsoleVariable;
class Window;
} // namespace Ship

namespace td {

// The window's name, for the Enhancements menu.
inline constexpr const char* kProfileMoveEditorWindow = "Profile Move Editor";

// Gives the move set the changes kept in the file, and adds the window to the program's GUI, hidden;
// "gProfileMoveEditorShown" in the settings file remembers whether it is open. Call it before the game boots.
void AddProfileMoveEditorWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                                const std::shared_ptr<Ship::Window>& window);

} // namespace td

#endif
