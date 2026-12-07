/* The edited move profiles (src/move_set.h): moves of other profiles given to five profiles of the game.
 *
 * How an edited profile is built (build), each time it changes and when the game first loads it after that:
 * 1. The tables of its base (the wrestler's profile it starts from), and those of each profile a move comes from, are
 *    read from the game's archive and put in the PC's byte order (res_convert), as the game's loader does.
 * 2. Each change is checked: the source entry must be one the entry can take (move_set_fits: itself, or one of its
 *    group of the same shape); the source must be a wrestler's profile (not a manager's or valet's, whose entries are
 *    other moves), with a move in that entry; a strong B grapple cannot come from a profile whose B grapples make a
 *    combo, nor go to one that starts from such a profile, as the game plays those B grapples as a combo.
 * 3. The holds. A hold the base keeps is one that one of its own moves still leads into, or one that no move names.
 *    Each hold a given move leads into goes into the same hold entry when the base does not keep that one, else into
 *    the first it does not keep. When none is left, that change is left out and the holds are given out again.
 * 4. The copies: each given move's entries and their animations (the source move's first entry into the given entry's
 *    move's first, and so on), then each hold, then each move's link to its hold.
 * The result is kept (the slot's head, table and list) and copied over the profile's own each time the game loads it
 * (move_set_loaded). */
#include "move_set.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

#define WORDS (MOVE_SET_ENTRIES * 6)     /* six 32-bit words an entry */
#define VALUES 763                       /* the 16-bit values of an animation list, the same in every profile */
#define TABLE_BYTES (WORDS * 4)
#define LIST_BYTES (VALUES * 2)
#define PROFILE_BYTES 0x40
#define HOLD 0x0EF /* the first hold entry */
#define HOLDS 33   /* the hold entries, 0x0EF to 0x10F */
#define FIRST_PROFILE 0x12Bu
#define LAST_PROFILE 0x20Cu
#define MAX_CHANGES 128 /* more than the entries a move can be given to (107) */
#define WHY 120         /* room for a sentence that says why */

/* A profile's ability bits (the profile's +0x38, docs/PROFILES.md): bit 0, its B grapples make a combo; bit 1 or 41,
 * it has no grapples (a manager, a valet). */
#define COMBO_BIT 0x1ull
#define NO_GRAPPLES_BITS (0x2ull | 0x20000000000ull)
/* In an entry's words (src/dev/move_fields.h): flags 0x200, 0x400, 0x800 or 0x1000 (word 4 from bit 6), a hold or a
 * carry follows; unk3A7 (word 2 from bit 26), which hold: entry 0x0EF plus it. */
#define HOLD_FOLLOWS (0x1E00u << 6)
#define HOLD_SHIFT 26
#define HOLD_MASK (0x3Fu << HOLD_SHIFT)
/* nameId (word 5 from bit 5, 12 bits): the move's id, the game's own number for it, the same in every profile. */
#define NAME_SHIFT 5
#define NAME_MASK 0xFFFu
#define PROFILES ((LAST_PROFILE - FIRST_PROFILE) / 3 + 1) /* 76 */
#define NO_MOVE 0xFFFFu                                    /* an empty entry's move id in Offer */

/* Moves of more than one entry: the move's own entry, then its first and last entry. */
static const struct {
    uint16_t lead, first, last;
} kMoves[] = {
    /* Front grapples, each with the four entries after it: the receiver reverses it with one of those, which the
     * receiver's profile picks (func_800A8D14). */
    { 0x003, 0x003, 0x007 },
    { 0x008, 0x008, 0x00C },
    { 0x00D, 0x00D, 0x011 },
    { 0x012, 0x012, 0x016 },
    { 0x017, 0x017, 0x01B },
    { 0x01C, 0x01C, 0x020 },
    { 0x021, 0x021, 0x025 },
    { 0x026, 0x026, 0x02A },
    { 0x02B, 0x02B, 0x02F },
    /* The specials, each with the two entries after it: its reversals, and the special as an opponent who steals it
     * does it to the wrestler. */
    { 0x03A, 0x03A, 0x03C },
    { 0x041, 0x041, 0x043 },
    /* Catches of a running opponent: the reach (func_800CF1B8 starts it), the catch after it (func_800A3818), and the
     * two entries after that. */
    { 0x047, 0x046, 0x049 },
    { 0x04B, 0x04A, 0x04D },
    { 0x04F, 0x04E, 0x051 },
    { 0x053, 0x052, 0x055 },
    { 0x057, 0x056, 0x059 },
    /* Grapples of an opponent off the ropes, with their reversals, as the front grapples. */
    { 0x05A, 0x05A, 0x05E },
    { 0x05F, 0x05F, 0x063 },
    { 0x064, 0x064, 0x068 },
    { 0x069, 0x069, 0x06D },
    { 0x06E, 0x06E, 0x072 },
    /* Strong and running strikes, each with the counter done to it. */
    { 0x09D, 0x09D, 0x09E },
    { 0x09F, 0x09F, 0x0A0 },
    { 0x0A1, 0x0A1, 0x0A2 },
    { 0x0A3, 0x0A3, 0x0A4 },
    { 0x0A5, 0x0A5, 0x0A6 },
    /* Grapples of a downed opponent, each with its reversal (func_800CBC4C). */
    { 0x0C4, 0x0C4, 0x0C5 },
    { 0x0C6, 0x0C6, 0x0C7 },
    { 0x0C8, 0x0C8, 0x0C9 },
    { 0x0CA, 0x0CA, 0x0CB },
};

/* Moves of one entry, first to last. The entries in neither list are holds (each comes with the move that leads
 * into it), a combo's, or entries the game never starts. */
static const struct {
    uint16_t first, last;
} kSingles[] = {
    { 0x000, 0x002 }, /* front grapples, weak, A */
    { 0x03D, 0x040 }, /* grapples from behind */
    { 0x044, 0x045 }, /* the reversals of grapples from behind, one for the weak ones and one for the strong ones */
    { 0x078, 0x079 }, /* grapples of an opponent on the turnbuckle */
    { 0x07C, 0x07D }, /* across the ropes */
    { 0x07F, 0x081 },
    { 0x083, 0x085 }, /* ... the lock-up won, pulling an opponent off the apron */
    { 0x08A, 0x08C }, /* double teams */
    { 0x08F, 0x08F }, /* the escape when held from behind for a partner */
    { 0x093, 0x09C }, /* strikes, and the counters to them */
    { 0x0AC, 0x0B1 },
    { 0x0B4, 0x0BA },
    { 0x0BB, 0x0C3 }, /* taunts and poses */
    { 0x0D1, 0x0D2 }, /* from the top turnbuckle, and dives */
    { 0x0D5, 0x0E4 },
    { 0x0E7, 0x0EA },
};

/* Entries whose moves can trade: started in the same place and the same way, and told apart only by strength, button
 * or direction. Each takes the move of any entry of its group, from any profile (move_set_fits checks that the two have
 * the same shape, as a move is copied entry for entry). In most groups the game's own profiles already have the same
 * moves in different entries (checked in the ROM, 2026-12-05), also where the description differs a little more: a
 * downed opponent lying one way or the other, the top rope into the ring or to the floor. The weak A front grapples
 * are a group of their own, as the only front grapples without reversals: they take only each other's moves, and give
 * the others none (the user, 2026-12-05; no move of the game is in both). An entry in no group takes only the move of
 * the same entry: a special takes only the same special (in front, from behind, catching a runner, off the ropes, off
 * the top rope, from the apron), as the user asked (2026-12-05) and as the game's profiles never have one special's
 * move in another; and so do the entries whose place or way no other shares: the grapples of a downed opponent (by side
 * and which way it lies: no move of the game is in two of them), a turnbuckle grapple in front or behind, most
 * counters, and so on. */
typedef struct {
    uint8_t count;
    uint16_t lead[9];
} Group;

static const Group kGroups[] = {
    { 3, { 0x000, 0x001, 0x002 } },                                     /* front grapples, weak, A */
    { 9, { 0x003, 0x008, 0x00D, 0x012, 0x017, 0x01C, 0x021, 0x026, 0x02B } }, /* the others, with four reversals */
    { 4, { 0x03D, 0x03E, 0x03F, 0x040 } },                              /* grapples from behind */
    { 2, { 0x044, 0x045 } },                                            /* reversals of grapples from behind */
    { 4, { 0x047, 0x04B, 0x04F, 0x053 } },                              /* catches of a running opponent */
    { 4, { 0x05A, 0x05F, 0x064, 0x069 } },                              /* grapples off the ropes */
    { 2, { 0x07C, 0x07D } },                                            /* across the ropes, opponent on the apron */
    { 2, { 0x080, 0x081 } },                                            /* across the ropes, from the apron */
    { 2, { 0x093, 0x094 } },                                            /* strikes, close */
    { 2, { 0x095, 0x096 } },                                            /* strikes, far */
    { 2, { 0x097, 0x098 } },                                            /* strikes at an opponent off the ropes */
    { 2, { 0x09B, 0x09C } },                                            /* catching a kick and following up */
    { 2, { 0x09D, 0x09F } },                                            /* strong strikes, with their counters */
    { 3, { 0x0A1, 0x0A3, 0x0A5 } },                                     /* running strikes, with their counters */
    { 2, { 0x0AF, 0x0B0 } },                                            /* strikes on a downed opponent */
    { 4, { 0x0BC, 0x0BD, 0x0BE, 0x0C3 } },                              /* taunts, poses and the victory */
    { 2, { 0x0D1, 0x0D8 } },                                            /* top rope, onto a standing opponent */
    { 2, { 0x0D5, 0x0D9 } },                                            /* top rope, onto a downed opponent */
    { 2, { 0x0DA, 0x0DB } },                                            /* running dives to the floor */
    { 2, { 0x0E8, 0x0E9 } },                                            /* top rope, onto an opponent held */
};

typedef struct {
    uint16_t lead;
    uint16_t from;
    uint16_t entry; /* the entry of `from` whose move it is */
} Change;

/* A profile's tables, in the PC's byte order. */
typedef struct {
    uint16_t profile;
    uint64_t bits;
    uint8_t head[PROFILE_BYTES];
    uint32_t words[WORDS];
    uint16_t list[VALUES];
} Tables;

/* What the Profile Move Editor is shown of a profile: its ability bits and the move id of each entry, read once
 * (offer). */
typedef struct {
    uint8_t read; /* 0 not yet, 1 read, 2 cannot be read */
    uint64_t bits;
    uint16_t move[MOVE_SET_ENTRIES];
} Offer;

/* A hold of a given move, and the hold entry of the edited profile it goes into. */
typedef struct {
    uint16_t from;
    uint16_t lead; /* the first given move that leads into it */
    int hold;      /* its number in the profile it comes from */
    int slot;      /* its number in the edited table */
} Placed;

/* An edited profile: what the player gave it, and what was last built from that. */
typedef struct {
    uint16_t base; /* the wrestler's profile it starts from, 0 for none */
    char name[MOVE_SET_NAME];
    Change changes[MAX_CHANGES];
    int count;
    int built;              /* 1 when what follows is built from the base and the changes as they are */
    char base_problem[WHY]; /* when built: why the profile keeps the game's, or "" */
    uint8_t head[PROFILE_BYTES];
    uint32_t table[WORDS];
    uint16_t list[VALUES];
    MoveSetOrigin origin[MOVE_SET_ENTRIES];
    char problem[MAX_CHANGES][WHY]; /* why each change is left out, by its place in `changes`, or "" */
} Slot;

/* The edited profiles and their owners (move_set.h says why these). */
static const struct {
    uint16_t profile, owner;
} kSlots[MOVE_SET_SLOTS] = {
    { 0x1C7, 0x20A }, { 0x152, 0x806 }, { 0x131, 0x807 }, { 0x182, 0x903 }, { 0x206, 0x905 },
};

/* Every slot starts from Giant-Stinger's profile, slot 0 its own. */
static Slot g_slots[MOVE_SET_SLOTS] = { { .base = MOVE_SET_DEFAULT_BASE }, { .base = MOVE_SET_DEFAULT_BASE },
                                        { .base = MOVE_SET_DEFAULT_BASE }, { .base = MOVE_SET_DEFAULT_BASE },
                                        { .base = MOVE_SET_DEFAULT_BASE } };
static int g_enabled;
static uint32_t g_serial = 1;
static const int16_t *g_first;
static int g_first_ok; /* first_ok found g_first filled */
static int32_t (*g_read)(uint32_t id, void *buf, int32_t size) = port_res_read;
static int g_warned;
static Offer g_offers[PROFILES];

static Slot *slot_at(int slot) {
    return slot >= 0 && slot < MOVE_SET_SLOTS ? &g_slots[slot] : NULL;
}

uint16_t move_set_profile(int slot) {
    return slot_at(slot) != NULL ? kSlots[slot].profile : 0;
}

uint16_t move_set_owner(int slot) {
    return slot_at(slot) != NULL ? kSlots[slot].owner : 0;
}

int move_set_slot_of_profile(uint16_t profile) {
    int k;

    for (k = 0; k < MOVE_SET_SLOTS; k++) {
        if (kSlots[k].profile == profile) {
            return k;
        }
    }
    return -1;
}

int move_set_slot_of_owner(uint16_t id) {
    int k;

    for (k = 0; k < MOVE_SET_SLOTS; k++) {
        if (kSlots[k].owner == id) {
            return k;
        }
    }
    return -1;
}

int move_set_lead(int entry) {
    size_t i;

    for (i = 0; i < sizeof kMoves / sizeof kMoves[0]; i++) {
        if (entry >= kMoves[i].first && entry <= kMoves[i].last) {
            return kMoves[i].lead;
        }
    }
    for (i = 0; i < sizeof kSingles / sizeof kSingles[0]; i++) {
        if (entry >= kSingles[i].first && entry <= kSingles[i].last) {
            return entry;
        }
    }
    return -1;
}

int move_set_move(int entry, int *first, int *last) {
    size_t i;

    if (move_set_lead(entry) != entry || entry < 0) {
        return 0;
    }
    *first = *last = entry;
    for (i = 0; i < sizeof kMoves / sizeof kMoves[0]; i++) {
        if (kMoves[i].lead == entry) {
            *first = kMoves[i].first;
            *last = kMoves[i].last;
        }
    }
    return 1;
}

static const Group *group_of(int lead) {
    size_t i;
    int k;

    for (i = 0; i < sizeof kGroups / sizeof kGroups[0]; i++) {
        for (k = 0; k < kGroups[i].count; k++) {
            if (kGroups[i].lead[k] == lead) {
                return &kGroups[i];
            }
        }
    }
    return NULL;
}

static int first_ok(void);
static int slice_length(int entry);

int move_set_fits(int lead, int entry) {
    const Group *g = group_of(lead);
    int a, b, sa, sb, k;

    if (!move_set_move(lead, &a, &b) || !move_set_move(entry, &sa, &sb)) {
        return 0;
    }
    if (entry == lead) {
        return 1;
    }
    if (g == NULL || g != group_of(entry) || b - a != sb - sa || lead - a != entry - sa || !first_ok()) {
        return 0;
    }
    for (k = 0; k <= b - a; k++) {
        if (slice_length(a + k) != slice_length(sa + k)) {
            return 0;
        }
    }
    return 1;
}

int move_set_group(int lead, uint16_t *out, int max) {
    const Group *g;
    int n = 0, k;

    if (lead < 0 || move_set_lead(lead) != lead) {
        return 0;
    }
    if (max > 0) {
        out[0] = (uint16_t)lead;
    }
    n = 1;
    g = group_of(lead);
    for (k = 0; g != NULL && k < g->count; k++) {
        if (g->lead[k] != lead && move_set_fits(lead, g->lead[k])) {
            if (n < max) {
                out[n] = g->lead[k];
            }
            n++;
        }
    }
    return n;
}

static int is_profile(unsigned p) {
    return p >= FIRST_PROFILE && p <= LAST_PROFILE && (p - FIRST_PROFILE) % 3 == 0;
}

static int filled(const uint32_t *words, int entry) {
    const uint32_t *w = words + entry * 6;

    return (w[0] | w[1] | w[2] | w[3] | w[4] | w[5]) != 0;
}

static int leads_to_hold(const uint32_t *words, int entry) {
    return (words[entry * 6 + 4] & HOLD_FOLLOWS) != 0;
}

static int hold_of(const uint32_t *words, int entry) {
    return (int)(words[entry * 6 + 2] >> HOLD_SHIFT);
}

/* Entry `entry`'s values in an animation list: from *start to just before *end. */
static void slice(int entry, int *start, int *end) {
    *start = g_first[entry];
    *end = entry + 1 < MOVE_SET_ENTRIES ? g_first[entry + 1] : VALUES;
}

static int slice_length(int entry) {
    int start, end;

    slice(entry, &start, &end);
    return end - start;
}

/* Whether the game's table of where entries start is one the profiles can use: filled (the game's variables are read
 * from the ROM as the game boots), rising, inside a list. */
static int first_ok(void) {
    int e;

    if (g_first_ok) {
        return 1;
    }
    if (g_first == NULL || g_first[MOVE_SET_ENTRIES - 1] <= 0) {
        return 0;
    }
    for (e = 0; e < MOVE_SET_ENTRIES; e++) {
        int start, end;

        slice(e, &start, &end);
        if (start < 0 || start > end || end > VALUES) {
            return 0;
        }
    }
    g_first_ok = 1; /* filled once as the game boots, and then the same */
    return 1;
}

/* Change c's entries: its move in the edited profile from *a to *b, and where the source's move starts, *sa. */
static int span(const Change *c, int *a, int *b, int *sa) {
    int sb;

    return move_set_move(c->lead, a, b) && move_set_move(c->entry, sa, &sb) && sb - *sa == *b - *a;
}

static int read_tables(uint16_t profile, Tables *t) {
    if (!g_read(profile, t->head, PROFILE_BYTES) || !g_read(profile + 1u, t->words, TABLE_BYTES) ||
        !g_read(profile + 2u, t->list, LIST_BYTES)) {
        return 0;
    }
    /* Into the PC's byte order, as the game's loader puts them (port_res_loaded). */
    res_convert(profile, t->head, PROFILE_BYTES);
    res_convert(profile + 1u, (uint8_t *)t->words, TABLE_BYTES);
    res_convert(profile + 2u, (uint8_t *)t->list, LIST_BYTES);
    memcpy(&t->bits, t->head + 0x38, sizeof t->bits);
    t->profile = profile;
    return 1;
}

static Tables *find(Tables *const *sources, int n, uint16_t profile) {
    int i;

    for (i = 0; i < n; i++) {
        if (sources[i]->profile == profile) {
            return sources[i];
        }
    }
    return NULL;
}

/* Why entry `lead` of edited profile `s` cannot be given the move of profile `from`'s entry `entry` (`from` 0: the
 * base's own move back), whatever the tables hold, or NULL. */
static const char *misfit(const Slot *s, int lead, uint16_t from, int entry) {
    static char why[160];

    if (lead < 0 || move_set_lead(lead) != lead) {
        snprintf(why, sizeof why, "entry 0x%03X is not a move's own entry", lead);
    } else if (from != 0 && !is_profile(from)) {
        snprintf(why, sizeof why, "0x%03X is not a profile", from);
    } else if (from != 0 && from == s->base && entry == lead) {
        snprintf(why, sizeof why, "that is its own move, from profile 0x%03X, the one it starts from", from);
    } else if (from != 0 && !move_set_fits(lead, entry)) {
        snprintf(why, sizeof why, "entry 0x%03X takes no move of entry 0x%03X, which is not of its kind and shape",
                 lead, entry);
    } else {
        return NULL;
    }
    return why;
}

static int strong_b(int entry) {
    return entry == 0x021 || entry == 0x026 || entry == 0x02B;
}

/* Why the move in entry `entry` of profile `profile` (ability bits `bits`, and whether the entry holds a move) cannot
 * be given to entry `lead` of a profile that starts from `base` (its bits `base_bits`), or NULL. */
static const char *refusal(uint16_t profile, uint64_t bits, int has_move, int entry, int lead, uint16_t base,
                           uint64_t base_bits) {
    static char why[WHY];

    if (bits & NO_GRAPPLES_BITS) {
        snprintf(why, sizeof why, "profile 0x%03X is a manager's or valet's, whose entries hold other moves", profile);
    } else if (strong_b(entry) && (bits & COMBO_BIT)) {
        snprintf(why, sizeof why, "profile 0x%03X's B grapples make a combo", profile);
    } else if (strong_b(lead) && (base_bits & COMBO_BIT)) {
        snprintf(why, sizeof why, "the B grapples of profile 0x%03X, the one it starts from, make a combo", base);
    } else if (!has_move) {
        snprintf(why, sizeof why, "profile 0x%03X has no move in entry 0x%03X", profile, entry);
    } else {
        return NULL;
    }
    return why;
}

/* Profile `profile`'s bits and move ids, read from the game's archive the first time; NULL when it cannot be read. */
static const Offer *offer(uint16_t profile) {
    Offer *o;

    if (!is_profile(profile)) {
        return NULL;
    }
    o = &g_offers[(profile - FIRST_PROFILE) / 3];
    if (o->read == 0) {
        uint8_t head[PROFILE_BYTES];
        uint32_t *words = malloc(TABLE_BYTES);
        int e;

        o->read = 2;
        if (words != NULL && g_read(profile, head, PROFILE_BYTES) && g_read(profile + 1u, words, TABLE_BYTES)) {
            res_convert(profile, head, PROFILE_BYTES);
            res_convert(profile + 1u, (uint8_t *)words, TABLE_BYTES);
            memcpy(&o->bits, head + 0x38, sizeof o->bits);
            for (e = 0; e < MOVE_SET_ENTRIES; e++) {
                o->move[e] = filled(words, e) ? (uint16_t)((words[e * 6 + 5] >> NAME_SHIFT) & NAME_MASK) : NO_MOVE;
            }
            o->read = 1;
        }
        free(words);
    }
    return o->read == 1 ? o : NULL;
}

/* Copies entry `from` of `src` and its animations into entry `to` of edited profile `s`. */
static void copy_entry(Slot *s, const Tables *src, int from, int to, int lead) {
    int fa, fb, ta, tb;

    memcpy(s->table + to * 6, src->words + from * 6, 6 * sizeof(uint32_t));
    slice(from, &fa, &fb);
    slice(to, &ta, &tb);
    if (fb - fa == tb - ta && fb > fa) {
        memcpy(s->list + ta, src->list + fa, (size_t)(fb - fa) * sizeof(uint16_t));
    }
    s->origin[to].from = src->profile;
    s->origin[to].entry = (uint16_t)from;
    s->origin[to].lead = (uint16_t)lead;
}

/* Gives out the holds of the changes of `s` in use (use[i]) in the base's table `target`; returns the change that
 * found no free hold entry, or -1. */
static int place_holds(const Slot *s, const Tables *target, Tables *const *sources, int nsources, const int *use,
                       Placed *placed, int *nplaced, const char **why) {
    uint8_t covered[MOVE_SET_ENTRIES] = { 0 };
    uint8_t named[HOLDS] = { 0 };
    uint8_t kept[HOLDS] = { 0 };
    uint8_t taken[HOLDS] = { 0 };
    int i, e, h;

    for (i = 0; i < s->count; i++) {
        int a, b, sa;

        if (use[i] && span(&s->changes[i], &a, &b, &sa)) {
            for (e = a; e <= b; e++) {
                covered[e] = 1;
            }
        }
    }
    for (e = 0; e < HOLD; e++) {
        if (filled(target->words, e) && leads_to_hold(target->words, e) && hold_of(target->words, e) < HOLDS) {
            named[hold_of(target->words, e)] = 1;
            if (!covered[e]) {
                kept[hold_of(target->words, e)] = 1;
            }
        }
    }
    for (h = 0; h < HOLDS; h++) {
        if (filled(target->words, HOLD + h) && !named[h]) {
            kept[h] = 1; /* a hold no move names: kept as it is */
        }
    }
    *nplaced = 0;
    for (i = 0; i < s->count; i++) {
        const Tables *src;
        int a, b, sa;

        if (!use[i] || !span(&s->changes[i], &a, &b, &sa)) {
            continue;
        }
        src = find(sources, nsources, s->changes[i].from);
        for (e = sa; e <= sa + b - a; e++) {
            int k, slot = -1, p;

            if (!filled(src->words, e) || !leads_to_hold(src->words, e)) {
                continue;
            }
            k = hold_of(src->words, e);
            if (k >= HOLDS || !filled(src->words, HOLD + k)) {
                *why = "the hold it leads into is not in its profile's table";
                return i;
            }
            for (p = 0; p < *nplaced; p++) {
                if (placed[p].from == src->profile && placed[p].hold == k) {
                    slot = placed[p].slot;
                }
            }
            if (slot >= 0) {
                continue; /* another given move of the same profile leads into the same hold */
            }
            if (!kept[k] && !taken[k]) {
                slot = k;
            }
            for (h = 0; h < HOLDS && slot < 0; h++) {
                if (!kept[h] && !taken[h] && slice_length(HOLD + h) == slice_length(HOLD + k)) {
                    slot = h;
                }
            }
            if (slot < 0) {
                *why = "the profile has no hold entry left for the hold it leads into";
                return i;
            }
            placed[*nplaced].from = src->profile;
            placed[*nplaced].lead = s->changes[i].lead;
            placed[*nplaced].hold = k;
            placed[*nplaced].slot = slot;
            (*nplaced)++;
            taken[slot] = 1;
        }
    }
    return -1;
}

/* Builds edited profile `slot` from its base and its changes (the steps at the top of this file). Returns 0 when the
 * tables cannot be read; then it is not built. A base that cannot be one builds it with base_problem saying why.
 * `quiet`: no line on the standard output for what is left out. */
static int build(int slot, int quiet) {
    Slot *s = &g_slots[slot];
    Tables *target = NULL;
    Tables *sources[MAX_CHANGES];
    Placed placed[HOLDS];
    int use[MAX_CHANGES];
    int nsources = 0, nplaced = 0;
    int ok = 0;
    int i, e;

    s->built = 0;
    s->base_problem[0] = '\0';
    if (!first_ok()) {
        return 0;
    }
    if (s->base == 0 || !is_profile(s->base)) {
        snprintf(s->base_problem, sizeof s->base_problem, "%s",
                 s->base == 0 ? "it has no wrestler's profile to start from" : "what it starts from is no profile");
        ok = 1;
        goto done;
    }
    target = malloc(sizeof *target);
    if (target == NULL || !read_tables(s->base, target)) {
        goto done;
    }
    if (target->bits & NO_GRAPPLES_BITS) {
        snprintf(s->base_problem, sizeof s->base_problem,
                 "profile 0x%03X, the one it starts from, is a manager's or valet's", s->base);
        ok = 1;
        goto done;
    }
    for (i = 0; i < s->count; i++) {
        const Change *c = &s->changes[i];
        const char *why = NULL;

        use[i] = 0;
        s->problem[i][0] = '\0';
        if (move_set_lead(c->lead) != c->lead) {
            why = "the entry is not a move's own";
        } else if (!is_profile(c->from) || (c->from == s->base && c->entry == c->lead)) {
            why = "the move is not another profile's";
        } else if (!move_set_fits(c->lead, c->entry)) {
            why = "the move's entry is not of the kind and shape this entry takes";
        } else {
            Tables *src = find(sources, nsources, c->from);

            if (src == NULL && c->from == s->base) {
                src = target; /* another entry's move of the base itself */
            }
            if (src == NULL) {
                src = malloc(sizeof *src);
                if (src == NULL || !read_tables(c->from, src)) {
                    free(src);
                    goto done;
                }
                sources[nsources++] = src;
            }
            why = refusal(src->profile, src->bits, filled(src->words, c->entry), c->entry, c->lead, s->base,
                          target->bits);
        }
        if (why != NULL) {
            snprintf(s->problem[i], sizeof s->problem[i], "%s", why);
        } else {
            use[i] = 1;
        }
    }
    if (find(sources, nsources, s->base) == NULL) {
        sources[nsources++] = target; /* found by profile like the others; freed once, below */
    }
    for (;;) {
        const char *why = NULL;
        int failed = place_holds(s, target, sources, nsources, use, placed, &nplaced, &why);

        if (failed < 0) {
            break;
        }
        use[failed] = 0; /* left out; its own entries keep their holds, so the holds are given out again */
        snprintf(s->problem[failed], sizeof s->problem[failed], "%s", why);
    }
    memcpy(s->head, target->head, sizeof s->head);
    memcpy(s->table, target->words, sizeof s->table);
    memcpy(s->list, target->list, sizeof s->list);
    memset(s->origin, 0, sizeof s->origin);
    for (i = 0; i < s->count; i++) {
        int a, b, sa;

        if (use[i] && span(&s->changes[i], &a, &b, &sa)) {
            const Tables *src = find(sources, nsources, s->changes[i].from);

            for (e = a; e <= b; e++) {
                copy_entry(s, src, sa + e - a, e, s->changes[i].lead);
            }
        }
    }
    for (i = 0; i < nplaced; i++) {
        copy_entry(s, find(sources, nsources, placed[i].from), HOLD + placed[i].hold, HOLD + placed[i].slot,
                   placed[i].lead);
    }
    for (i = 0; i < s->count; i++) {
        int a, b, sa;

        if (use[i] && span(&s->changes[i], &a, &b, &sa)) {
            const Tables *src = find(sources, nsources, s->changes[i].from);

            for (e = a; e <= b; e++) {
                int p, se = sa + e - a;

                if (!filled(src->words, se) || !leads_to_hold(src->words, se)) {
                    continue;
                }
                for (p = 0; p < nplaced; p++) {
                    if (placed[p].from == src->profile && placed[p].hold == hold_of(src->words, se)) {
                        s->table[e * 6 + 2] = (s->table[e * 6 + 2] & ~HOLD_MASK) | (uint32_t)placed[p].slot
                                                                                         << HOLD_SHIFT;
                    }
                }
            }
        }
    }
    for (i = 0; i < s->count && !quiet; i++) {
        if (s->problem[i][0] != '\0') {
            printf("move set: entry 0x%03X of profile 0x%03X keeps its move, as the move of profile 0x%03X's entry "
                   "0x%03X cannot be given: %s\n",
                   s->changes[i].lead, kSlots[slot].profile, s->changes[i].from, s->changes[i].entry, s->problem[i]);
        }
    }
    ok = 1;
done:
    if (ok && !quiet && s->base_problem[0] != '\0' && s->base != 0) {
        printf("move set: profile 0x%03X keeps the game's, as %s\n", kSlots[slot].profile, s->base_problem);
    }
    for (i = 0; i < nsources; i++) {
        if (sources[i] != target) {
            free(sources[i]);
        }
    }
    free(target);
    s->built = ok;
    return ok;
}

static int index_of(const Slot *s, int lead) {
    int i;

    for (i = 0; i < s->count; i++) {
        if (s->changes[i].lead == lead) {
            return i;
        }
    }
    return -1;
}

/* Makes entry `lead` of `s` come from entry `entry` of `from` (0: the base's own) in its changes, which stay in the
 * order of the entries. */
static void set_change(Slot *s, int lead, uint16_t from, int entry) {
    int i = 0;

    while (i < s->count && s->changes[i].lead < lead) {
        i++;
    }
    if (i < s->count && s->changes[i].lead == lead) {
        if (from != 0) {
            s->changes[i].from = from;
            s->changes[i].entry = (uint16_t)entry;
        } else {
            memmove(&s->changes[i], &s->changes[i + 1], (size_t)(s->count - i - 1) * sizeof s->changes[0]);
            s->count--;
        }
        return;
    }
    if (from == 0 || s->count == MAX_CHANGES) {
        return;
    }
    memmove(&s->changes[i + 1], &s->changes[i], (size_t)(s->count - i) * sizeof s->changes[0]);
    s->changes[i].lead = (uint16_t)lead;
    s->changes[i].from = from;
    s->changes[i].entry = (uint16_t)entry;
    s->count++;
}

/* Every profile built again when next wanted. */
static void changed_all(void) {
    int k;

    for (k = 0; k < MOVE_SET_SLOTS; k++) {
        g_slots[k].built = 0;
    }
    g_serial++;
}

void move_set_start(const int16_t *first) {
    g_first = first;
    g_first_ok = 0;
    changed_all();
}

void move_set_enable(int on) {
    if (g_enabled != (on != 0)) {
        g_enabled = on != 0;
        g_serial++;
    }
}

int move_set_enabled(void) {
    return g_enabled;
}

void move_set_set_base(int slot, uint16_t base) {
    Slot *s = slot_at(slot);

    if (s != NULL && s->base != base) {
        s->base = base;
        s->built = 0;
        g_serial++;
    }
}

uint16_t move_set_base(int slot) {
    const Slot *s = slot_at(slot);

    return s != NULL ? s->base : 0;
}

const char *move_set_base_check(uint16_t base) {
    static char why[WHY];
    const Offer *o;

    if (!is_profile(base)) {
        snprintf(why, sizeof why, "0x%03X is not a profile", base);
        return why;
    }
    o = offer(base);
    if (o == NULL) {
        snprintf(why, sizeof why, "profile 0x%03X's tables cannot be read", base);
    } else if (o->bits & NO_GRAPPLES_BITS) {
        snprintf(why, sizeof why, "profile 0x%03X is a manager's or valet's, who stays outside the ring", base);
    } else {
        return NULL;
    }
    return why;
}

void move_set_set_name(int slot, const char *name) {
    Slot *s = slot_at(slot);

    if (s != NULL && strncmp(s->name, name, sizeof s->name - 1) != 0) {
        snprintf(s->name, sizeof s->name, "%s", name);
        g_serial++;
    }
}

const char *move_set_name(int slot) {
    const Slot *s = slot_at(slot);

    return s != NULL ? s->name : "";
}

int move_set_ready(int slot) {
    const Slot *s = slot_at(slot);

    return s != NULL && s->base != 0;
}

int move_set_in_use(int slot) {
    Slot *s = slot_at(slot);

    return s != NULL && g_enabled && s->base != 0 && (s->built || build(slot, 0)) && s->base_problem[0] == '\0';
}

int move_set_edited(int slot) {
    if (slot < 0 || slot >= MOVE_SET_SLOTS) {
        return 0;
    }
    return g_slots[slot].count > 0 || g_slots[slot].name[0] != '\0' || g_slots[slot].base != MOVE_SET_DEFAULT_BASE;
}

int move_set_offered(int slot) {
    return move_set_edited(slot) && move_set_in_use(slot);
}

const char *move_set_base_problem(int slot) {
    Slot *s = slot_at(slot);

    if (s == NULL || s->base == 0 || (!s->built && !build(slot, 1))) {
        return NULL;
    }
    return s->base_problem[0] != '\0' ? s->base_problem : NULL;
}

const char *move_set_put(int slot, int lead, uint16_t from, int entry) {
    static char why[200];
    Change saved[MAX_CHANGES];
    Slot *s = slot_at(slot);
    int saved_count;
    const char *bad;
    int at;

    if (s == NULL) {
        return "there is no such edited profile";
    }
    bad = misfit(s, lead, from, entry);
    if (bad != NULL) {
        return bad;
    }
    if (from != 0 && s->base == 0) {
        return "it has no wrestler's profile to start from yet";
    }
    saved_count = s->count;
    memcpy(saved, s->changes, (size_t)s->count * sizeof s->changes[0]);
    set_change(s, lead, from, entry);
    g_serial++;
    if (from == 0) {
        build(slot, 1); /* the base's own move back: always done, even when the tables cannot be read now */
        return NULL;
    }
    at = index_of(s, lead);
    if (!build(slot, 1)) {
        snprintf(why, sizeof why, "the profiles' tables cannot be read: moves can be given only when the game runs "
                                  "from its archive, as in the player's launch");
    } else if (s->base_problem[0] != '\0') {
        snprintf(why, sizeof why, "%s", s->base_problem);
    } else if (at >= 0 && s->problem[at][0] != '\0') {
        snprintf(why, sizeof why, "%s", s->problem[at]);
    } else {
        return NULL;
    }
    memcpy(s->changes, saved, (size_t)saved_count * sizeof s->changes[0]);
    s->count = saved_count;
    build(slot, 1);
    return why;
}

void move_set_add(int slot, int lead, uint16_t from, int entry) {
    Slot *s = slot_at(slot);

    if (s == NULL || lead < 0 || move_set_lead(lead) != lead || from == 0 || entry < 0 ||
        move_set_lead(entry) != entry) {
        printf("move set: entry 0x%03X cannot be given the move of entry 0x%03X; left out\n", lead, entry);
        return;
    }
    set_change(s, lead, from, entry);
    s->built = 0;
    g_serial++;
}

void move_set_clear(int slot) {
    Slot *s = slot_at(slot);

    if (s != NULL) {
        s->count = 0;
        s->built = 0;
        g_serial++;
    }
}

int move_set_count(int slot) {
    const Slot *s = slot_at(slot);

    return s != NULL ? s->count : 0;
}

void move_set_get(int slot, int i, int *lead, uint16_t *from, int *entry) {
    const Slot *s = slot_at(slot);
    int ok = s != NULL && i >= 0 && i < s->count;

    *lead = ok ? s->changes[i].lead : -1;
    *from = ok ? s->changes[i].from : 0;
    *entry = ok ? s->changes[i].entry : -1;
}

uint16_t move_set_from(int slot, int lead, int *entry) {
    const Slot *s = slot_at(slot);
    int i = s != NULL ? index_of(s, lead) : -1;

    if (entry != NULL) {
        *entry = i >= 0 ? s->changes[i].entry : lead;
    }
    return i >= 0 ? s->changes[i].from : 0;
}

const char *move_set_problem(int slot, int lead) {
    Slot *s = slot_at(slot);
    int i = s != NULL ? index_of(s, lead) : -1;

    if (i < 0 || (!s->built && !build(slot, 1)) || s->base_problem[0] != '\0') {
        return NULL;
    }
    return s->problem[i][0] != '\0' ? s->problem[i] : NULL;
}

int move_set_origin(int slot, int entry, MoveSetOrigin *out) {
    const Slot *s = slot_at(slot);

    memset(out, 0, sizeof *out);
    if (s == NULL || !s->built || s->base_problem[0] != '\0' || s->count == 0 || entry < 0 ||
        entry >= MOVE_SET_ENTRIES) {
        return 0;
    }
    *out = s->origin[entry];
    return out->from != 0;
}

uint32_t move_set_changes(void) {
    return g_serial;
}

int move_set_readable(void) {
    return offer(kSlots[0].profile) != NULL;
}

int move_set_move_id(uint16_t profile, int entry, uint16_t *move) {
    const Offer *o = offer(profile);

    if (o == NULL || entry < 0 || entry >= MOVE_SET_ENTRIES || o->move[entry] == NO_MOVE) {
        return 0;
    }
    *move = o->move[entry];
    return 1;
}

const char *move_set_check(int slot, int lead, uint16_t from, int entry) {
    static char why[WHY];
    const Slot *s = slot_at(slot);
    const char *bad;
    const Offer *o;
    const Offer *b;

    if (s == NULL) {
        return "there is no such edited profile";
    }
    bad = misfit(s, lead, from, entry);
    if (bad != NULL || from == 0) {
        return bad;
    }
    o = offer(from);
    if (o == NULL) {
        snprintf(why, sizeof why, "profile 0x%03X's tables cannot be read", from);
        return why;
    }
    b = s->base != 0 ? offer(s->base) : NULL;
    return refusal(from, o->bits, o->move[entry] != NO_MOVE, entry, lead, s->base, b != NULL ? b->bits : 0);
}

void move_set_loaded(uint32_t id, void *buf, int32_t size, int preview) {
    Slot *s;
    int slot = -1, k;
    uint32_t part;

    for (k = 0; k < MOVE_SET_SLOTS; k++) {
        if (id >= kSlots[k].profile && id <= kSlots[k].profile + 2u) {
            slot = k;
        }
    }
    if (slot < 0) {
        return;
    }
    s = &g_slots[slot];
    if ((!g_enabled && !preview) || s->base == 0 || (s->count == 0 && s->base == kSlots[slot].profile)) {
        return; /* off, not set up, or the profile's own unchanged */
    }
    if (!s->built && !build(slot, preview)) {
        if (!g_warned) {
            printf("move set: the profiles' tables cannot be read (the game does not run from its archive), so the "
                   "edited profiles keep the game's\n");
            g_warned = 1;
        }
        return;
    }
    if (s->base_problem[0] != '\0') {
        return;
    }
    part = id - kSlots[slot].profile;
    if (part == 0 && size == PROFILE_BYTES) {
        memcpy(buf, s->head, PROFILE_BYTES);
    } else if (part == 1 && size == TABLE_BYTES) {
        memcpy(buf, s->table, TABLE_BYTES);
    } else if (part == 2 && size == LIST_BYTES) {
        memcpy(buf, s->list, LIST_BYTES);
    }
}

void move_set_reader(int32_t (*read)(uint32_t id, void *buf, int32_t size)) {
    g_read = read != NULL ? read : port_res_read;
    memset(g_offers, 0, sizeof g_offers);
    changed_all();
}
