// The graphics settings (graphics_settings.h).
#include "graphics_settings.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "fast/Fast3dWindow.h"
#include "fast/backends/gfx_rendering_api.h"
#include "fast/interpreter.h"
#include "frame_blend.h"
#include "ship/config/Config.h"
#include "ship/config/ConsoleVariable.h"
#include "ship/core/Context.h"

namespace td {

namespace {

// The slider's step, a quarter of the picture's size in the window.
constexpr float kResolutionStep = 0.25f;

constexpr const char* kNextStart = "From the next start or Reset";

// LibUltraShip's names for its renderers (Fast3dWindow::GetWindowBackendName, which only names the one in use).
const char* RendererName(int32_t backend) {
    switch (backend) {
        case Fast::FAST3D_DXGI_DX11:
            return "DirectX 11";
        case Fast::FAST3D_SDL_OPENGL:
            return "OpenGL";
        case Fast::FAST3D_SDL_METAL:
            return "Metal";
        default:
            return "Unknown";
    }
}

void DrawFullscreen(Fast::Fast3dWindow& window, Ship::ConsoleVariable& cvars) {
    bool fullscreen = window.IsFullscreen();
    std::string label = "Fullscreen";
    const char* key = window.GetKeyName(window.GetFullscreenScancode());

    if (key != nullptr && key[0] != '\0') {
        label += std::string(" (") + key + ")";
    }
    if (ImGui::Checkbox((label + "###fullscreen").c_str(), &fullscreen)) {
        window.SetFullscreen(fullscreen);
    }
    // DirectX 11's fullscreen is always a borderless window, so it has no such choice.
    if (window.SupportsWindowedFullscreen()) {
        bool borderless = cvars.GetInteger(kBorderlessFullscreen, 0) != 0;

        if (ImGui::Checkbox("Borderless fullscreen", &borderless)) {
            cvars.SetInteger(kBorderlessFullscreen, borderless);
            cvars.Save();
        }
        ImGui::SetItemTooltip("Fullscreen is a window as big as the screen, which other windows can cover.\n"
                              "It takes effect the next time fullscreen is turned on.");
    }
}

void DrawResolution(Fast::Fast3dWindow& window, Ship::ConsoleVariable& cvars) {
    float resolution = ValidResolution(cvars.GetFloat(kInternalResolution, 1.0f));
    int steps = (int)std::lround(resolution / kResolutionStep);
    uint32_t width = 0;
    uint32_t height = 0;

    if (auto interp = window.GetInterpreterWeak().lock()) {
        interp->GetCurDimensions(&width, &height);
    }
    std::string label = std::to_string(std::lround(resolution * 100.0f)) + "%% (" + std::to_string(width) + " x " +
                        std::to_string(height) + ")";
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    if (ImGui::SliderInt("Internal resolution", &steps, (int)(kLeastResolution / kResolutionStep),
                         (int)(kMostResolution / kResolutionStep), label.c_str(), ImGuiSliderFlags_NoInput)) {
        resolution = (float)steps * kResolutionStep;
        cvars.SetFloat(kInternalResolution, resolution);
        window.SetResolutionMultiplier(resolution);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        cvars.Save();
    }
    ImGui::SetItemTooltip("The size the game is drawn at, next to its size in the window (100%%).\n"
                          "More is smoother and costs more; less costs less.");
}

void DrawAntiAliasing(Fast::Fast3dWindow& window, Ship::ConsoleVariable& cvars) {
    int samples = ValidAntiAliasing(cvars.GetInteger(kAntiAliasing, 1));
    bool changed = false;

    ImGui::TextUnformatted("Anti-aliasing (MSAA)");
    ImGui::SetItemTooltip("Smooths the edges of wrestlers, ropes and the ring. More samples cost more.\n"
                          "A graphics card that cannot do as many does as many as it can.");
    changed |= ImGui::RadioButton("Off", &samples, 1);
    for (int choice : { 2, 4, 8 }) {
        ImGui::SameLine();
        changed |= ImGui::RadioButton((std::to_string(choice) + "x").c_str(), &samples, choice);
    }
    if (changed) {
        cvars.SetInteger(kAntiAliasing, samples);
        cvars.Save();
        window.SetMsaaLevel((uint32_t)samples);
    }
}

// Read when the window starts: the shaders are made for one filter.
void DrawTextureFilter(Ship::ConsoleVariable& cvars) {
    int filter = ValidTextureFilter(cvars.GetInteger(kTextureFilter, Fast::FILTER_THREE_POINT));
    bool changed = false;

    ImGui::TextUnformatted("Texture filter");
    changed |= ImGui::RadioButton("Three-point (the N64's)", &filter, Fast::FILTER_THREE_POINT);
    changed |= ImGui::RadioButton("Linear", &filter, Fast::FILTER_LINEAR);
    changed |= ImGui::RadioButton("None (sharp pixels)", &filter, Fast::FILTER_NONE);
    ImGui::TextDisabled("%s", kNextStart);
    if (changed) {
        cvars.SetInteger(kTextureFilter, filter);
        cvars.Save();
    }
}

void DrawVsync(Fast::Fast3dWindow& window, Ship::ConsoleVariable& cvars) {
    bool vsync = cvars.GetInteger(kVsync, 1) != 0;

    // DirectX 11 cannot do without it on every computer.
    ImGui::BeginDisabled(!window.CanDisableVerticalSync());
    if (ImGui::Checkbox("VSync", &vsync)) {
        cvars.SetInteger(kVsync, vsync);
        cvars.Save();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Shows each picture whole, when the screen is ready for it. Without it a picture can be torn.\n"
                          "The game runs at its own speed either way.");
}

void DrawFrameRate(Fast::Fast3dWindow& window, Ship::ConsoleVariable& cvars) {
    int rate = ValidFrameRate(cvars.GetInteger(kFrameRate, 30));
    uint32_t screen = window.GetCurrentRefreshRate();
    bool changed = false;

    ImGui::TextUnformatted("Frame rate");
    ImGui::SetItemTooltip("The game makes 30 pictures a second. With 60, a picture halfway between is drawn between\n"
                          "every two of them, so movement is smoother. The game runs at its own speed either way.\n"
                          "60 costs twice the drawing, and needs a screen that shows 60 a second.");
    changed |= ImGui::RadioButton("30 (the game's)", &rate, 30);
    ImGui::SameLine();
    changed |= ImGui::RadioButton("60", &rate, 60);
    if (rate == 60 && screen != 0 && screen < kLeastScreenFor60) {
        ImGui::TextDisabled("This screen shows %u a second, so the game stays at 30", screen);
    }
    if (changed) {
        cvars.SetInteger(kFrameRate, rate);
        cvars.Save();
    }
}

// Where there is more than one (Windows). It takes effect from the next start, which StartLibUltraShip
// (src/context.cpp) makes with the settings file's renderer; where OpenGL cannot draw, with DirectX 11 in its place.
void DrawRenderer(Fast::Fast3dWindow& window, Ship::Config& config) {
    auto backends = window.GetAvailableWindowBackends();
    if (backends == nullptr || backends->size() < 2) {
        return;
    }
    int32_t chosen = config.GetInt("Window.Backend.Id", window.GetWindowBackend());

    ImGui::Separator();
    ImGui::TextUnformatted("Renderer");
    for (int32_t backend : *backends) {
        if (ImGui::RadioButton(RendererName(backend), chosen == backend) && chosen != backend) {
            config.SetInt("Window.Backend.Id", backend);
            config.SetString("Window.Backend.Name", RendererName(backend));
            config.Save();
        }
    }
    ImGui::TextDisabled("%s; now: %s", kNextStart, RendererName(window.GetWindowBackend()));
}

} // namespace

float ValidResolution(float value) {
    return std::isfinite(value) ? std::clamp(value, kLeastResolution, kMostResolution) : 1.0f;
}

int ValidAntiAliasing(int value) {
    return value >= 8 ? 8 : value >= 4 ? 4 : value >= 2 ? 2 : 1;
}

int ValidTextureFilter(int value) {
    return value == Fast::FILTER_LINEAR || value == Fast::FILTER_NONE ? value : (int)Fast::FILTER_THREE_POINT;
}

int ValidFrameRate(int value) {
    return value >= 45 ? 60 : 30;
}

void CheckGraphicsSettings(Ship::ConsoleVariable& cvars) {
    using Type = Ship::ConsoleVariableType;

    // LibUltraShip reads a setting only when it has the setting's type, else its starting value; so a setting of
    // another type needs no correction. But a whole number in the file is an integer, also where it means a resolution.
    if (auto resolution = cvars.Get(kInternalResolution)) {
        if (resolution->Type == Type::Integer) {
            cvars.SetFloat(kInternalResolution, ValidResolution((float)resolution->Integer));
        } else if (resolution->Type == Type::Float) {
            cvars.SetFloat(kInternalResolution, ValidResolution(resolution->Float));
        }
    }
    if (auto samples = cvars.Get(kAntiAliasing); samples != nullptr && samples->Type == Type::Integer) {
        cvars.SetInteger(kAntiAliasing, ValidAntiAliasing(samples->Integer));
    }
    if (auto filter = cvars.Get(kTextureFilter); filter != nullptr && filter->Type == Type::Integer) {
        cvars.SetInteger(kTextureFilter, ValidTextureFilter(filter->Integer));
    }
    if (auto rate = cvars.Get(kFrameRate); rate != nullptr && rate->Type == Type::Integer) {
        cvars.SetInteger(kFrameRate, ValidFrameRate(rate->Integer));
    }
}

void DrawGraphicsSettings(const std::shared_ptr<Fast::Fast3dWindow>& window) {
    auto& parts = window->GetContext()->GetChildren();
    auto cvars = parts.GetFirst<Ship::ConsoleVariable>();
    auto config = parts.GetFirst<Ship::Config>();

    DrawFullscreen(*window, *cvars);
    DrawVsync(*window, *cvars);
    DrawFrameRate(*window, *cvars);
    ImGui::Separator();
    DrawResolution(*window, *cvars);
    DrawAntiAliasing(*window, *cvars);
    ImGui::Separator();
    DrawTextureFilter(*cvars);
    DrawRenderer(*window, *config);
}

} // namespace td
