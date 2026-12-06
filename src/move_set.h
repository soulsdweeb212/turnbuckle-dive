/* The move set: moves of other profiles given to profile 0x1C7 in the Profile Move Editor (F1, Enhancements, Profile
 * Move Editor, src/dev/profile_move_editor.h). Only character 0x20A (Giant-Stinger) plays that profile, so no other
 * wrestler changes; Extra Characters puts him on a select page, and any extra character that borrows his moves gets
 * the set too.
 *
 * A move is an entry of a profile's move table and the entries that belong to it: after a front grapple, the four the
 * receiver reverses it with; before a catch, the reach; after a strong strike, the counter done to it; and so on
 * (move_set_move). Entry E of 0x1C7 can be given the move of entry S of profile P: S is E itself, or an entry of E's
 * group, the entries started in the same place and way and told apart only by strength, button or direction (a front
 * grapple takes the move of any front grapple with reversals; move_set_group). A weak A front grapple, which has no
 * reversals, takes only a weak A front grapple's move, and a special only the same special's. P's entries of that move
 * are copied, with their animations, into the entries of E's move, in the same order. A move that leads into a hold
 * brings P's hold: it goes into a hold entry 0x1C7 does not use, and the move's link to its hold (unk3A7) names that
 * entry. Nothing else of the move changes: its power, damage and the rest are P's. A move that goes on into another
 * move when it ends (moveCode) goes on into 0x1C7's own move in the entry the game names, as it names an entry, not a
 * move.
 *
 * The set is made in 0x1C7's move table (resource 0x1C8) and animation list (0x1C9) as the game loads them:
 * port_res_loaded (src/port.c) calls move_set_loaded, which copies the changed table and list over what was loaded.
 * They are built from the tables in the game's archive, so the set works when the game runs from its archive, as in
 * the player's launch; the developer modes and the tests read the ROM, and get 0x1C7's own moves. With no change,
 * move_set_loaded does nothing. The game loads a wrestler's tables when a match starts (loadPlayerResourceSet), so a
 * change made during a match shows from the next one. C and C++. */
#ifndef TD_MOVE_SET_H
#define TD_MOVE_SET_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOVE_SET_PROFILE 0x1C7u /* the profile whose moves change */
#define MOVE_SET_ENTRIES 279    /* the entries of a move table */

/* Where an entry of 0x1C7's table comes from. */
typedef struct {
    uint16_t from;  /* the profile it is a copy from, 0 when it is 0x1C7's own */
    uint16_t entry; /* that profile's entry */
    uint16_t lead;  /* the entry of 0x1C7 whose move brought it: itself, or the move a reversal or a hold belongs to */
} MoveSetOrigin;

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

/* Where the entries' animations start in an animation list: the game's D_80030570. Until it is given, the set cannot
 * be built. */
void move_set_start(const int16_t *first);

/* Gives entry `lead` of 0x1C7 the move in entry `entry` of profile `from`, or 0x1C7's own move back when `from` is 0
 * (`entry` is then not used). Returns NULL when it is done, else a sentence that says why it is not (the set is then as
 * before). */
const char *move_set_put(int lead, uint16_t from, int entry);
/* As move_set_put, without checking: for a set read from a file. A change that cannot be made is left out when the set
 * is built (move_set_problem says why). */
void move_set_add(int lead, uint16_t from, int entry);
void move_set_clear(void);

int move_set_count(void);
/* The i-th change, in the order of the entries: the entry, and the profile and entry its move comes from. */
void move_set_get(int i, int *lead, uint16_t *from, int *entry);
/* The profile whose move entry `lead` is given, 0 for 0x1C7's own; with `entry` not NULL, the entry of that profile it
 * is (`lead` for 0x1C7's own). */
uint16_t move_set_from(int lead, int *entry);
/* Why the change of entry `lead` is left out of the set (built first when it has changed), or NULL. */
const char *move_set_problem(int lead);
/* Where entry `entry` of 0x1C7's table comes from: 1 when it is a copy from another profile, 0 when it is its own. */
int move_set_origin(int entry, MoveSetOrigin *out);
/* A number that changes whenever the set does, so that a copy of 0x1C7's tables knows to load them again. */
uint32_t move_set_changes(void);

/* For the editor, from the tables in the game's archive, each profile read the first time it is asked for and then
 * kept (its ability bits and 279 move ids):
 * - whether they can be read at all (the game runs from its archive), as moves can be given only then;
 * - the move in entry `entry` of profile `profile`'s own table: 1 with *move, its move id (the entry's nameId, the
 *   game's own number for the move, the same in every profile), 0 when the entry holds none or cannot be read;
 * - why entry `lead` cannot be given the move in entry `entry` of profile `from`, as far as that profile's table tells,
 *   or NULL. Only building the set tells whether its hold finds a free hold entry: move_set_put says so. */
int move_set_readable(void);
int move_set_move_id(uint16_t profile, int entry, uint16_t *move);
const char *move_set_check(int lead, uint16_t from, int entry);

/* port_res_loaded calls this with every resource the game loads, after res_convert. */
void move_set_loaded(uint32_t id, void *buf, int32_t size);

/* For the tests: where the set reads a resource, in the N64's byte order, as port_res_read does. NULL gives back
 * port_res_read. */
void move_set_reader(int32_t (*read)(uint32_t id, void *buf, int32_t size));

#ifdef __cplusplus
}
#endif

#endif
