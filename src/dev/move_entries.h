// What each entry of a profile's move table is (docs/game-code/moves-and-characters.md, "Where the moves are"): its
// kind of move and what it is, from the game code that starts it. The Move Viewer lists the entries with it and the
// Profile Move Editor names them. C++ only.
#ifndef TD_MOVE_ENTRIES_H
#define TD_MOVE_ENTRIES_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace td {

// What kind of move an entry is. The first four are the ones the list shows without "All moves".
enum Kind : uint8_t {
    kGrapple,    // a move from a grapple: in front, behind, running, off the ropes, across them, on the ground
    kStrike,     // a punch, kick or other blow
    kTurnbuckle, // a move from the top turnbuckle or the corner, or onto an opponent standing there
    kDive,       // a dive or springboard over, off or through the ropes
    kCounter,    // a reversal or counter: the other side of a move, or the way out of one
    kTaunt,      // a taunt or pose
    kOther,      // anything else, an entry the game never starts, or one no wrestler fills
};

inline constexpr const char* kKindNames[] = { "Grapple", "Strike", "Turnbuckle", "Dive", "Counter", "Taunt", "Other" };

// Entries first to last are one kind of move, done by the wrestler whose table it is unless `what` says otherwise.
struct EntryKind {
    uint16_t first;
    uint16_t last;
    Kind kind;
    const char* what;
};

// Which entry is which, from the game code that starts each one (the decompilation's files in the comments). The
// directions are the pad's bits that the game adds to a move (0x800 up, 0x400 down, 0x200 left, 0x100 right). A
// label ending in "?" is the likely meaning, not yet followed step by step. "Never started" marks an entry some
// tables fill but no code of the game ever starts.
inline constexpr EntryKind kEntries[] = {
    // Front grapples: D_800E3C20 by strength, button and direction (func_800D00FC). After each grapple, the entries
    // the receiver reverses it with, from the grappler's table (func_800A8D14 from func_800D05E4).
    { 0x000, 0x000, kGrapple, "Front grapple, weak, A" },
    { 0x001, 0x001, kGrapple, "Front grapple, weak, A + 0x800 (up)" },
    { 0x002, 0x002, kGrapple, "Front grapple, weak, A + 0x400 (down)" },
    { 0x003, 0x003, kGrapple, "Front grapple, weak, B" },
    { 0x004, 0x007, kCounter, "Reversal of 0x003?" },
    { 0x008, 0x008, kGrapple, "Front grapple, weak, B + 0x800 (up)" },
    { 0x009, 0x00C, kCounter, "Reversal of 0x008?" },
    { 0x00D, 0x00D, kGrapple, "Front grapple, weak, B + 0x400 (down)" },
    { 0x00E, 0x011, kCounter, "Reversal of 0x00D?" },
    { 0x012, 0x012, kGrapple, "Front grapple, strong, A" },
    { 0x013, 0x016, kCounter, "Reversal of 0x012?" },
    { 0x017, 0x017, kGrapple, "Front grapple, strong, A + 0x800 (up)" },
    { 0x018, 0x01B, kCounter, "Reversal of 0x017?" },
    { 0x01C, 0x01C, kGrapple, "Front grapple, strong, A + 0x400 (down)" },
    { 0x01D, 0x020, kCounter, "Reversal of 0x01C?" },
    { 0x021, 0x021, kGrapple, "Front grapple, strong, B" },
    { 0x022, 0x025, kCounter, "Reversal of 0x021?" },
    { 0x026, 0x026, kGrapple, "Front grapple, strong, B + 0x800 (up)" },
    { 0x027, 0x02A, kCounter, "Reversal of 0x026?" },
    { 0x02B, 0x02B, kGrapple, "Front grapple, strong, B + 0x400 (down)" },
    { 0x02C, 0x02F, kCounter, "Reversal of 0x02B?" },
    // The combo of the wrestlers that have one (kComboProfiles, func_800AD2C4); empty in other tables.
    { 0x030, 0x030, kGrapple, "Combo hit, B + 0x200 (left)" },
    { 0x031, 0x031, kCounter, "Reversal of a combo hit?" },
    { 0x032, 0x032, kGrapple, "Combo last hit, B + 0x200 (left)" },
    { 0x033, 0x034, kCounter, "Reversal of a combo hit?" },
    { 0x035, 0x035, kGrapple, "Combo hit, B + 0x100 (right)" },
    { 0x036, 0x036, kCounter, "Reversal of a combo hit?" },
    { 0x037, 0x037, kGrapple, "Combo last hit, B + 0x100 (right)" },
    { 0x038, 0x038, kCounter, "Reversal of a combo hit?" },
    // Specials and grapples from behind (func_800D00FC).
    { 0x03A, 0x03A, kGrapple, "Special, in front" },
    { 0x03B, 0x03B, kOther, "Never started (after the special in front)" },
    { 0x03C, 0x03C, kOther, "Its special in front, done to it by an opponent who steals it" },
    { 0x03D, 0x03D, kGrapple, "Behind grapple, weak, A" },
    { 0x03E, 0x03E, kGrapple, "Behind grapple, weak, B" },
    { 0x03F, 0x03F, kGrapple, "Behind grapple, strong, A" },
    { 0x040, 0x040, kGrapple, "Behind grapple, strong, B" },
    { 0x041, 0x041, kGrapple, "Special, from behind" },
    { 0x042, 0x042, kOther, "Never started (after the special from behind)" },
    { 0x043, 0x043, kOther, "Its special from behind, done to it by an opponent who steals it" },
    { 0x044, 0x044, kCounter, "Reverses a weak grapple from behind" },
    { 0x045, 0x045, kCounter, "Reverses a strong grapple from behind" },
    // Catching a running opponent: a reach, then the catch in the next entry (func_800A3818).
    { 0x046, 0x046, kOther, "Reach for a running opponent, weak" },
    { 0x047, 0x047, kGrapple, "Catch a running opponent, weak" },
    { 0x048, 0x049, kOther, "Never started (after a catch)" },
    { 0x04A, 0x04A, kOther, "Reach for a running opponent, strong" },
    { 0x04B, 0x04B, kGrapple, "Catch a running opponent, strong" },
    { 0x04C, 0x04D, kOther, "Never started (after a catch)" },
    { 0x04E, 0x04E, kOther, "Reach for an opponent whipped hard, weak" },
    { 0x04F, 0x04F, kGrapple, "Catch an opponent whipped hard, weak" },
    { 0x050, 0x051, kOther, "Never started (after a catch)" },
    { 0x052, 0x052, kOther, "Reach for an opponent whipped hard, strong" },
    { 0x053, 0x053, kGrapple, "Catch an opponent whipped hard, strong" },
    { 0x054, 0x055, kOther, "Never started (after a catch)" },
    { 0x056, 0x056, kOther, "Reach for a running opponent, special" },
    { 0x057, 0x057, kGrapple, "Catch a running opponent, special" },
    { 0x058, 0x058, kGrapple, "Running special grapple, in front?" },
    { 0x059, 0x059, kGrapple, "Running special grapple, from behind?" },
    // Grapples of an opponent coming off the ropes, each with its reversals.
    { 0x05A, 0x05A, kGrapple, "Off the ropes, weak, A" },
    { 0x05B, 0x05E, kCounter, "Reversal of 0x05A?" },
    { 0x05F, 0x05F, kGrapple, "Off the ropes, weak, B" },
    { 0x060, 0x063, kCounter, "Reversal of 0x05F?" },
    { 0x064, 0x064, kGrapple, "Off the ropes, strong, A" },
    { 0x065, 0x068, kCounter, "Reversal of 0x064?" },
    { 0x069, 0x069, kGrapple, "Off the ropes, strong, B" },
    { 0x06A, 0x06D, kCounter, "Reversal of 0x069?" },
    { 0x06E, 0x06E, kGrapple, "Off the ropes, special" },
    { 0x06F, 0x077, kOther, "Never started" },
    // An opponent standing on the turnbuckle (func_800A5BA4).
    { 0x078, 0x078, kTurnbuckle, "Grapple an opponent on the turnbuckle, in front" },
    { 0x079, 0x079, kTurnbuckle, "Grapple an opponent on the turnbuckle, from behind" },
    { 0x07A, 0x07B, kOther, "Never started" },
    // Across the ropes, between the ring and the apron.
    { 0x07C, 0x07C, kGrapple, "Across the ropes, weak, opponent on the apron" },
    { 0x07D, 0x07D, kGrapple, "Across the ropes, strong, opponent on the apron" },
    { 0x07F, 0x07F, kCounter, "On the apron, reverses a grapple across the ropes" },
    { 0x080, 0x080, kGrapple, "Across the ropes, weak, from the apron" },
    { 0x081, 0x081, kGrapple, "Across the ropes, strong, from the apron" },
    { 0x083, 0x083, kCounter, "In the ring, reverses a grapple from the apron" },
    { 0x084, 0x084, kGrapple, "Lock-up won (updateEntityApproachState)" },
    { 0x085, 0x085, kGrapple, "Pull an opponent off the apron?" },
    { 0x086, 0x089, kOther, "Never started" },
    { 0x08A, 0x08C, kGrapple, "Double team" },
    { 0x08D, 0x08E, kOther, "Never started" },
    { 0x08F, 0x08F, kCounter, "Escape when held from behind for a partner" },
    { 0x090, 0x092, kOther, "Never started" },
    // Strikes: close or far (over 95 units), with a direction or not (func_800C5440), strong ones held 8 ticks
    // (func_800C5A28), and the counters an opponent does from this table.
    { 0x093, 0x093, kStrike, "Strike, close" },
    { 0x094, 0x094, kStrike, "Strike, close, with a direction" },
    { 0x095, 0x095, kStrike, "Strike, far" },
    { 0x096, 0x096, kStrike, "Strike, far, with a direction" },
    { 0x097, 0x097, kStrike, "Strike at an opponent off the ropes" },
    { 0x098, 0x098, kStrike, "Strike at an opponent off the ropes, with a direction" },
    { 0x099, 0x099, kCounter, "Counters a strike" },
    { 0x09A, 0x09A, kCounter, "Gets free when its kick is caught?" },
    { 0x09B, 0x09B, kCounter, "Catches a kick and follows up, A?" },
    { 0x09C, 0x09C, kCounter, "Catches a kick and follows up, B?" },
    { 0x09D, 0x09D, kStrike, "Strong strike" },
    { 0x09E, 0x09E, kCounter, "Counter to 0x09D, done to it" },
    { 0x09F, 0x09F, kStrike, "Strong strike, with a direction" },
    { 0x0A0, 0x0A0, kCounter, "Counter to 0x09F, done to it" },
    { 0x0A1, 0x0A1, kStrike, "Running strike (move mode bit 4)" },
    { 0x0A2, 0x0A2, kCounter, "Counter to 0x0A1, done to it" },
    { 0x0A3, 0x0A3, kStrike, "Running strike (no move mode bit 4)" },
    { 0x0A4, 0x0A4, kCounter, "Counter to 0x0A3, done to it" },
    { 0x0A5, 0x0A5, kStrike, "Running strike at a running opponent" },
    { 0x0A6, 0x0A6, kCounter, "Counter to 0x0A5, done to it" },
    { 0x0AC, 0x0AC, kStrike, "Strike at an opponent's back" },
    { 0x0AD, 0x0AD, kStrike, "Strike out of the corner after a whip?" },
    { 0x0AE, 0x0AE, kOther, "Running action that hits nothing?" },
    { 0x0AF, 0x0AF, kStrike, "Strike on a downed opponent" },
    { 0x0B0, 0x0B0, kStrike, "Strike on a downed opponent, lying the other way" },
    { 0x0B1, 0x0B1, kStrike, "Running strike on a downed opponent" },
    { 0x0B2, 0x0B3, kOther, "Never started" },
    { 0x0B4, 0x0B4, kStrike, "Getting up, strike" },
    { 0x0B5, 0x0B5, kStrike, "From the apron into the ring?" },
    { 0x0B6, 0x0B6, kStrike, "From the apron down to the floor?" },
    { 0x0B7, 0x0B7, kStrike, "Along the apron, one way?" },
    { 0x0B8, 0x0B8, kStrike, "Along the apron, the other way?" },
    { 0x0B9, 0x0B9, kStrike, "Break up a hold or pin" },
    { 0x0BA, 0x0BA, kStrike, "Running, break up a hold or pin" },
    // Taunts and poses (0xBB, 0xBD and 0xBE also on the character select, func_800C4140).
    { 0x0BB, 0x0BC, kTaunt, "Pose of the menus" },
    { 0x0BD, 0x0BD, kTaunt, "Taunt" },
    { 0x0BE, 0x0BE, kTaunt, "Taunt that turns full spirit into a special" },
    { 0x0BF, 0x0BF, kTaunt, "Taunt, another?" },
    { 0x0C0, 0x0C0, kTaunt, "Taunt in the corner?" },
    { 0x0C1, 0x0C1, kTaunt, "Taunt on the top turnbuckle" },
    { 0x0C2, 0x0C2, kTaunt, "Taunt on the apron" },
    { 0x0C3, 0x0C3, kTaunt, "Victory" },
    // Grapples of a downed opponent, by side and by which way it lies, each with its reversal (func_800CBC4C).
    { 0x0C4, 0x0C4, kGrapple, "Ground grapple, side A, lying one way" },
    { 0x0C5, 0x0C5, kCounter, "Reversal of 0x0C4" },
    { 0x0C6, 0x0C6, kGrapple, "Ground grapple, side A, lying the other way" },
    { 0x0C7, 0x0C7, kCounter, "Reversal of 0x0C6" },
    { 0x0C8, 0x0C8, kGrapple, "Ground grapple, side B, lying one way" },
    { 0x0C9, 0x0C9, kCounter, "Reversal of 0x0C8" },
    { 0x0CA, 0x0CA, kGrapple, "Ground grapple, side B, lying the other way" },
    { 0x0CB, 0x0CB, kCounter, "Reversal of 0x0CA" },
    // From the top turnbuckle (func_800DBB80, which picks one with func_800DA9C0), and dives off and over the ropes.
    { 0x0D1, 0x0D1, kTurnbuckle, "Top rope, onto a standing opponent" },
    { 0x0D2, 0x0D2, kTurnbuckle, "Top rope special, onto a standing opponent" },
    { 0x0D5, 0x0D5, kTurnbuckle, "Top rope, onto a downed opponent" },
    { 0x0D6, 0x0D6, kTurnbuckle, "Top rope, onto a downed opponent, another" },
    { 0x0D7, 0x0D7, kTurnbuckle, "Top rope, onto a downed opponent, with a special" },
    { 0x0D8, 0x0D8, kTurnbuckle, "Top rope, to the floor, onto a standing opponent" },
    { 0x0D9, 0x0D9, kTurnbuckle, "Top rope, to the floor, onto a downed opponent" },
    { 0x0DA, 0x0DA, kDive, "Running dive to the floor" },
    { 0x0DB, 0x0DB, kDive, "Running dive to the floor, another" },
    { 0x0DC, 0x0DC, kTaunt, "Showing off at the ropes instead of diving" },
    { 0x0DD, 0x0DD, kDive, "From the ring to an opponent on the floor" },
    { 0x0DE, 0x0DE, kDive, "Springboard onto a downed opponent" },
    { 0x0DF, 0x0DF, kTurnbuckle, "From the corner onto a downed opponent" },
    { 0x0E0, 0x0E0, kDive, "From the apron to an opponent on the floor" },
    { 0x0E1, 0x0E1, kDive, "Running along the apron to an opponent on the floor" },
    { 0x0E2, 0x0E2, kDive, "Springboard from the apron, standing opponent" },
    { 0x0E3, 0x0E3, kDive, "Springboard from the apron, downed opponent" },
    { 0x0E4, 0x0E4, kDive, "Springboard special from the apron" },
    { 0x0E7, 0x0E7, kDive, "Running springboard in the ring" },
    { 0x0E8, 0x0E8, kTurnbuckle, "Top rope, onto an opponent a partner holds" },
    { 0x0E9, 0x0E9, kTurnbuckle, "Top rope, to the floor, onto an opponent a partner holds" },
    { 0x0EA, 0x0EA, kDive, "Springboard from the apron, onto an opponent a partner holds" },
    { 0x0EB, 0x0EB, kOther, "Never started" },
    { 0x0EC, 0x0EC, kOther, "Combo stance, start" },
    { 0x0ED, 0x0ED, kOther, "Combo stance, between hits" },
    { 0x0EE, 0x0EE, kOther, "Combo stance, end" },
    // Holds: each move of a table that holds names one of these (0xEF + its own number), whose meaning is the
    // wrestler's own.
    { 0x0EF, 0x10F, kOther, "Hold of one of its moves" },
};

// The wrestlers whose B grapples make a combo (profile + 0x38 bit 0), by profile: in their tables 0x021, 0x026 and
// 0x02B are combo hits and two entries after each the last hit (func_800AD2C4, func_800A7F6C).
inline constexpr uint16_t kComboProfiles[] = { 0x158, 0x16A, 0x16D, 0x179, 0x191, 0x19A, 0x1B2, 0x1B5, 0x1BB };
inline constexpr EntryKind kComboEntries[] = {
    { 0x021, 0x021, kGrapple, "Combo hit, B" },
    { 0x023, 0x023, kGrapple, "Combo last hit, B" },
    { 0x026, 0x026, kGrapple, "Combo hit, B + 0x800 (up)" },
    { 0x028, 0x028, kGrapple, "Combo last hit, B + 0x800 (up)" },
    { 0x02B, 0x02B, kGrapple, "Combo hit, B + 0x400 (down)" },
    { 0x02D, 0x02D, kGrapple, "Combo last hit, B + 0x400 (down)" },
};

// The tables without grapples (profile + 0x38 bit 1 or 41: managers, valets and the like; on the character select
// only character 0x20D has one): A strikes from entries 0 to 6, and 7 and 8 are the counters to 5 and 6
// (func_800C5440, updateActionStateC5D48, func_800C5A28, updatePairedEntityStateA4028).
inline constexpr uint16_t kNoGrappleProfiles[] = { 0x131, 0x13A, 0x13D, 0x152, 0x15E, 0x182, 0x188,
                                            0x197, 0x1CD, 0x1E2, 0x1E5, 0x200, 0x206 };
inline constexpr EntryKind kNoGrappleEntries[] = {
    { 0x000, 0x000, kStrike, "Strike, close" },
    { 0x001, 0x001, kStrike, "Strike, close, with a direction" },
    { 0x002, 0x002, kStrike, "Strike, far" },
    { 0x003, 0x003, kStrike, "Strike, far, with a direction" },
    { 0x004, 0x004, kStrike, "Strike at an opponent's back" },
    { 0x005, 0x005, kStrike, "Strong strike" },
    { 0x006, 0x006, kStrike, "Strong strike, with a direction" },
    { 0x007, 0x007, kCounter, "Counter to 0x005, done to it" },
    { 0x008, 0x008, kCounter, "Counter to 0x006, done to it" },
};

template <size_t N>
const EntryKind* FindKind(const EntryKind (&table)[N], int entry) {
    for (const EntryKind& k : table) {
        if (entry >= k.first && entry <= k.last) {
            return &k;
        }
    }
    return nullptr;
}

template <size_t N>
bool HasProfile(const uint16_t (&profiles)[N], uint16_t profile) {
    return std::find(std::begin(profiles), std::end(profiles), profile) != std::end(profiles);
}

// What entry `entry` is in the table of profile `profile`.
inline EntryKind KindOf(int entry, uint16_t profile) {
    const EntryKind* k = nullptr;

    if (HasProfile(kNoGrappleProfiles, profile)) {
        k = FindKind(kNoGrappleEntries, entry);
    } else if (HasProfile(kComboProfiles, profile)) {
        k = FindKind(kComboEntries, entry);
    }
    if (k == nullptr) {
        k = FindKind(kEntries, entry);
    }
    return k != nullptr ? *k : EntryKind{ static_cast<uint16_t>(entry), static_cast<uint16_t>(entry), kOther, "" };
}

// The kinds the Move Viewer's list shows without "All moves".
inline bool Listed(Kind kind) {
    return kind == kGrapple || kind == kStrike || kind == kTurnbuckle || kind == kDive;
}

} // namespace td

#endif
