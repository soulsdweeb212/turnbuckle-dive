// td-extra-characters.json (src/dev/extra_file.h).
#include "extra_file.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>

#include "ship/core/Context.h"

namespace td {

namespace {

constexpr const char* kFile = "td-extra-characters.json";
constexpr const char* kOldFile = "td-alt-wrestler.json"; // its name up to version 0.1.0

} // namespace

std::string ExtraFilePath() {
    static bool sChecked = false;
    std::string path = Ship::Context::GetPathRelativeToAppDirectory(kFile);

    if (!sChecked) {
        std::string old = Ship::Context::GetPathRelativeToAppDirectory(kOldFile);
        std::error_code ec;

        sChecked = true;
        if (!std::filesystem::exists(path, ec) && std::filesystem::exists(old, ec)) {
            std::filesystem::rename(old, path, ec);
            if (ec) {
                std::printf("extra characters: cannot rename %s to %s (%s); every character keeps its defaults\n",
                            old.c_str(), path.c_str(), ec.message().c_str());
            } else {
                std::printf("extra characters: %s is now %s\n", old.c_str(), path.c_str());
            }
        }
    }
    return path;
}

nlohmann::json ExtraFileRead(std::string* problem) {
    std::string path = ExtraFilePath();
    std::ifstream in(path);

    problem->clear();
    if (!in) {
        return nlohmann::json::object();
    }
    nlohmann::json file = nlohmann::json::parse(in, nullptr, false);

    if (file.is_discarded() || !file.is_object()) {
        *problem = path + " is not a file the port wrote";
        return nlohmann::json::object();
    }
    return file;
}

bool ExtraFileWrite(const char* section, const nlohmann::json& value) {
    std::string problem;
    nlohmann::json file = ExtraFileRead(&problem); // a file that is not the port's is written anew
    std::string path = ExtraFilePath();
    std::string temporary = path + ".new";

    if (value.is_null()) {
        file.erase(section);
    } else {
        file[section] = value;
    }
    {
        std::ofstream out(temporary, std::ios::trunc);

        if (!out) {
            std::printf("extra characters: cannot write %s\n", temporary.c_str());
            return false;
        }
        out << file.dump(2) << "\n";
    }
    std::remove(path.c_str());
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        std::printf("extra characters: cannot write %s\n", path.c_str());
        return false;
    }
    return true;
}

} // namespace td
