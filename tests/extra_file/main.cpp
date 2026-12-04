// Checks td-extra-characters.json (src/dev/extra_file.h), the file of the Extra Characters window and the Profile Move
// Editor, in the folder SHIP_HOME names (the test sets it to one of its own), so no window is needed:
// - an old td-alt-wrestler.json, alone, becomes td-extra-characters.json the first time the file is wanted, as it was;
// - writing one section keeps the other as it is, and writing a section as null takes it out;
// - a broken file gives no sections and says why, and writing a section then starts the file anew;
// - with no file there are no sections, and no problem.
// Prints what failed and ends with code 1; ends with 0 when all is right.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "ship/core/Context.h"

#include "dev/extra_file.h"

namespace {

int gFailures = 0;

void Expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        gFailures++;
    }
}

void WriteByHand(const std::string& path, const char* text) {
    std::ofstream out(path, std::ios::trunc);

    out << text;
}

nlohmann::json OnDisk(const std::string& path) {
    std::ifstream in(path);

    return nlohmann::json::parse(in, nullptr, false);
}

} // namespace

int main() {
    std::string old = Ship::Context::GetPathRelativeToAppDirectory("td-alt-wrestler.json");
    std::string path = Ship::Context::GetPathRelativeToAppDirectory("td-extra-characters.json");
    std::string problem;

    std::remove(path.c_str());
    WriteByHand(old, R"({ "characters": { "0x20A": { "name": "Giant-<Stinger>" } } })");

    nlohmann::json file = td::ExtraFileRead(&problem);
    Expect(td::ExtraFilePath() == path, "the file is td-extra-characters.json");
    Expect(!std::filesystem::exists(old) && std::filesystem::exists(path), "the old file is renamed");
    Expect(problem.empty() && file["characters"]["0x20A"]["name"] == "Giant-<Stinger>",
           "the renamed file is read as it was");

    nlohmann::json profiles = { { "0x1C7", { { "moves", { { "0x012", { { "from", "0x137" } } } } } } } };
    Expect(td::ExtraFileWrite("profiles", profiles), "a section is written");
    file = OnDisk(path);
    Expect(file["profiles"] == profiles && file["characters"]["0x20A"]["name"] == "Giant-<Stinger>",
           "the other section is kept");
    Expect(!std::filesystem::exists(path + ".new"), "no file is left beside it");
    Expect(td::ExtraFileWrite("characters", nullptr), "a section is taken out");
    file = OnDisk(path);
    Expect(!file.contains("characters") && file["profiles"] == profiles, "only that section is taken out");

    WriteByHand(path, R"({ "profiles": { "0x1C7": )");
    file = td::ExtraFileRead(&problem);
    Expect(!problem.empty() && file.empty(), "a broken file gives no sections and says why");
    Expect(td::ExtraFileWrite("characters", { { "0x006", { { "name", "<Babodabo>" } } } }),
           "a section is written over a broken file");
    file = OnDisk(path);
    Expect(file.size() == 1 && file["characters"]["0x006"]["name"] == "<Babodabo>", "the file starts anew");

    std::remove(path.c_str());
    file = td::ExtraFileRead(&problem);
    Expect(problem.empty() && file.empty(), "no file: no sections, no problem");

    std::printf("%s\n", gFailures == 0 ? "extra file: all checks passed" : "extra file: some checks failed");
    return gFailures == 0 ? 0 : 1;
}
