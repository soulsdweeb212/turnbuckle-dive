// The fields of a move-table entry, shared by the Move List (src/dev/move_list.cpp) and the Move Viewer
// (src/dev/move_viewer.cpp). An entry is six 32-bit words; when a wrestler starts the move, the game unpacks it into
// the wrestler's WrMove (func_800A7C40 and unpackMoveRecord, in the decompilation). Names and order are WrMove's
// (include/wrestler.h in the decompilation); a meaning is given only where the decompilation has shown it.
#ifndef TD_MOVE_FIELDS_H
#define TD_MOVE_FIELDS_H

#include <cstddef>
#include <cstdint>

namespace td {

// One field, as unpackMoveRecord takes it: `bits` bits of word `word` from bit `shift`. A signed field is a 6-bit value
// whose bit 5 the game extends into the byte's top bits.
struct MoveField {
    const char* name;
    uint8_t word;
    uint8_t shift;
    uint8_t bits;
    bool sign;
    const char* meaning; // "" when not known
};

inline constexpr MoveField kMoveFields[] = {
    { "unk38C", 0, 0, 11, false, "picks the reversal the receiver gets (func_800A8D14); shared by a move's reversals" },
    { "nameId", 5, 5, 12, false, "the move's id: the game's own number for this move, the same in every profile" },
    { "power", 0, 11, 6, false, "base damage" },
    { "spiritGainSelf", 0, 17, 6, true, "spirit added to the doer when it hits" },
    { "spiritDeltaTarget", 0, 23, 6, true, "spirit added to the receiver when it hits (mostly less than 0)" },
    { "stunBits", 1, 0, 3, false, "can stun (daze)" },
    { "koBits", 1, 3, 3, false, "can knock out" },
    { "attackPart", 1, 6, 3, false, "the doer's body part that hits, 0 to 4" },
    { "targetPart", 1, 9, 3, false, "the receiver's body part hit, 0 to 4 (4: not a limb)" },
    { "activeJoint[0]", 2, 0, 5, false, "a joint that strikes or is steered" },
    { "activeJoint[1]", 2, 5, 5, false, "a joint that strikes or is steered" },
    { "activeJoint[2]", 2, 10, 5, false, "a joint that strikes or is steered" },
    { "targetJoint", 5, 0, 5, false, "the receiver's joint aimed at" },
    { "unk39B", 3, 22, 3, false, "" },
    { "partDamage[0]", 3, 28, 3, false, "damage to the receiver's body part 0" },
    { "partDamage[1]", 4, 0, 3, false, "damage to the receiver's body part 1" },
    { "partDamage[2]", 4, 3, 3, false, "damage to the receiver's body part 2" },
    { "partDamage[3]", 1, 28, 4, false, "damage to the receiver's body part 3" },
    { "partDamage[4]", 1, 12, 4, false, "damage to the receiver's body part 4" },
    { "unk3A1", 3, 25, 3, false, "" },
    { "spiritOnFinish", 3, 16, 6, true, "spirit added to the doer when some moves (poses) end" },
    { "moveCode", 3, 0, 8, false, "what follows when the move ends: an entry of the same table (func_800A83DC), 0 none" },
    { "unk3A4", 2, 20, 6, false, "given to the receiver as the last move taken's value" },
    { "unk3A5", 2, 15, 5, false, "" },
    { "range", 3, 8, 8, false, "dive or jump range" },
    { "unk3A7", 2, 26, 6, false, "the hold that follows (entry 0x0EF plus this) when flags has 0x1E00" },
    { "unk3A8[0]", 1, 16, 6, true, "" },
    { "unk3A8[1]", 1, 22, 6, true, "" },
    { "flags", 4, 6, 26, false,
      "0x1 can be reversed, 0x80 can pin, 0x200 a pin hold follows, 0x400 a hold follows, 0x800 or 0x1000 a carry "
      "follows; in a hold's own entry, 0x80 counts a pin and 0x4000 can win by submission" },
};
inline constexpr size_t kMoveFieldCount = sizeof kMoveFields / sizeof kMoveFields[0];
inline constexpr int kMoveIdField = 1; // nameId

inline int32_t MoveFieldValue(const MoveField& f, const uint32_t* words) {
    uint32_t v = (words[f.word] >> f.shift) & ((f.bits == 32 ? 0u : 1u << f.bits) - 1u);

    return f.sign && (v & 0x20) ? static_cast<int32_t>(v) - 0x40 : static_cast<int32_t>(v);
}

} // namespace td

#endif
