// The move information (src/dev/move_info.cpp): the names and notes the user gives moves in the Move Viewer and the
// Profile Move Editor, kept in td-move-info.json beside the settings file. A move is known by its move id, the game's
// own number for it (an entry's nameId), which is the same in every profile that has the move, so a name given once,
// in either window, shows wherever the move is.
#ifndef TD_MOVE_INFO_H
#define TD_MOVE_INFO_H

#include <cstdint>
#include <string>

namespace td {

inline constexpr const char* kMoveInfoFile = "td-move-info.json";

struct MoveInfo {
    std::string name;
    std::string notes;
};

// Reads the file again when it has changed on disk since it was read (looked at once a second at most; the first call
// reads it), so that changes made to it by hand show.
void MoveInfoRefresh();
// Reads the file now (the test of the file, tests/move_info).
void MoveInfoRead();
// Counts the changes: each time the file is read, and each SetMoveInfo, so that a window that keeps a copy of some of
// the information can tell when to take it again (the other window may have changed it).
unsigned MoveInfoChanges();
// What the user gave move `move` (a move id), or nullptr for nothing.
const MoveInfo* FindMoveInfo(uint16_t move);
// Gives move `move` this information and writes the file. An empty name or empty notes are left out of the move's
// entry, and an entry left with nothing in it is taken out. False when the file cannot be used (MoveInfoProblem: then
// nothing is written) or cannot be written.
bool SetMoveInfo(uint16_t move, const MoveInfo& info);
// Why the file cannot be used, or "" when it can (also when there is no file yet). While it cannot, the viewer shows
// no names from it and never writes it, so that nothing in it is lost.
const std::string& MoveInfoProblem();
// Where the file is.
std::string MoveInfoPath();

} // namespace td

#endif
