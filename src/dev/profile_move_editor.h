// The Profile Move Editor window (F1, Enhancements, Profile Move Editor): edits the edited move profiles
// (src/move_set.h), five profiles of the game each played only by a character the original game never puts in a
// match. Each starts from a wrestler's profile and takes moves of other profiles, from the same entry or from another
// of the same kind and shape; an on/off says whether the game gets them, and Extra Characters can give one that is set
// up to a character in a place. They are kept in td-extra-characters.json, its "profiles" section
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

// Gives the edited move profiles what the file keeps and the on/off the settings keep ("gProfileMoveEditor.Enabled"),
// and adds the window to the program's GUI, hidden; "gProfileMoveEditorShown" in the settings file remembers whether
// it is open. Call it before the game boots.
void AddProfileMoveEditorWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                                const std::shared_ptr<Ship::Window>& window);

} // namespace td

#endif
