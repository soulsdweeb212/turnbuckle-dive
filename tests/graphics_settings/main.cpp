// Checks the graphics settings' values in the settings file (src/graphics_settings.h), with a settings file of its own,
// so no window is needed:
// - each value is brought to the nearest one the menu can choose, whatever the file holds;
// - CheckGraphicsSettings corrects a file's bad values, keeps good ones, reads a whole-number resolution, and adds no
//   setting that the file does not have, so that LibUltraShip's starting values stay;
// - the port's names for the settings are LibUltraShip's (LUS_CVARS, from its cmake/cvars.cmake).
// Prints what failed and ends with code 1; ends with 0 when all is right.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>

#include "graphics_settings.h"
#include "ship/config/Config.h"
#include "ship/config/ConsoleVariable.h"

namespace {

constexpr const char* kFile = "test_graphics_settings.cfg.json";

int gFailures = 0;

void Expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        gFailures++;
    }
}

// The settings read from a file that holds these CVars, after CheckGraphicsSettings.
std::shared_ptr<Ship::ConsoleVariable> Checked(const char* cvarsJson) {
    std::ofstream(kFile) << "{ \"CVars\": " << cvarsJson << " }";
    auto cvars = std::make_shared<Ship::ConsoleVariable>(std::make_shared<Ship::Config>(kFile));

    td::CheckGraphicsSettings(*cvars);
    return cvars;
}

void CheckValues() {
    Expect(td::ValidResolution(1.0f) == 1.0f, "resolution 1");
    Expect(td::ValidResolution(0.75f) == 0.75f, "resolution 0.75");
    Expect(td::ValidResolution(1.1f) == 1.1f, "a resolution between the slider's steps");
    Expect(td::ValidResolution(0.0f) == td::kLeastResolution, "resolution 0");
    Expect(td::ValidResolution(-3.0f) == td::kLeastResolution, "a resolution below 0");
    Expect(td::ValidResolution(100.0f) == td::kMostResolution, "resolution 100");
    Expect(td::ValidResolution(std::nanf("")) == 1.0f, "a resolution that is not a number");
    Expect(td::ValidResolution(std::numeric_limits<float>::infinity()) == 1.0f, "an infinite resolution");

    const int samples[][2] = { { -1, 1 }, { 0, 1 }, { 1, 1 }, { 2, 2 }, { 3, 2 }, { 4, 4 }, { 7, 4 }, { 8, 8 },
                               { 16, 8 }, { 1000000, 8 } };
    for (auto [value, valid] : samples) {
        Expect(td::ValidAntiAliasing(value) == valid, "anti-aliasing samples");
    }
    const int filters[][2] = { { -1, 0 }, { 0, 0 }, { 1, 1 }, { 2, 2 }, { 3, 0 } };
    for (auto [value, valid] : filters) {
        Expect(td::ValidTextureFilter(value) == valid, "a texture filter");
    }
    const int rates[][2] = { { -1, 30 }, { 0, 30 }, { 30, 30 }, { 44, 30 }, { 50, 60 }, { 60, 60 }, { 120, 60 } };
    for (auto [value, valid] : rates) {
        Expect(td::ValidFrameRate(value) == valid, "a frame rate");
    }
}

void CheckFile() {
    auto bad = Checked("{ \"gInternalResolution\": 50.0, \"gMSAAValue\": 300, \"gTextureFilter\": 9, \"gFrameRate\": 120 }");
    Expect(bad->GetFloat(td::kInternalResolution, -1.0f) == td::kMostResolution, "a file's bad resolution");
    Expect(bad->GetInteger(td::kAntiAliasing, -1) == 8, "a file's bad anti-aliasing");
    Expect(bad->GetInteger(td::kTextureFilter, -1) == 0, "a file's bad texture filter");
    Expect(bad->GetInteger(td::kFrameRate, -1) == 60, "a file's bad frame rate");

    auto good = Checked("{ \"gInternalResolution\": 1.5, \"gMSAAValue\": 4, \"gTextureFilter\": 2 }");
    Expect(good->GetFloat(td::kInternalResolution, -1.0f) == 1.5f, "a file's good resolution");
    Expect(good->GetInteger(td::kAntiAliasing, -1) == 4, "a file's good anti-aliasing");
    Expect(good->GetInteger(td::kTextureFilter, -1) == 2, "a file's good texture filter");

    Expect(Checked("{ \"gInternalResolution\": 2 }")->GetFloat(td::kInternalResolution, -1.0f) == 2.0f,
           "a file's whole-number resolution");
    // LibUltraShip does not read these, so they are left as they are.
    auto words = Checked("{ \"gInternalResolution\": \"big\", \"gMSAAValue\": 4.5, \"gTextureFilter\": \"none\" }");
    Expect(words->GetFloat(td::kInternalResolution, 1.0f) == 1.0f, "a file's resolution in words");
    Expect(words->GetInteger(td::kAntiAliasing, 1) == 1, "a file's anti-aliasing that is not a whole number");
    Expect(words->GetInteger(td::kTextureFilter, 0) == 0, "a file's texture filter in words");

    auto empty = Checked("{ \"gOpenMenuBar\": 1 }");
    for (const char* name : { td::kInternalResolution, td::kAntiAliasing, td::kTextureFilter, td::kFrameRate }) {
        Expect(empty->Get(name) == nullptr, "a setting the file does not have");
    }
    std::remove(kFile);
}

void CheckNames() {
    const char* lus[] = { LUS_CVARS };
    const char* port[] = { td::kInternalResolution, td::kAntiAliasing, td::kTextureFilter, td::kVsync,
                           td::kBorderlessFullscreen };

    static_assert(sizeof(lus) == sizeof(port));
    for (size_t i = 0; i < sizeof(port) / sizeof(port[0]); i++) {
        Expect(std::strcmp(lus[i], port[i]) == 0, port[i]);
    }
}

} // namespace

int main() {
    CheckValues();
    CheckFile();
    CheckNames();
    if (gFailures == 0) {
        std::printf("graphics_settings: all right\n");
    }
    return gFailures == 0 ? 0 : 1;
}
