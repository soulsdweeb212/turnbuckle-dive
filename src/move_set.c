/* The move set (src/move_set.h): moves of other profiles given to profile 0x1C7.
 *
 * How the set is built (build), each time it changes and when the game first loads 0x1C7's tables after that:
 * 1. 0x1C7's own tables, and those of each profile a move comes from, are read from the game's archive and put in
 *    the PC's byte order (res_convert), as the game's loader does.
 * 2. Each change is checked: the source entry must be one the entry can take (move_set_fits: itself, or one of its
 *    group of the same shape); the source must be a wrestler's profile (not a manager's or valet's, whose entries are
 *    other moves), with a move in that entry; a strong B grapple cannot come from a profile whose B grapples make a
 *    combo, as 0x1C7's do not, into any entry.
 * 3. The holds. A hold 0x1C7 keeps is one that one of its own moves still leads into, or one that no move names. Each
 *    hold a given move leads into goes into the same hold entry when 0x1C7 does not keep that one, else into the
 *    first it does not keep. When none is left, that change is left out and the holds are given out again.
 * 4. The copies: each given move's entries and their animations (the source move's first entry into the given entry's
 *    move's first, and so on), then each hold, then each move's link to its hold.
 * The result is kept (g_table, g_list) and copied over 0x1C7's tables each time the game loads them
 * (move_set_loaded). */
#include "move_set.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

#define TABLE_ID (MOVE_SET_PROFILE + 1u) /* 0x1C7's move table */
#define LIST_ID (MOVE_SET_PROFILE + 2u)  /* and its animation list */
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
 * into it), a combo's (0x1C7 has none), or entries the game never starts. */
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

/* A hold of a given move, and the hold entry of 0x1C7 it goes into. */
typedef struct {
    uint16_t from;
    uint16_t lead; /* the first given move that leads into it */
    int hold;      /* its number in the profile it comes from */
    int slot;      /* its number in 0x1C7's table */
} Placed;

static Change g_changes[MAX_CHANGES];
static int g_count;
static uint32_t g_serial = 1;
static const int16_t *g_first;
static int g_first_ok; /* first_ok found g_first filled */
static int32_t (*g_read)(uint32_t id, void *buf, int32_t size) = port_res_read;

/* The set as last built: 0x1C7's table and list with the changes, where each entry comes from, and why a change is
 * left out (by the change's place in g_changes). */
static int g_built;
static uint32_t g_table[WORDS];
static uint16_t g_list[VALUES];
static MoveSetOrigin g_origin[MOVE_SET_ENTRIES];
static char g_problem[MAX_CHANGES][120];
static int g_warned;
static Offer g_offers[PROFILES];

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

/* Whether the game's table of where entries start is one the set can use: filled (the game's variables are read from
 * the ROM as the game boots), rising, inside a list. */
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

/* Change c's entries: its move in 0x1C7 from *a to *b, and where the source's move starts, *sa. */
static int span(const Change *c, int *a, int *b, int *sa) {
    int sb;

    return move_set_move(c->lead, a, b) && move_set_move(c->entry, sa, &sb) && sb - *sa == *b - *a;
}

static int read_tables(uint16_t profile, Tables *t) {
    uint8_t head[PROFILE_BYTES];

    if (!g_read(profile, head, PROFILE_BYTES) || !g_read(profile + 1u, t->words, TABLE_BYTES) ||
        !g_read(profile + 2u, t->list, LIST_BYTES)) {
        return 0;
    }
    /* Into the PC's byte order, as the game's loader puts them (port_res_loaded). */
    res_convert(profile, head, PROFILE_BYTES);
    res_convert(profile + 1u, (uint8_t *)t->words, TABLE_BYTES);
    res_convert(profile + 2u, (uint8_t *)t->list, LIST_BYTES);
    memcpy(&t->bits, head + 0x38, sizeof t->bits);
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

/* Why entry `lead` of 0x1C7 cannot be given the move of profile `from`'s entry `entry` (`from` 0: its own move back),
 * whatever the tables hold, or NULL. */
static const char *misfit(int lead, uint16_t from, int entry) {
    static char why[160];

    if (lead < 0 || move_set_lead(lead) != lead) {
        snprintf(why, sizeof why, "entry 0x%03X is not a move's own entry", lead);
    } else if (from != 0 && (!is_profile(from) || from == MOVE_SET_PROFILE)) {
        snprintf(why, sizeof why, "0x%03X is not another profile", from);
    } else if (from != 0 && !move_set_fits(lead, entry)) {
        snprintf(why, sizeof why, "entry 0x%03X takes no move of entry 0x%03X, which is not of its kind and shape",
                 lead, entry);
    } else {
        return NULL;
    }
    return why;
}

/* Why the move in entry `entry` of profile `profile` (ability bits `bits`, and whether the entry holds a move) cannot
 * be given to 0x1C7, or NULL. */
static const char *refusal(uint16_t profile, uint64_t bits, int has_move, int entry) {
    static char why[120];

    if (bits & NO_GRAPPLES_BITS) {
        snprintf(why, sizeof why, "profile 0x%03X is a manager's or valet's, whose entries hold other moves", profile);
    } else if ((entry == 0x021 || entry == 0x026 || entry == 0x02B) && (bits & COMBO_BIT)) {
        snprintf(why, sizeof why, "profile 0x%03X's B grapples make a combo, and 0x1C7's do not", profile);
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

/* Copies entry `from` of `src` and its animations into entry `to` of the set. */
static void copy_entry(const Tables *src, int from, int to, int lead) {
    int fa, fb, ta, tb;

    memcpy(g_table + to * 6, src->words + from * 6, 6 * sizeof(uint32_t));
    slice(from, &fa, &fb);
    slice(to, &ta, &tb);
    if (fb - fa == tb - ta && fb > fa) {
        memcpy(g_list + ta, src->list + fa, (size_t)(fb - fa) * sizeof(uint16_t));
    }
    g_origin[to].from = src->profile;
    g_origin[to].entry = (uint16_t)from;
    g_origin[to].lead = (uint16_t)lead;
}

/* Gives out the holds of the changes in use (use[i]); returns the change that found no free hold entry, or -1. */
static int place_holds(const Tables *target, Tables *const *sources, int nsources, const int *use, Placed *placed,
                       int *nplaced, const char **why) {
    uint8_t covered[MOVE_SET_ENTRIES] = { 0 };
    uint8_t named[HOLDS] = { 0 };
    uint8_t kept[HOLDS] = { 0 };
    uint8_t taken[HOLDS] = { 0 };
    int i, e, h;

    for (i = 0; i < g_count; i++) {
        int a, b, sa;

        if (use[i] && span(&g_changes[i], &a, &b, &sa)) {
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
    for (i = 0; i < g_count; i++) {
        const Tables *src;
        int a, b, sa;

        if (!use[i] || !span(&g_changes[i], &a, &b, &sa)) {
            continue;
        }
        src = find(sources, nsources, g_changes[i].from);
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
                *why = "0x1C7 has no hold entry left for the hold it leads into";
                return i;
            }
            placed[*nplaced].from = src->profile;
            placed[*nplaced].lead = g_changes[i].lead;
            placed[*nplaced].hold = k;
            placed[*nplaced].slot = slot;
            (*nplaced)++;
            taken[slot] = 1;
        }
    }
    return -1;
}

/* Builds the set from the tables (the steps at the top of this file). Returns 0 when the tables cannot be read; then
 * the set is not built. `quiet`: no line on the standard output for a change left out. */
static int build(int quiet) {
    Tables *target = NULL;
    Tables *sources[MAX_CHANGES];
    Placed placed[HOLDS];
    int use[MAX_CHANGES];
    int nsources = 0, nplaced = 0;
    int ok = 0;
    int i, e;

    g_built = 0;
    if (!first_ok()) {
        return 0;
    }
    target = malloc(sizeof *target);
    if (target == NULL || !read_tables(MOVE_SET_PROFILE, target)) {
        goto done;
    }
    for (i = 0; i < g_count; i++) {
        const Change *c = &g_changes[i];
        const char *why = NULL;

        use[i] = 0;
        g_problem[i][0] = '\0';
        if (move_set_lead(c->lead) != c->lead) {
            why = "the entry is not a move's own";
        } else if (!is_profile(c->from) || c->from == MOVE_SET_PROFILE) {
            why = "the move is not another profile's";
        } else if (!move_set_fits(c->lead, c->entry)) {
            why = "the move's entry is not of the kind and shape this entry takes";
        } else {
            Tables *src = find(sources, nsources, c->from);

            if (src == NULL) {
                src = malloc(sizeof *src);
                if (src == NULL || !read_tables(c->from, src)) {
                    free(src);
                    goto done;
                }
                sources[nsources++] = src;
            }
            why = refusal(src->profile, src->bits, filled(src->words, c->entry), c->entry);
        }
        if (why != NULL) {
            snprintf(g_problem[i], sizeof g_problem[i], "%s", why);
        } else {
            use[i] = 1;
        }
    }
    for (;;) {
        const char *why = NULL;
        int failed = place_holds(target, sources, nsources, use, placed, &nplaced, &why);

        if (failed < 0) {
            break;
        }
        use[failed] = 0; /* left out; its own entries keep their holds, so the holds are given out again */
        snprintf(g_problem[failed], sizeof g_problem[failed], "%s", why);
    }
    memcpy(g_table, target->words, sizeof g_table);
    memcpy(g_list, target->list, sizeof g_list);
    memset(g_origin, 0, sizeof g_origin);
    for (i = 0; i < g_count; i++) {
        int a, b, sa;

        if (use[i] && span(&g_changes[i], &a, &b, &sa)) {
            const Tables *src = find(sources, nsources, g_changes[i].from);

            for (e = a; e <= b; e++) {
                copy_entry(src, sa + e - a, e, g_changes[i].lead);
            }
        }
    }
    for (i = 0; i < nplaced; i++) {
        copy_entry(find(sources, nsources, placed[i].from), HOLD + placed[i].hold, HOLD + placed[i].slot,
                   placed[i].lead);
    }
    for (i = 0; i < g_count; i++) {
        int a, b, sa;

        if (use[i] && span(&g_changes[i], &a, &b, &sa)) {
            const Tables *src = find(sources, nsources, g_changes[i].from);

            for (e = a; e <= b; e++) {
                int p, se = sa + e - a;

                if (!filled(src->words, se) || !leads_to_hold(src->words, se)) {
                    continue;
                }
                for (p = 0; p < nplaced; p++) {
                    if (placed[p].from == src->profile && placed[p].hold == hold_of(src->words, se)) {
                        g_table[e * 6 + 2] = (g_table[e * 6 + 2] & ~HOLD_MASK) | (uint32_t)placed[p].slot << HOLD_SHIFT;
                    }
                }
            }
        }
    }
    for (i = 0; i < g_count && !quiet; i++) {
        if (g_problem[i][0] != '\0') {
            printf("move set: entry 0x%03X of profile 0x%03X keeps its own move, as the move of profile 0x%03X's entry "
                   "0x%03X cannot be given: %s\n",
                   g_changes[i].lead, MOVE_SET_PROFILE, g_changes[i].from, g_changes[i].entry, g_problem[i]);
        }
    }
    ok = 1;
done:
    for (i = 0; i < nsources; i++) {
        free(sources[i]);
    }
    free(target);
    g_built = ok;
    return ok;
}

static int index_of(int lead) {
    int i;

    for (i = 0; i < g_count; i++) {
        if (g_changes[i].lead == lead) {
            return i;
        }
    }
    return -1;
}

/* Makes entry `lead` come from entry `entry` of `from` (0: its own) in g_changes, which stays in the order of the
 * entries. */
static void set_change(int lead, uint16_t from, int entry) {
    int i = 0;

    while (i < g_count && g_changes[i].lead < lead) {
        i++;
    }
    if (i < g_count && g_changes[i].lead == lead) {
        if (from != 0) {
            g_changes[i].from = from;
            g_changes[i].entry = (uint16_t)entry;
        } else {
            memmove(&g_changes[i], &g_changes[i + 1], (size_t)(g_count - i - 1) * sizeof g_changes[0]);
            g_count--;
        }
        return;
    }
    if (from == 0 || g_count == MAX_CHANGES) {
        return;
    }
    memmove(&g_changes[i + 1], &g_changes[i], (size_t)(g_count - i) * sizeof g_changes[0]);
    g_changes[i].lead = (uint16_t)lead;
    g_changes[i].from = from;
    g_changes[i].entry = (uint16_t)entry;
    g_count++;
}

void move_set_start(const int16_t *first) {
    g_first = first;
    g_first_ok = 0;
    g_built = 0;
}

const char *move_set_put(int lead, uint16_t from, int entry) {
    static char why[200];
    Change saved[MAX_CHANGES];
    int saved_count = g_count;
    const char *bad = misfit(lead, from, entry);
    int at;

    if (bad != NULL) {
        return bad;
    }
    memcpy(saved, g_changes, (size_t)g_count * sizeof g_changes[0]);
    set_change(lead, from, entry);
    g_serial++;
    if (from == 0) {
        build(1); /* its own move back: always done, even when the tables cannot be read now */
        return NULL;
    }
    at = index_of(lead);
    if (!build(1)) {
        snprintf(why, sizeof why, "the profiles' tables cannot be read: moves can be given only when the game runs "
                                  "from its archive, as in the player's launch");
    } else if (at >= 0 && g_problem[at][0] != '\0') {
        snprintf(why, sizeof why, "%s", g_problem[at]);
    } else {
        return NULL;
    }
    memcpy(g_changes, saved, (size_t)saved_count * sizeof g_changes[0]);
    g_count = saved_count;
    build(1);
    return why;
}

void move_set_add(int lead, uint16_t from, int entry) {
    if (lead < 0 || move_set_lead(lead) != lead || from == 0 || entry < 0 || move_set_lead(entry) != entry) {
        printf("move set: entry 0x%03X cannot be given the move of entry 0x%03X; left out\n", lead, entry);
        return;
    }
    set_change(lead, from, entry);
    g_built = 0;
    g_serial++;
}

void move_set_clear(void) {
    g_count = 0;
    g_built = 0;
    g_serial++;
}

int move_set_count(void) {
    return g_count;
}

void move_set_get(int i, int *lead, uint16_t *from, int *entry) {
    *lead = i >= 0 && i < g_count ? g_changes[i].lead : -1;
    *from = i >= 0 && i < g_count ? g_changes[i].from : 0;
    *entry = i >= 0 && i < g_count ? g_changes[i].entry : -1;
}

uint16_t move_set_from(int lead, int *entry) {
    int i = index_of(lead);

    if (entry != NULL) {
        *entry = i >= 0 ? g_changes[i].entry : lead;
    }
    return i >= 0 ? g_changes[i].from : 0;
}

const char *move_set_problem(int lead) {
    int i = index_of(lead);

    if (i < 0 || (!g_built && !build(1))) {
        return NULL;
    }
    return g_problem[i][0] != '\0' ? g_problem[i] : NULL;
}

int move_set_origin(int entry, MoveSetOrigin *out) {
    memset(out, 0, sizeof *out);
    if (!g_built || g_count == 0 || entry < 0 || entry >= MOVE_SET_ENTRIES) {
        return 0;
    }
    *out = g_origin[entry];
    return out->from != 0;
}

uint32_t move_set_changes(void) {
    return g_serial;
}

int move_set_readable(void) {
    return offer(MOVE_SET_PROFILE) != NULL;
}

int move_set_move_id(uint16_t profile, int entry, uint16_t *move) {
    const Offer *o = offer(profile);

    if (o == NULL || entry < 0 || entry >= MOVE_SET_ENTRIES || o->move[entry] == NO_MOVE) {
        return 0;
    }
    *move = o->move[entry];
    return 1;
}

const char *move_set_check(int lead, uint16_t from, int entry) {
    static char why[120];
    const char *bad = misfit(lead, from, entry);
    const Offer *o;

    if (bad != NULL || from == 0) {
        return bad;
    }
    o = offer(from);
    if (o == NULL) {
        snprintf(why, sizeof why, "profile 0x%03X's tables cannot be read", from);
        return why;
    }
    return refusal(from, o->bits, o->move[entry] != NO_MOVE, entry);
}

void move_set_loaded(uint32_t id, void *buf, int32_t size) {
    if (g_count == 0 || (id != TABLE_ID && id != LIST_ID)) {
        return;
    }
    if (!g_built && !build(0)) {
        if (!g_warned) {
            printf("move set: the profiles' tables cannot be read (the game does not run from its archive), so "
                   "profile 0x%03X keeps its own moves\n",
                   MOVE_SET_PROFILE);
            g_warned = 1;
        }
        return;
    }
    if (id == TABLE_ID && size == TABLE_BYTES) {
        memcpy(buf, g_table, TABLE_BYTES);
    } else if (id == LIST_ID && size == LIST_BYTES) {
        memcpy(buf, g_list, LIST_BYTES);
    }
}

void move_set_reader(int32_t (*read)(uint32_t id, void *buf, int32_t size)) {
    g_read = read != NULL ? read : port_res_read;
    g_built = 0;
    memset(g_offers, 0, sizeof g_offers);
}
