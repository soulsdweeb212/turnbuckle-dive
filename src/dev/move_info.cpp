// The move information (src/dev/move_info.h).
//
// td-move-info.json, beside the settings file, holds only the user's own text:
//
//     {
//       "moves": {
//         "0x388": { "name": "the name you give it", "notes": "anything you want to keep about it" }
//       }
//     }
//
// Each key under "moves" is a move id in hexadecimal. The viewer writes "name" and "notes" and leaves any other key the
// user adds as it is. A move with neither is left out. The file is written whole to a file beside it first, which then
// takes its place, so a program that stops halfway leaves the old one. Deleting the file takes every name away.
#include "move_info.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <system_error>

#include <nlohmann/json.hpp>

#include "ship/core/Context.h"

namespace td {

namespace {

std::map<uint16_t, MoveInfo> gMoves;
nlohmann::json gFile = nlohmann::json::object(); // the whole file as read, with keys the viewer does not write
std::string gProblem;
bool gRead = false;
unsigned gChanges = 0;
bool gExists = false;
std::filesystem::file_time_type gStamp; // when the file was last changed, as read
std::chrono::steady_clock::time_point gLooked;

// A key under "moves" as the viewer writes it: 0x and three hexadecimal digits.
std::string Key(uint16_t move) {
    char key[8];

    std::snprintf(key, sizeof key, "0x%03X", move);
    return key;
}

// The move a key names, or -1 when it names none.
int MoveOfKey(const std::string& key) {
    char* end = nullptr;
    unsigned long id = std::strtoul(key.c_str(), &end, 16);

    return key.empty() || end == key.c_str() || *end != '\0' || id > 0xFFF ? -1 : static_cast<int>(id);
}

std::string Text(const nlohmann::json& entry, const char* field) {
    return entry.contains(field) && entry[field].is_string() ? entry[field].get<std::string>() : std::string();
}

void Read() {
    std::string path = MoveInfoPath();
    std::error_code error;
    auto stamp = std::filesystem::last_write_time(path, error);

    gChanges++;
    gMoves.clear();
    gProblem.clear();
    gFile = nlohmann::json::object();
    gFile["moves"] = nlohmann::json::object();
    gExists = !error;
    if (!gExists) {
        return; // no file yet: no names yet
    }
    gStamp = stamp;
    std::ifstream in(path);
    if (!in) {
        gProblem = "cannot be opened";
        return;
    }
    nlohmann::json file = nlohmann::json::parse(in, nullptr, false);
    if (file.is_discarded()) {
        gProblem = "is not JSON the viewer can read (a comma or quote out of place?)";
        return;
    }
    if (!file.is_object() || (file.contains("moves") && !file["moves"].is_object())) {
        gProblem = "does not hold its moves as the viewer writes them ({ \"moves\": { ... } })";
        return;
    }
    gFile = file;
    if (!gFile.contains("moves")) {
        gFile["moves"] = nlohmann::json::object();
    }
    for (auto& [key, value] : gFile["moves"].items()) {
        int move = MoveOfKey(key);

        if (move >= 0 && value.is_object()) {
            gMoves[static_cast<uint16_t>(move)] = { Text(value, "name"), Text(value, "notes") };
        }
    }
}

bool Write() {
    std::string path = MoveInfoPath();
    std::string temporary = path + ".new";
    {
        std::ofstream out(temporary, std::ios::trunc);

        if (!out) {
            std::printf("move viewer: cannot write %s\n", temporary.c_str());
            return false;
        }
        // Text the user typed that is not UTF-8 is written with U+FFFD in its place rather than lost whole.
        out << gFile.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) << "\n";
        if (!out) {
            std::printf("move viewer: cannot write %s\n", temporary.c_str());
            return false;
        }
    }
    std::remove(path.c_str());
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        std::printf("move viewer: cannot write %s\n", path.c_str());
        return false;
    }
    std::error_code error;
    auto stamp = std::filesystem::last_write_time(path, error);
    gExists = !error;
    if (gExists) {
        gStamp = stamp; // the viewer's own change, which need not be read back
    }
    return true;
}

} // namespace

std::string MoveInfoPath() {
    return Ship::Context::GetPathRelativeToAppDirectory(kMoveInfoFile);
}

void MoveInfoRefresh() {
    auto now = std::chrono::steady_clock::now();

    if (gRead && now - gLooked < std::chrono::seconds(1)) {
        return;
    }
    gLooked = now;
    if (gRead) {
        std::error_code error;
        auto stamp = std::filesystem::last_write_time(MoveInfoPath(), error);
        bool exists = !error;

        if (exists == gExists && (!exists || stamp == gStamp)) {
            return;
        }
    }
    MoveInfoRead();
}

void MoveInfoRead() {
    gRead = true;
    gLooked = std::chrono::steady_clock::now();
    Read();
}

unsigned MoveInfoChanges() {
    return gChanges;
}

const MoveInfo* FindMoveInfo(uint16_t move) {
    auto found = gMoves.find(move);

    return found != gMoves.end() ? &found->second : nullptr;
}

bool SetMoveInfo(uint16_t move, const MoveInfo& info) {
    if (!gProblem.empty() || move > 0xFFF) {
        return false;
    }
    nlohmann::json& moves = gFile["moves"];
    const std::string key = Key(move);
    nlohmann::json entry = nlohmann::json::object();

    // The move's entry as it is, keys the viewer does not write included, under the viewer's spelling of its key or
    // another ("0x0388", "0X388"), which then gives way to the viewer's.
    if (moves.contains(key) && moves[key].is_object()) {
        entry = moves[key];
    }
    for (auto it = moves.begin(); it != moves.end();) {
        if (it.key() != key && MoveOfKey(it.key()) == move) {
            if (entry.empty() && it.value().is_object()) {
                entry = it.value();
            }
            it = moves.erase(it);
        } else {
            ++it;
        }
    }
    if (info.name.empty()) {
        entry.erase("name");
    } else {
        entry["name"] = info.name;
    }
    if (info.notes.empty()) {
        entry.erase("notes");
    } else {
        entry["notes"] = info.notes;
    }
    if (entry.empty()) {
        moves.erase(key);
        gMoves.erase(move);
    } else {
        moves[key] = entry;
        gMoves[move] = info;
    }
    gChanges++;
    return Write();
}

const std::string& MoveInfoProblem() {
    return gProblem;
}

} // namespace td
