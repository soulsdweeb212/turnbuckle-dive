/* Tests of the edited move profiles (src/move_set.h), with made-up profiles instead of the ROM's, read through
 * move_set_reader.
 *
 * Profile 0x1C7 (slot 0, which starts from its own) has holds in hold entries 0 to 9: its entries 0x003, 0x012, 0x017
 * and 0x021 lead into holds 0, 3, 4 and 9, and the others are filled but named by no move. Profile 0x12B's 0x012 and
 * 0x017 lead into its hold 4, and the reversal 0x013 into its hold 5. It checks, through port_res_loaded as the game's
 * loader calls it:
 * - with no change, 0x1C7's tables load as they are;
 * - giving 0x012 the move of 0x12B copies 0x012 to 0x016 and their animations; hold 4 of 0x12B goes into hold entry 3
 *   (0x1C7's 0x012 no longer uses it, and 0x017 still uses 4), hold 5 into entry 10 (the first free one, as 5 to 8 are
 *   kept), and 0x012 and 0x013 name those entries;
 * - giving 0x017 the move of 0x12B too: both lead into the one copy of hold 4, now in entry 4;
 * - putting each one back gives back 0x1C7's own tables;
 * - which entries can take which entry's move (move_set_fits, move_set_group): a front grapple any front grapple's with
 *   reversals, a weak A front grapple only a weak A one's, a special only the same special's, and no two entries whose
 *   animations differ in number; giving 0x003 the move of 0x12B's 0x012 copies 0x012 to 0x016 into 0x003 to 0x007,
 *   with their holds;
 * - what cannot be given is refused and changes nothing: a combo profile's strong B grapple, a manager's move, an entry
 *   with no move, an entry that comes with another one's move, a hold, 0x1C7's own move, a number that is no profile,
 *   and a move whose hold finds no free hold entry;
 * - a profile read from a file (move_set_add) leaves out what cannot be given, a move of another kind of entry too,
 *   and makes the rest;
 * - the five profiles and their owners; off, the game gets the game's tables, and the Move Viewer's own loads still
 *   the edited ones; another entry's move of the profile it starts from;
 * - a manager's profile (0x131, slot 2): at first it loads as 0x1C7 (values, table, list), a wrestler, and is not
 *   offered to Extra Characters until it is changed and on; with none to start from, it takes no move and loads as
 *   the game's; with another wrestler's, it loads as that one with the moves given to it, and 0x1C7 does not change;
 *   a manager's to start from is refused; starting from a combo profile, its strong B grapples take no move;
 * - what the editor is shown: the move ids of a profile's entries, and which moves can be offered;
 * - with nothing to read (the game not running from its archive), no move can be given.
 * It prints "FAIL" and a reason for each check that does not hold, and ends with exit code 1 when one did not. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "move_set.h"

#define ENTRIES 279
#define WORDS (ENTRIES * 6)
#define VALUES 763
#define HOLD 0x0EF
#define HOLDS 33

#define TARGET 0x1C7
#define SOURCE 0x12B  /* a wrestler */
#define COMBO 0x158   /* a wrestler whose B grapples make a combo */
#define MANAGER 0x131 /* no grapples */
#define SOURCE2 0x134 /* another wrestler */
#define S0 0          /* the edited profile 0x1C7 */
#define S2 2          /* the edited profile 0x131, a manager's */

typedef struct {
    uint16_t id;
    uint64_t bits;
    uint32_t words[WORDS];
    uint16_t list[VALUES];
} Fake;

static Fake g_fakes[5];
static int16_t g_first[ENTRIES];
static int g_failures;

static void check(int ok, const char *what) {
    if (!ok) {
        printf("FAIL: %s\n", what);
        g_failures++;
    }
}

/* Entry e of f filled with words that say whose they are; `hold` >= 0: it leads into that hold. */
static void fill(Fake *f, int e, int hold) {
    uint32_t *w = f->words + e * 6;

    w[0] = (uint32_t)f->id << 16 | (uint32_t)e;
    w[1] = 0x01010101u ^ (uint32_t)e;
    w[2] = (hold >= 0 ? (uint32_t)hold << 26 : 0u) | (uint32_t)e;
    w[3] = 0;
    w[4] = hold >= 0 ? 0x400u << 6 : 0u; /* flags 0x400: a hold follows */
    w[5] = (uint32_t)(e + 1) << 5;
}

static void make(Fake *f, uint16_t id, uint64_t bits) {
    int i;

    memset(f, 0, sizeof *f);
    f->id = id;
    f->bits = bits;
    for (i = 0; i < HOLD; i++) {
        fill(f, i, -1);
    }
    for (i = 0x110; i < ENTRIES; i++) {
        fill(f, i, -1);
    }
    for (i = 0; i < VALUES; i++) {
        f->list[i] = (uint16_t)((id & 0x3Fu) << 10 | (unsigned)i);
    }
}

static const Fake *fake(uint32_t profile) {
    size_t i;

    for (i = 0; i < sizeof g_fakes / sizeof g_fakes[0]; i++) {
        if (g_fakes[i].id == profile) {
            return &g_fakes[i];
        }
    }
    return NULL;
}

static void put_be(uint8_t *p, uint64_t v, int bytes) {
    int i;

    for (i = 0; i < bytes; i++) {
        p[i] = (uint8_t)(v >> (8 * (bytes - 1 - i)));
    }
}

/* Resource `id` of a made-up profile, in the N64's byte order, as the game's archive gives it. */
static void resource(uint32_t id, uint8_t *buf, int32_t size) {
    const Fake *f = fake(id - (id - 0x12Bu) % 3);
    int i;

    memset(buf, 0, (size_t)size);
    switch ((id - 0x12Bu) % 3) {
    case 0:
        put_be(buf + 0x38, f->bits, 8);
        break;
    case 1:
        for (i = 0; i < WORDS; i++) {
            put_be(buf + i * 4, f->words[i], 4);
        }
        break;
    default:
        for (i = 0; i < VALUES; i++) {
            put_be(buf + i * 2, f->list[i], 2);
        }
        break;
    }
}

static int32_t read_none(uint32_t id, void *buf, int32_t size) {
    (void)id;
    (void)buf;
    (void)size;
    return 0;
}

static int32_t read_fake(uint32_t id, void *buf, int32_t size) {
    int32_t want;

    if (id < 0x12B || fake(id - (id - 0x12Bu) % 3) == NULL) {
        return 0;
    }
    want = (id - 0x12Bu) % 3 == 0 ? 0x40 : (id - 0x12Bu) % 3 == 1 ? WORDS * 4 : VALUES * 2;
    if (size != want) {
        printf("FAIL: resource 0x%X asked for with %d bytes, not %d\n", id, (int)size, (int)want);
        g_failures++;
        return 0;
    }
    resource(id, buf, size);
    return 1;
}

/* What the game gets when it loads profile `profile`: its values (their ability bits into *bits), table and list,
 * through port_res_loaded, as its loader calls it. */
static void load_profile(uint32_t profile, uint64_t *bits, uint32_t words[WORDS], uint16_t list[VALUES]) {
    static uint8_t head[0x40];
    static uint8_t table[WORDS * 4];
    static uint8_t values[VALUES * 2];

    resource(profile, head, sizeof head);
    port_res_loaded(profile, head, sizeof head);
    memcpy(bits, head + 0x38, sizeof *bits);
    resource(profile + 1, table, sizeof table);
    port_res_loaded(profile + 1, table, sizeof table);
    memcpy(words, table, sizeof table);
    resource(profile + 2, values, sizeof values);
    port_res_loaded(profile + 2, values, sizeof values);
    memcpy(list, values, sizeof values);
}

/* What the game gets when it loads 0x1C7's table and list. */
static void load(uint32_t words[WORDS], uint16_t list[VALUES]) {
    uint64_t bits;

    load_profile(TARGET, &bits, words, list);
}

static int hold_of(const uint32_t *words, int e) {
    return (int)(words[e * 6 + 2] >> 26);
}

/* Whether entry `to` of the loaded table is entry `from` of `f` (its link to a hold aside), animations included. */
static int same_entry(const uint32_t *words, const uint16_t *list, int to, const Fake *f, int from) {
    int i;
    int a = g_first[to], b = to + 1 < ENTRIES ? g_first[to + 1] : VALUES;
    int c = g_first[from];

    for (i = 0; i < 6; i++) {
        uint32_t mask = i == 2 ? 0x03FFFFFFu : 0xFFFFFFFFu;

        if ((words[to * 6 + i] & mask) != (f->words[from * 6 + i] & mask)) {
            return 0;
        }
    }
    for (i = a; i < b; i++) {
        if (list[i] != f->list[c + i - a]) {
            return 0;
        }
    }
    return 1;
}

static int same_as(const uint32_t *words, const uint16_t *list, const Fake *f) {
    return memcmp(words, f->words, sizeof f->words) == 0 && memcmp(list, f->list, sizeof f->list) == 0;
}

static int origin_is(int entry, uint16_t from, int src_entry, int lead) {
    MoveSetOrigin o;
    int copied = move_set_origin(S0, entry, &o);

    return from == 0 ? !copied : copied && o.from == from && o.entry == src_entry && o.lead == lead;
}

int main(void) {
    static uint32_t words[WORDS];
    static uint16_t list[VALUES];
    Fake *target = &g_fakes[0];
    Fake *source = &g_fakes[1];
    uint32_t changes;
    uint16_t move = 0;
    int e, n, h;

    /* Two values an entry, eight a hold, one after the holds: 749 of a list's 763. */
    for (e = 0, n = 0; e < ENTRIES; e++) {
        g_first[e] = (int16_t)n;
        n += e < HOLD ? 2 : e < HOLD + HOLDS ? 8 : 1;
    }
    make(target, TARGET, 0);
    for (h = 0; h < 10; h++) {
        fill(target, HOLD + h, -1);
    }
    fill(target, 0x003, 0);
    fill(target, 0x012, 3);
    fill(target, 0x017, 4);
    fill(target, 0x021, 9);
    make(source, SOURCE, 0);
    for (h = 0; h < 21; h++) {
        fill(source, HOLD + h, -1);
    }
    fill(source, 0x012, 4);
    fill(source, 0x017, 4);
    fill(source, 0x013, 5);
    memset(source->words + 0x0BB * 6, 0, 6 * sizeof(uint32_t)); /* no move in 0x0BB */
    make(&g_fakes[2], COMBO, 0x1);
    make(&g_fakes[3], MANAGER, 0x20000000000ull);
    make(&g_fakes[4], SOURCE2, 0);
    fill(&g_fakes[4], HOLD, -1);
    fill(&g_fakes[4], 0x003, 0);
    move_set_reader(read_fake);
    move_set_start(g_first);
    move_set_enable(1);

    check(move_set_readable(), "the made-up profiles can be read");
    check(move_set_move_id(SOURCE, 0x012, &move) && move == 0x013, "0x12B's entry 0x012 holds move 0x013");
    check(!move_set_move_id(SOURCE, 0x0BB, &move), "0x12B's entry 0x0BB holds no move");
    check(!move_set_move_id(0x12E, 0x012, &move), "a profile that cannot be read holds no move");
    check(move_set_check(S0, 0x012, SOURCE, 0x012) == NULL, "0x12B's 0x012 is offered");
    check(move_set_check(S0, 0x021, COMBO, 0x021) != NULL && move_set_check(S0, 0x026, MANAGER, 0x026) != NULL &&
              move_set_check(S0, 0x0BB, SOURCE, 0x0BB) != NULL && move_set_check(S0, 0x013, SOURCE, 0x013) != NULL &&
              move_set_check(S0, 0x012, TARGET, 0x012) != NULL && move_set_check(S0, 0x012, 0x12E, 0x012) != NULL,
          "what cannot be given is not offered");

    load(words, list);
    check(same_as(words, list, target), "with no change, 0x1C7's tables load as they are");

    changes = move_set_changes();
    check(move_set_put(S0, 0x012, SOURCE, 0x012) == NULL, "0x012 can be given 0x12B's move");
    check(move_set_changes() != changes, "a change is counted");
    load(words, list);
    for (e = 0x012; e <= 0x016; e++) {
        check(same_entry(words, list, e, source, e), "0x012 to 0x016 are 0x12B's");
        check(origin_is(e, SOURCE, e, 0x012), "0x012 to 0x016 come from 0x12B's 0x012");
    }
    check(hold_of(words, 0x012) == 3, "0x012 leads into hold entry 3, which 0x1C7's 0x012 alone used");
    check(hold_of(words, 0x013) == 10, "0x013 leads into hold entry 10, the first that 0x1C7 does not keep");
    check(same_entry(words, list, HOLD + 3, source, HOLD + 4), "hold entry 3 is 0x12B's hold 4");
    check(same_entry(words, list, HOLD + 10, source, HOLD + 5), "hold entry 10 is 0x12B's hold 5");
    check(origin_is(HOLD + 3, SOURCE, HOLD + 4, 0x012) && origin_is(HOLD + 10, SOURCE, HOLD + 5, 0x012),
          "the two holds come with 0x012");
    check(same_entry(words, list, 0x017, target, 0x017) && hold_of(words, 0x017) == 4,
          "0x017 is 0x1C7's own, with its own hold");
    check(same_entry(words, list, HOLD + 4, target, HOLD + 4) && same_entry(words, list, HOLD + 5, target, HOLD + 5),
          "hold entries 4 and 5 are 0x1C7's own");
    check(origin_is(0x011, 0, 0, 0) && origin_is(0x017, 0, 0, 0), "the other entries are 0x1C7's own");
    check(move_set_from(S0, 0x012, NULL) == SOURCE && move_set_count(S0) == 1,
          "the set has one change, 0x012 from 0x12B");

    check(move_set_put(S0, 0x017, SOURCE, 0x017) == NULL, "0x017 can be given 0x12B's move as well");
    load(words, list);
    check(hold_of(words, 0x012) == 4 && hold_of(words, 0x017) == 4, "0x012 and 0x017 lead into one copy of hold 4");
    check(hold_of(words, 0x013) == 3, "0x013's hold goes into entry 3, freed by 0x017");
    check(same_entry(words, list, HOLD + 4, source, HOLD + 4) && same_entry(words, list, HOLD + 3, source, HOLD + 5),
          "hold entries 4 and 3 are 0x12B's holds 4 and 5");
    check(same_entry(words, list, HOLD + 10, target, HOLD + 10), "hold entry 10 is 0x1C7's own again");

    check(move_set_put(S0, 0x012, 0, 0x012) == NULL, "0x012 can have its own move back");
    load(words, list);
    check(same_entry(words, list, 0x012, target, 0x012) && hold_of(words, 0x012) == 3, "0x012 is 0x1C7's own again");
    check(hold_of(words, 0x017) == 4 && same_entry(words, list, HOLD + 4, source, HOLD + 4),
          "0x017 still leads into 0x12B's hold 4");
    check(move_set_put(S0, 0x017, 0, 0x017) == NULL && move_set_count(S0) == 0, "0x017 can have its own move back");
    load(words, list);
    check(same_as(words, list, target), "with every move put back, 0x1C7's tables load as they are");

    check(move_set_put(S0, 0x021, COMBO, 0x021) != NULL, "a combo profile's strong B grapple is refused");
    check(move_set_put(S0, 0x026, MANAGER, 0x026) != NULL, "a manager's move is refused");
    check(move_set_put(S0, 0x0BB, SOURCE, 0x0BB) != NULL, "an entry with no move is refused");
    check(move_set_put(S0, 0x013, SOURCE, 0x013) != NULL, "a reversal on its own is refused");
    check(move_set_put(S0, 0x030, SOURCE, 0x030) != NULL, "a combo's entry is refused");
    check(move_set_put(S0, HOLD + 2, SOURCE, HOLD + 2) != NULL, "a hold on its own is refused");
    check(move_set_put(S0, 0x012, TARGET, 0x012) != NULL, "0x1C7's own move as a source is refused");
    check(move_set_put(S0, 0x012, 0x12C, 0x012) != NULL, "a number that is no profile is refused");
    check(move_set_count(S0) == 0, "a refused move changes nothing");
    check(move_set_put(S0, 0x003, COMBO, 0x003) == NULL && move_set_put(S0, 0x003, 0, 0x003) == NULL,
          "a combo profile's other grapples can be given");

    /* Another entry's move, of the same kind and shape. */
    {
        static int16_t uneven[ENTRIES];
        uint16_t group[16];
        uint16_t from = 0;
        int lead = -1, entry = -1;

        check(move_set_fits(0x003, 0x012) && move_set_fits(0x02B, 0x003) && move_set_fits(0x047, 0x04F),
              "a front grapple takes any front grapple's move with reversals, a catch any catch's");
        check(move_set_fits(0x000, 0x002) && !move_set_fits(0x000, 0x003) && !move_set_fits(0x003, 0x000),
              "a weak A front grapple takes only a weak A front grapple's move, and gives the others none");
        check(move_set_fits(0x03A, 0x03A) && !move_set_fits(0x03A, 0x041) && !move_set_fits(0x03A, 0x012) &&
                  !move_set_fits(0x012, 0x03A) && !move_set_fits(0x06E, 0x069) && !move_set_fits(0x057, 0x053),
              "a special takes only the same special's move, and gives the others none");
        check(!move_set_fits(0x0C4, 0x0C6) && !move_set_fits(0x003, 0x05A) && !move_set_fits(0x012, 0x013) &&
                  !move_set_fits(0x013, 0x012),
              "no move of another place, or of an entry that is no move's own");
        check(move_set_group(0x012, group, 16) == 9 && group[0] == 0x012 && group[1] == 0x003 && group[8] == 0x02B,
              "0x012's group: itself first, then the other eight front grapples with reversals");
        check(move_set_group(0x03A, group, 16) == 1 && group[0] == 0x03A, "a special's group is itself alone");
        check(move_set_group(0x013, group, 16) == 0, "a reversal has no group");
        memcpy(uneven, g_first, sizeof uneven);
        uneven[0x0DC]++; /* 0x0DB has three animations, 0x0DC one */
        move_set_start(uneven);
        check(!move_set_fits(0x0DA, 0x0DB) && move_set_fits(0x0D1, 0x0D8),
              "two entries of a group with animations in different numbers do not trade");
        move_set_start(g_first);
        check(move_set_fits(0x0DA, 0x0DB), "with the same numbers they do");

        check(move_set_check(S0, 0x003, SOURCE, 0x012) == NULL, "0x12B's 0x012 is offered for 0x003");
        check(move_set_check(S0, 0x003, COMBO, 0x021) != NULL && move_set_check(S0, 0x021, COMBO, 0x012) == NULL,
              "a combo profile's strong B grapple is offered for no entry, its strong A grapple for a strong B one");
        check(move_set_check(S0, 0x000, SOURCE, 0x003) != NULL && move_set_check(S0, 0x03A, SOURCE, 0x012) != NULL,
              "a B grapple is not offered for a weak A grapple, nor a grapple for a special");
        check(move_set_put(S0, 0x000, SOURCE, 0x003) != NULL && move_set_put(S0, 0x03A, SOURCE, 0x012) != NULL &&
                  move_set_count(S0) == 0,
              "they are refused and change nothing");

        check(move_set_put(S0, 0x003, SOURCE, 0x012) == NULL, "0x003 can be given 0x12B's 0x012");
        load(words, list);
        for (e = 0; e <= 4; e++) {
            check(same_entry(words, list, 0x003 + e, source, 0x012 + e), "0x003 to 0x007 are 0x12B's 0x012 to 0x016");
            check(origin_is(0x003 + e, SOURCE, 0x012 + e, 0x003), "0x003 to 0x007 say where they come from");
        }
        check(hold_of(words, 0x003) == 0 && same_entry(words, list, HOLD, source, HOLD + 4),
              "0x003 leads into hold entry 0, which 0x1C7's 0x003 alone used, now 0x12B's hold 4");
        check(hold_of(words, 0x004) == 10 && same_entry(words, list, HOLD + 10, source, HOLD + 5),
              "0x004 leads into hold entry 10, 0x12B's hold 5");
        check(same_entry(words, list, 0x012, target, 0x012) && hold_of(words, 0x012) == 3 &&
                  same_entry(words, list, HOLD + 3, target, HOLD + 3),
              "0x012 is 0x1C7's own, with its own hold");
        check(move_set_from(S0, 0x003, &entry) == SOURCE && entry == 0x012,
              "the set says 0x003 comes from 0x12B's 0x012");
        move_set_get(S0, 0, &lead, &from, &entry);
        check(lead == 0x003 && from == SOURCE && entry == 0x012, "and so does its change");
        check(move_set_from(S0, 0x017, &entry) == 0 && entry == 0x017, "an entry not changed is its own");
        check(move_set_put(S0, 0x003, 0, 0) == NULL && move_set_count(S0) == 0, "0x003 can have its own move back");
        load(words, list);
        check(same_as(words, list, target), "and 0x1C7's tables load as they are");
    }

    /* No hold entry left: every hold entry of 0x1C7 is filled, and its hold 0 is used by 0x008 as well as 0x003. */
    for (h = 0; h < HOLDS; h++) {
        fill(target, HOLD + h, -1);
    }
    fill(target, 0x008, 0);
    check(move_set_put(S0, 0x003, SOURCE2, 0x003) != NULL && move_set_count(S0) == 0,
          "a move whose hold finds no free hold entry is refused");
    fill(target, 0x008, -1);
    check(move_set_put(S0, 0x003, SOURCE2, 0x003) == NULL, "with 0x003 alone using hold 0, its hold goes there");
    load(words, list);
    check(hold_of(words, 0x003) == 0 && same_entry(words, list, HOLD, &g_fakes[4], HOLD), "hold entry 0 is 0x134's");
    move_set_clear(S0);

    /* A set read from a file: what cannot be given is left out. */
    move_set_add(S0, 0x021, COMBO, 0x021);
    move_set_add(S0, 0x093, SOURCE, 0x093);
    move_set_add(S0, 0x000, SOURCE, 0x003);
    move_set_add(S0, 0x094, SOURCE, 0x093);
    load(words, list);
    check(move_set_count(S0) == 4, "the four changes read from the file are kept in the set");
    check(move_set_problem(S0, 0x021) != NULL && origin_is(0x021, 0, 0, 0), "the combo's grapple is left out");
    check(move_set_problem(S0, 0x000) != NULL && origin_is(0x000, 0, 0, 0), "a B grapple for a weak A one is left out");
    check(move_set_problem(S0, 0x093) == NULL && same_entry(words, list, 0x093, source, 0x093) &&
              origin_is(0x093, SOURCE, 0x093, 0x093),
          "the strike is given");
    check(move_set_problem(S0, 0x094) == NULL && same_entry(words, list, 0x094, source, 0x093) &&
              origin_is(0x094, SOURCE, 0x093, 0x094),
          "the same strike is given to the strike with a direction");
    move_set_clear(S0);
    load(words, list);
    check(same_as(words, list, target), "after clearing, 0x1C7's tables load as they are");

    /* The five profiles, the on/off, and the Move Viewer's own loads. */
    check(move_set_profile(1) == 0x152 && move_set_owner(1) == 0x806 && move_set_slot_of_profile(0x206) == 4 &&
              move_set_slot_of_owner(0x903) == 3 && move_set_slot_of_owner(0x001) < 0 && move_set_profile(5) == 0,
          "the five profiles and their owners");
    check(move_set_base(S0) == TARGET && move_set_in_use(S0) && move_set_base(S2) == TARGET && move_set_in_use(S2),
          "every profile starts from 0x1C7's, and is in use");
    check(move_set_put(S0, 0x093, SOURCE, 0x093) == NULL, "0x093 is given 0x12B's strike");
    move_set_enable(0);
    check(!move_set_in_use(S0), "off, no edited profile is in use");
    load(words, list);
    check(same_as(words, list, target), "off, the game gets 0x1C7's own tables");
    port_res_quiet(1);
    load(words, list);
    port_res_quiet(0);
    check(same_entry(words, list, 0x093, source, 0x093), "the Move Viewer's own load gets the edited one while off");
    move_set_enable(1);
    load(words, list);
    check(same_entry(words, list, 0x093, source, 0x093), "on, the game gets it");
    move_set_clear(S0);

    /* Another entry's move of the profile it starts from. */
    check(move_set_put(S0, 0x003, TARGET, 0x012) == NULL, "0x003 can be given 0x1C7's own 0x012");
    load(words, list);
    check(same_entry(words, list, 0x003, target, 0x012) && hold_of(words, 0x003) == 0 &&
              same_entry(words, list, HOLD, target, HOLD + 3),
          "0x003 is a copy of 0x012, with a copy of 0x012's hold in hold entry 0, which 0x003 alone used");
    check(same_entry(words, list, 0x012, target, 0x012) && hold_of(words, 0x012) == 3, "0x012 is as it was");
    move_set_clear(S0);

    /* A manager's profile, which starts from 0x1C7's or another wrestler's. */
    {
        MoveSetOrigin o;
        uint64_t bits = 1;

        load_profile(MANAGER, &bits, words, list);
        check(bits == 0 && same_as(words, list, target), "at first it loads as 0x1C7: a wrestler's values, in the ring");
        check(!move_set_edited(S2) && !move_set_offered(S2), "unchanged, it is not offered to Extra Characters");
        move_set_set_base(S2, 0);
        check(!move_set_ready(S2) && !move_set_in_use(S2) && move_set_put(S2, 0x012, SOURCE, 0x012) != NULL &&
                  move_set_count(S2) == 0,
              "with none to start from, it is not set up and takes no move");
        load_profile(MANAGER, &bits, words, list);
        check(bits == 0x20000000000ull && same_as(words, list, &g_fakes[3]), "and it loads as the game's");
        check(move_set_base_check(MANAGER) != NULL && move_set_base_check(SOURCE2) == NULL &&
                  move_set_base_check(0x12C) != NULL,
              "only a wrestler's profile can be the one it starts from");
        move_set_set_base(S2, SOURCE2);
        move_set_set_name(S2, "Big Man");
        check(move_set_ready(S2) && move_set_in_use(S2) && strcmp(move_set_name(S2), "Big Man") == 0 &&
                  move_set_offered(S2),
              "with 0x134 to start from, it is set up, in use and offered, with its name");
        load_profile(MANAGER, &bits, words, list);
        check(bits == 0 && same_as(words, list, &g_fakes[4]), "it loads as 0x134: its values, table and list");
        check(move_set_put(S2, 0x012, SOURCE, 0x012) == NULL, "it can be given 0x12B's 0x012");
        load_profile(MANAGER, &bits, words, list);
        check(same_entry(words, list, 0x012, source, 0x012) && same_entry(words, list, 0x017, &g_fakes[4], 0x017),
              "its 0x012 is 0x12B's, its 0x017 0x134's");
        check(move_set_origin(S2, 0x012, &o) && o.from == SOURCE && o.entry == 0x012 && !move_set_origin(S0, 0x012, &o),
              "it says where 0x012 comes from, and 0x1C7 has no change");
        load(words, list);
        check(same_as(words, list, target), "0x1C7 loads as it is");
        move_set_set_base(S2, MANAGER);
        check(move_set_base_problem(S2) != NULL && !move_set_in_use(S2),
              "a manager's profile to start from is refused when it is built");
        load_profile(MANAGER, &bits, words, list);
        check(bits == 0x20000000000ull && same_as(words, list, &g_fakes[3]), "and it then loads as the game's");
        move_set_set_base(S2, COMBO);
        check(move_set_check(S2, 0x021, SOURCE, 0x021) != NULL && move_set_put(S2, 0x021, SOURCE, 0x021) != NULL &&
                  move_set_problem(S2, 0x012) == NULL,
              "starting from a combo profile, its strong B grapples take no move, the others do");
        load_profile(MANAGER, &bits, words, list);
        check(bits == 0x1 && same_entry(words, list, 0x012, source, 0x012), "it loads as 0x158, with 0x012 given");
        move_set_enable(0);
        load_profile(MANAGER, &bits, words, list);
        check(bits == 0x20000000000ull && !move_set_in_use(S2) && !move_set_offered(S2) && move_set_edited(S2),
              "off, the manager's own, and not offered though it is changed");
        move_set_enable(1);
        move_set_set_base(S2, MOVE_SET_DEFAULT_BASE);
        move_set_clear(S2);
        load_profile(MANAGER, &bits, words, list);
        move_set_set_name(S2, "");
        check(bits == 0 && same_as(words, list, target) && move_set_count(S2) == 0 && !move_set_edited(S2),
              "back to 0x1C7's, as at first, and unchanged");
    }

    move_set_reader(read_none);
    check(!move_set_readable() && move_set_put(S0, 0x012, SOURCE, 0x012) != NULL && move_set_count(S0) == 0,
          "with nothing to read, no move can be given");

    printf("%s\n", g_failures == 0 ? "move set: all checks passed" : "move set: some checks failed");
    return g_failures == 0 ? 0 : 1;
}
