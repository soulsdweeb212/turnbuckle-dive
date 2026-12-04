// Checks the file of move information of the Move Viewer and the Profile Move Editor, td-move-info.json
// (src/dev/move_info.h), in the folder SHIP_HOME names (the test sets it to one of its own), so no window is needed:
// - with no file there are no names, and the first name given writes the file;
// - a file changed by hand is read whole, the keys the viewer does not write are kept when it writes, and a move whose
//   key is spelled another way ("0x03a6") is written back under the viewer's spelling, its own keys kept;
// - a move left with nothing in it is taken out of the file;
// - a broken file gives no names and is never written over;
// - a name given counts as a change (MoveInfoChanges), so that the other window takes its copy again.
// Prints what failed and ends with code 1; ends with 0 when all is right.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>

#include "dev/move_info.h"

namespace {

int gFailures = 0;

void Expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        gFailures++;
    }
}

std::string Contents() {
    std::ifstream in(td::MoveInfoPath());
    std::stringstream s;

    s << in.rdbuf();
    return s.str();
}

nlohmann::json Parsed() {
    return nlohmann::json::parse(Contents(), nullptr, false);
}

void WriteByHand(const char* text) {
    std::ofstream(td::MoveInfoPath(), std::ios::trunc) << text;
    td::MoveInfoRead();
}

} // namespace

int main() {
    std::remove(td::MoveInfoPath().c_str());
    td::MoveInfoRead();
    Expect(td::MoveInfoProblem().empty(), "no file is no problem");
    Expect(td::FindMoveInfo(0x123) == nullptr, "no file, no names");

    unsigned changes = td::MoveInfoChanges();
    Expect(td::SetMoveInfo(0x123, { "First name", "Some notes" }), "the first name writes the file");
    Expect(td::MoveInfoChanges() != changes, "a name given is a change that the other window sees");
    nlohmann::json file = Parsed();
    Expect(!file.is_discarded() && file["moves"]["0x123"]["name"] == "First name" &&
               file["moves"]["0x123"]["notes"] == "Some notes",
           "the file holds the name and notes under 0x123");
    td::MoveInfoRead();
    const td::MoveInfo* info = td::FindMoveInfo(0x123);
    Expect(info != nullptr && info->name == "First name" && info->notes == "Some notes", "read back as written");

    WriteByHand(R"({ "other": 1, "moves": { "0x2BB": { "name": "x", "mine": "kept" },
                    "0x03a6": { "name": "y", "mine": 2 }, "nonsense": { "name": "z" } } })");
    Expect(td::MoveInfoProblem().empty(), "a file changed by hand is read");
    info = td::FindMoveInfo(0x3A6);
    Expect(info != nullptr && info->name == "y", "a key spelled another way names its move");
    Expect(td::FindMoveInfo(0x123) == nullptr, "a move taken out by hand is gone");
    Expect(td::SetMoveInfo(0x2BB, { "New", "" }), "a name changes");
    file = Parsed();
    Expect(file["other"] == 1, "a key of the file's own is kept");
    Expect(file["moves"]["0x2BB"]["name"] == "New" && file["moves"]["0x2BB"]["mine"] == "kept" &&
               !file["moves"]["0x2BB"].contains("notes"),
           "the move's own key is kept, and empty notes are left out");
    Expect(file["moves"].contains("nonsense"), "a key that names no move is kept as it is");
    Expect(td::SetMoveInfo(0x3A6, { "", "" }), "a name is taken away");
    file = Parsed();
    Expect(!file["moves"].contains("0x03a6") && file["moves"]["0x3A6"]["mine"] == 2 &&
               !file["moves"]["0x3A6"].contains("name"),
           "the other spelling gives way to the viewer's, with the move's own key");
    Expect(td::FindMoveInfo(0x3A6) == nullptr || td::FindMoveInfo(0x3A6)->name.empty(), "no name for 0x3A6");
    Expect(td::SetMoveInfo(0x123, { "", "only notes" }) && td::SetMoveInfo(0x123, { "", "" }), "notes come and go");
    file = Parsed();
    Expect(!file["moves"].contains("0x123"), "a move left with nothing is taken out");

    WriteByHand("{ \"moves\": { \"0x2BB\": { \"name\": \"broken\" }, }");
    Expect(!td::MoveInfoProblem().empty(), "a broken file is a problem");
    Expect(td::FindMoveInfo(0x2BB) == nullptr, "a broken file gives no names");
    std::string before = Contents();
    Expect(!td::SetMoveInfo(0x2BB, { "over", "" }), "a broken file is not written");
    Expect(Contents() == before, "a broken file stays as it was");
    WriteByHand("[1, 2]");
    Expect(!td::MoveInfoProblem().empty(), "a file that is not an object of moves is a problem");

    std::remove(td::MoveInfoPath().c_str());
    if (gFailures == 0) {
        std::printf("move info: all checks passed\n");
    }
    return gFailures == 0 ? 0 : 1;
}
