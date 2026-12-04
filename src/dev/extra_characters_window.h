// The Extra Characters window (F1, Enhancements, Extra Characters): puts characters the game never offers on the
// select pages that have room (src/extra_characters.h says which and how). C++ only.
#ifndef TD_EXTRA_CHARACTERS_WINDOW_H
#define TD_EXTRA_CHARACTERS_WINDOW_H

#include <memory>

namespace Ship {
class ConsoleVariable;
class Window;
} // namespace Ship

namespace td {

// The window's name, for the Enhancements menu.
inline constexpr const char* kExtraCharactersWindow = "Extra Characters";

// Gives the game the setting kept in the settings file and the characters' data kept in td-extra-characters.json,
// and adds the window to the program's GUI, hidden; "gExtraCharactersShown" in the settings file remembers whether
// it is open. Call it before the game boots, which puts the characters in their places (extra_characters_apply).
void AddExtraCharactersWindow(const std::shared_ptr<Ship::ConsoleVariable>& cvars,
                              const std::shared_ptr<Ship::Window>& window);

// At each of the game's frame hand-offs: a change made in the window takes effect here while the menus run, and waits
// for the end of a match while one runs.
void ExtraCharactersGameFrame();

} // namespace td

#endif
