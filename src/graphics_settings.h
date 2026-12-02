// The graphics settings: what the window does with the game's picture, chosen in the F1 menu's Settings menu, under
// Graphics. LibUltraShip does the work and keeps each value in the program's settings file; this file draws the items
// and keeps the values in range. Left alone, every setting keeps its starting value, and the game looks and costs the
// same as without them. C++ only.
#ifndef TD_GRAPHICS_SETTINGS_H
#define TD_GRAPHICS_SETTINGS_H

#include <memory>

namespace Fast {
class Fast3dWindow;
} // namespace Fast
namespace Ship {
class ConsoleVariable;
} // namespace Ship

namespace td {

// The settings file's names for the settings ("CVars"). LibUltraShip chose them (its cmake/cvars.cmake).
constexpr const char* kInternalResolution = "gInternalResolution";
constexpr const char* kAntiAliasing = "gMSAAValue";
constexpr const char* kTextureFilter = "gTextureFilter";
constexpr const char* kVsync = "gVsyncEnabled";
constexpr const char* kBorderlessFullscreen = "gSdlWindowedFullscreen";

// How many pictures the window draws a second, 30 or 60 (src/frame_blend.h). The port's own name; the window looks it up
// at each game frame (src/dev/inspector.cpp).
constexpr const char* kFrameRate = "gFrameRate";

// The internal resolution, in multiples of the picture's size in the window: 0.5 to 2.
constexpr float kLeastResolution = 0.5f;
constexpr float kMostResolution = 2.0f;

// The setting a value from the settings file stands for, which someone may have edited: the nearest one that the menu
// can choose (any internal resolution in range is kept). Anti-aliasing is 1 (off), 2, 4 or 8 samples a pixel. The frame
// rate is 30 (the game's own) or 60.
float ValidResolution(float value);
int ValidAntiAliasing(int value);
int ValidTextureFilter(int value);
int ValidFrameRate(int value);

// Corrects the settings' values that are out of range. Call it before the window starts (Fast3dWindow::Init), which
// reads them as they are: DirectX 11 looks the number of samples up in a table without checking it.
void CheckGraphicsSettings(Ship::ConsoleVariable& cvars);

// Draws the settings' items, for a menu (ImGui calls).
void DrawGraphicsSettings(const std::shared_ptr<Fast::Fast3dWindow>& window);

} // namespace td

#endif
