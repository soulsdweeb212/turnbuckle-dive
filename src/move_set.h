/* The edited move profiles: five profiles of the game that the Profile Move Editor (F1, Enhancements, Profile Move
 * Editor, src/dev/profile_move_editor.h) gives moves of other profiles. Each is played only by a character the
 * original game never puts in a match, one with no name or the name of someone it does not show, so no wrestler of the
 * game changes (the user, 2026-12-06): slot 0, profile 0x1C7 (0x20A, Giant-Stinger); 1, 0x152 (0x806, "Ted Debisas");
 * 2, 0x131 (0x807, "James Bandenderg"); 3, 0x182 (0x903, "Jackreen"); 4, 0x206 (0x905, Trucker). The intro shows 0x903
 * and 0x905 and loads their profiles and animation lists, but does not take their animations from them: it looks the
 * same with both replaced (checked 2026-12-06, docs/game-code/moves-and-characters.md).
 *
 * Each edited profile starts from a wrestler's profile, its base: that profile's values (speed, class, abilities,
 * run-ins: docs/PROFILES.md), move table and animation list, which it then changes. All five start from 0x1C7, the
 * game's Giant-Stinger (MOVE_SET_DEFAULT_BASE), until the player chooses another. The four others are managers' and
 * valets' profiles, whose values keep a character outside the ring with no grapples; with a wrestler's values in their
 * place, a character that plays one wrestles in the ring as any wrestler (the user, 2026-12-06). Each has a name the
 * player gives it, which Extra Characters shows.
 *
 * A move is an entry of a profile's move table and the entries that belong to it: after a front grapple, the four the
 * receiver reverses it with; before a catch, the reach; after a strong strike, the counter done to it; and so on
 * (move_set_move). Entry E can be given the move of entry S of profile P: S is E itself, or an entry of E's group, the
 * entries started in the same place and way and told apart only by strength, button or direction (a front grapple
 * takes the move of any front grapple with reversals; move_set_group). A weak A front grapple, which has no reversals,
 * takes only a weak A front grapple's move, and a special only the same special's. P's entries of that move are copied,
 * with their animations, into the entries of E's move, in the same order. A move that leads into a hold brings P's
 * hold: it goes into a hold entry the profile does not use, and the move's link to its hold (unk3A7) names that entry.
 * Nothing else of the move changes: its power, damage and the rest are P's. A move that goes on into another move when
 * it ends (moveCode) goes on into the profile's own move in the entry the game names, as it names an entry, not a move.
 *
 * The game gets an edited profile only while the player has switched them on (move_set_enable; off by default) and the
 * profile is set up: port_res_loaded (src/port.c) calls move_set_loaded with each resource the game loads, which puts
 * the base's values over the profile's (resource P), and the changed table (P + 1) and list (P + 2) over what was
 * loaded. A character then plays it where it plays that profile: its owner, and any extra character whose Move Profile
 * names the owner, while the profile is offered (move_set_offered; src/extra_characters.h). The Move Viewer's own loads get the edited profiles even while they are
 * off, so it can show them. The profiles are built from the tables in the game's archive, so they work when the game
 * runs from its archive, as in the player's launch; the developer modes and the tests read the ROM, and get the game's
 * own profiles. The game loads a wrestler's tables when a match starts (loadPlayerResourceSet), so a change made
 * during a match shows from the next one. C and C++. */
#ifndef TD_MOVE_SET_H
#define TD_MOVE_SET_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOVE_SET_SLOTS 5     /* the edited move profiles */
#define MOVE_SET_ENTRIES 279 /* the entries of a move table */
#define MOVE_SET_NAME 25     /* room for a name: 24 characters and its end */
#define MOVE_SET_DEFAULT_BASE 0x1C7 /* the profile every edited profile starts from: the game's Giant-Stinger */

/* Where an entry of an edited profile's table comes from. */
typedef struct {
    uint16_t from;  /* the profile it is a copy from, 0 when it is the base's own */
    uint16_t entry; /* that profile's entry */
    uint16_t lead;  /* the entry whose move brought it: itself, or the move a reversal or a hold belongs to */
} MoveSetOrigin;

/* The slots: slot `slot`'s profile (0x1C7, 0x152, 0x131, 0x182, 0x206) and the character who plays it (0x20A, 0x806,
 * 0x807, 0x903, 0x905); 0 for a number that is no slot. And back: the slot of a profile or of a character, or -1. */
uint16_t move_set_profile(int slot);
uint16_t move_set_owner(int slot);
int move_set_slot_of_profile(uint16_t profile);
int move_set_slot_of_owner(uint16_t id);

/* Whether the game gets the edited profiles (the window's on/off; off at first). */
void move_set_enable(int on);
int move_set_enabled(void);

/* The profile slot `slot` starts from: a wrestler's profile, MOVE_SET_DEFAULT_BASE until another is chosen; 0 sets
 * none (the slot is then not set up, and the game gets its own profile). move_set_set_base does not check (a file can
 * give any number):
 * move_set_base_check says whether a profile can be one, and building the profile says why one cannot
 * (move_set_base_problem). Setting the base keeps the changes. */
void move_set_set_base(int slot, uint16_t base);
uint16_t move_set_base(int slot);
const char *move_set_base_check(uint16_t base);
/* The name the player gives it, up to 24 characters ("" for none). */
void move_set_set_name(int slot, const char *name);
const char *move_set_name(int slot);
/* Set up: it has a base. In use: set up, and the edited profiles are on, so the game gets it. */
int move_set_ready(int slot);
int move_set_in_use(int slot);
/* Whether the player has changed slot `slot`: a move given, a name, or another profile to start from. Offered: in use
 * and changed, as Extra Characters lists it in Move Profile, and gives it to a character that names its owner (an
 * edited profile left as Giant-Stinger's is not worth a choice). */
int move_set_edited(int slot);
int move_set_offered(int slot);
/* Why slot `slot` keeps the game's profile though it is set up (its base cannot be read, or is no wrestler's), or
 * NULL. Builds it first when it has changed. */
const char *move_set_base_problem(int slot);

/* The entry of the move that entry `entry` belongs to (itself for a move's own entry), or -1 when no move of another
 * profile can be given there (a hold, a combo's entry, an entry the game never starts). */
int move_set_lead(int entry);
/* For a move's own entry: 1, with the first and last entry of the move. 0 for any other entry. */
int move_set_move(int entry, int *first, int *last);
/* The entries whose move entry `lead` can take, `lead` first and then the others of its group in order, at most `max`
 * of them into `out`; returns how many there are (0 when `lead` is not a move's own entry). */
int move_set_group(int lead, uint16_t *out, int max);
/* Whether entry `lead` can take the move of entry `entry` (of any profile): the same entry, or one of its group of the
 * same shape, as many entries each with as many animations. The shape is known once move_set_start is given the game's
 * table; until then only the same entry fits. */
int move_set_fits(int lead, int entry);

/* Where the entries' animations start in an animation list: the game's D_80030570. Until it is given, no profile can
 * be built. */
void move_set_start(const int16_t *first);

/* Gives entry `lead` of slot `slot`'s profile the move in entry `entry` of profile `from`, or the base's own move back
 * when `from` is 0 (`entry` is then not used). Returns NULL when it is done, else a sentence that says why it is not
 * (the profile is then as before). */
const char *move_set_put(int slot, int lead, uint16_t from, int entry);
/* As move_set_put, without checking: for a profile read from a file. A change that cannot be made is left out when the
 * profile is built (move_set_problem says why). */
void move_set_add(int slot, int lead, uint16_t from, int entry);
/* Every move of slot `slot` back to its base's (its base and name stay). */
void move_set_clear(int slot);

int move_set_count(int slot);
/* The i-th change, in the order of the entries: the entry, and the profile and entry its move comes from. */
void move_set_get(int slot, int i, int *lead, uint16_t *from, int *entry);
/* The profile whose move entry `lead` is given, 0 for the base's own; with `entry` not NULL, the entry of that profile
 * it is (`lead` for the base's own). */
uint16_t move_set_from(int slot, int lead, int *entry);
/* Why the change of entry `lead` is left out of the profile (built first when it has changed), or NULL. */
const char *move_set_problem(int slot, int lead);
/* Where entry `entry` of the edited table comes from: 1 when it is a copy from another profile, 0 when it is the
 * base's own. */
int move_set_origin(int slot, int entry, MoveSetOrigin *out);
/* A number that changes whenever an edited profile, or the on/off, does, so that a copy of their tables knows to load
 * them again. */
uint32_t move_set_changes(void);

/* For the editor, from the tables in the game's archive, each profile read the first time it is asked for and then
 * kept (its ability bits and 279 move ids):
 * - whether they can be read at all (the game runs from its archive), as moves can be given only then;
 * - the move in entry `entry` of profile `profile`'s own table, as the game has it: 1 with *move, its move id (the
 *   entry's nameId, the game's own number for the move, the same in every profile), 0 when the entry holds none or
 *   cannot be read;
 * - why entry `lead` of slot `slot`'s profile cannot be given the move in entry `entry` of profile `from`, as far as
 *   the two tables tell, or NULL. Only building the profile tells whether its hold finds a free hold entry:
 *   move_set_put says so. */
int move_set_readable(void);
int move_set_move_id(uint16_t profile, int entry, uint16_t *move);
const char *move_set_check(int slot, int lead, uint16_t from, int entry);

/* port_res_loaded calls this with every resource the game loads, after res_convert; `preview`: the Move Viewer's own
 * load, which gets the edited profiles even while they are off. */
void move_set_loaded(uint32_t id, void *buf, int32_t size, int preview);

/* For the tests: where the profiles read a resource, in the N64's byte order, as port_res_read does. NULL gives back
 * port_res_read. */
void move_set_reader(int32_t (*read)(uint32_t id, void *buf, int32_t size));

#ifdef __cplusplus
}
#endif

#endif
