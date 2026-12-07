/* The championship's Extended pool and opponent shuffle fix (src/championship_draw.h). This file is compiled with the
 * game's settings and headers (common.h), like src/extra_characters.c, because it reads and changes the game's own
 * records on PC, and calls its func_800B0524:
 * - D_8003A484, the five title cups (common.h's Nw2Cup): 0 U.S., 1 Cruiserweight, 2 Tag Team, 3 World, 4 TV. The
 *   U.S., World and TV cups' list is who is left out of their contenders, the Cruiserweight's its 14 contenders and the
 *   Tag Team's its 18 teams (two numbers each), as wrestler numbers ending with 0.
 * - D_8003A4F8, the name tables: tables 0 to 8 are the select screen's nine pages (the groups), 7 EWF and 8 DAW.
 * - D_8007EF30 + 0x30, the cup of the run being set up, as a handle (port.h, PTR_TO_SLOT); + 0xC90, the drawn
 *   opponents: 8 wrestlers, or 8 teams of two (two u16 each), each a character id with its costume in bits 12 and 13.
 * It answers port_extra_number, which the game's func_800B0774 asks after the numbers 1 to 63, and
 * championship_draw_done, which the port's port_championship_matches calls when func_800B0774 has drawn a run's
 * opponents (src/game_sdk.c). */
#include <string.h> /* system headers come before common.h, whose port.h renames some C library functions */
#include <time.h>

#include "common.h"

#include "championship_draw.h"
#include "extra_characters.h"

extern Nw2IdSubTable D_8003A4F8[];
extern Nw2Cup D_8003A484[];
extern u8 D_8007EF30[];
u16 func_8002B528(s32 number); /* the character id with a wrestler number */
s32 func_8002B710(s32 id);     /* a character's place in the list of the seven the game unlocks, from 1; 0 for none */
s32 func_800B0EC4(s32 id);     /* nonzero when the character can be drawn: unlocked, or never locked */
s32 func_800B0524(s32 id);     /* nonzero when the run being set up can draw the character (the header) */

#define CUPS 5
#define EWF 7
#define DAW 8
#define PAGES 9
#define FIRST_EXTRA_NUMBER 64     /* the numbers of the characters in the places: 64 to 88 */
#define LIST_ROOM 64              /* a copy of a list: the game's hold 39 numbers at most, then the 0; the Tag Team's
                                   * 36 and the added teams' 16 */
#define MOST (12 + 7 + EXTRA_PLACES) /* added contenders at most: EWF and DAW, the seven, the places */
#define PICK_FRAMES 60            /* a pick's life while the menus run */
#define OPPONENTS 0xC90           /* D_8007EF30's drawn opponents (above) */
#define AKI_MAN 0x601             /* AKI man's character id; the game names him THQ man in his costumes 1 and 3 */
#define THQ_MAN_COSTUME 1

/* The teams the Extended pool adds to the Tag Team title (the user, 2026-12-07), as wrestler numbers: EWF's, then
 * DAW's. THQ man is AKI man (52) in his second costume, which the port puts on him when he is drawn
 * (championship_draw_done). */
static const u8 kTeams[][2] = {
    { 52, 52 }, /* AKI man & THQ man */
    { 54, 55 }, /* Executioner & Dr. Frank */
    { 56, 57 }, /* Jekel & Maya Inca Boy */
    { 53, 54 }, /* Shogun & Executioner */
    { 53, 55 }, /* Shogun & Dr. Frank */
    { 58, 63 }, /* Hawk Hana & Han Zo Mon */
    { 60, 61 }, /* Dake Ken & Brickowski */
    { 59, 62 }, /* Kim Chee & Ming Chee */
};
#define TEAMS ((int)(sizeof kTeams / sizeof kTeams[0]))

static int g_on;                               /* the Extended pool */
static int g_fix;                              /* the opponent shuffle fix */
static int g_touched;                          /* a title has the port's copy of its list */
static int g_redraw = 1;                       /* pick again at the next frame */
static int g_frames;                           /* frames since the last pick */
static u8 *g_own[CUPS];                        /* each title's own list, kept when the port first swaps it */
static u8 g_list[CUPS][LIST_ROOM];             /* the port's copy: the title's own list less the picked */
static s32 g_extras[CUPS][EXTRA_PLACES + 1];   /* the picked characters in the places, by number, ending with 0 */
static uint32_t g_random;

/* The kinds of title, by their cup's flags: the U.S., World and TV titles' list is who is left out; the
 * Cruiserweight's (flag 0x2000) its contenders; the Tag Team's (0x20) its teams. */
enum { LEAVE_OUT, CRUISERWEIGHT, TAG_TEAM };

static int kind_of(int cup) {
    u16 flags = D_8003A484[cup].flags;

    return (flags & 0x20) != 0 ? TAG_TEAM : (flags & 0x2000) != 0 ? CRUISERWEIGHT : LEAVE_OUT;
}

/* The title of the run being set up, 0 to 4; -1 for none. */
static int current_cup(void) {
    u32 handle;
    const Nw2Cup *cup;
    int k;

    memcpy(&handle, D_8007EF30 + 0x30, sizeof handle);
    cup = (const Nw2Cup *)SLOT_TO_PTR(handle);
    k = cup != NULL ? (int)(cup - D_8003A484) : -1;
    return k >= 0 && k < CUPS ? k : -1;
}

static int loaded(void) {
    return D_8003A4F8[0].entries != NULL && D_8003A484[0].list != NULL;
}

/* The port's own random numbers (xorshift), so the game's (guRandom) go on as without the port. */
static uint32_t next_random(void) {
    if (g_random == 0) {
        g_random = (uint32_t)time(NULL) | 1u;
    }
    g_random ^= g_random << 13;
    g_random ^= g_random >> 17;
    g_random ^= g_random << 5;
    return g_random;
}

/* The page (group) of one of the game's own wrestlers, 0 to 8; -1 for none (a character in the port's places too). */
static int page_of(int id) {
    int k, j;

    if (extra_candidate_kind((uint16_t)id) >= 0) {
        return -1;
    }
    for (k = 0; k < PAGES; k++) {
        for (j = 0; j < D_8003A4F8[k].count; j++) {
            if (((const Nw2NameEntry *)D_8003A4F8[k].entries[j])->id == id) {
                return k;
            }
        }
    }
    return -1;
}

static int on_list(const u8 *list, int number) {
    for (; *list != 0; list++) {
        if (*list == number) {
            return 1;
        }
    }
    return 0;
}

/* Counts one of a title's own contenders (or teams) of page `page` into *n, and its page into *groups when new. */
static void count_own(int page, int *n, int *groups, int *seen) {
    (*n)++;
    if (!(*seen & (1 << page))) {
        *seen |= 1 << page;
        (*groups)++;
    }
}

/* How many of m added contenders a title gets each run: as many as an average group of its n own contenders, which
 * come from `groups` pages. */
static int share_of(int n, int groups, int m) {
    int share = groups > 0 ? (n + groups / 2) / groups : 1;

    return share < m ? share : m;
}

/* Puts `count` of the m items, at random, first. */
static void shuffle(int *items, int m, int count) {
    int i, j, t;

    for (i = 0; i < count && i < m - 1; i++) {
        j = i + (int)(next_random() % (uint32_t)(m - i));
        t = items[i];
        items[i] = items[j];
        items[j] = t;
    }
}

/* The U.S., World or TV title's pick: the added contenders are the EWF and DAW wrestlers and the unlocked of the seven
 * that its list leaves out, then the characters in the places that wrestle in the ring. Its list loses the picked
 * game wrestlers; the picked characters of the places go to port_extra_number. */
static void pick_leave_out(int cup) {
    const u8 *own = g_own[cup];
    int numbers[MOST];
    int m = 0;      /* added contenders */
    int n = 0;      /* the title's own contenders */
    int groups = 0; /* the pages they come from */
    int seen = 0;
    int share, number, id, page, i, out, extras;

    for (number = 1; number < FIRST_EXTRA_NUMBER; number++) {
        id = func_8002B528(number);
        page = page_of(id);
        if (page < 0 || func_800B0EC4(id) == 0) {
            continue;
        }
        if (!on_list(own, number)) {
            count_own(page, &n, &groups, &seen);
        } else if ((page == EWF || page == DAW || func_8002B710(id) != 0) && m < MOST) {
            numbers[m++] = number;
        }
    }
    for (i = 0; (number = extra_ring_number(i)) != 0 && m < MOST; i++) {
        numbers[m++] = number;
    }
    share = share_of(n, groups, m);
    shuffle(numbers, m, share);
    out = 0;
    for (; *own != 0 && out < LIST_ROOM - 1; own++) {
        for (i = 0; i < share && numbers[i] != *own; i++) {
        }
        if (i == share) {
            g_list[cup][out++] = *own;
        }
    }
    g_list[cup][out] = 0;
    extras = 0;
    for (i = 0; i < share; i++) {
        if (numbers[i] >= FIRST_EXTRA_NUMBER) {
            g_extras[cup][extras++] = numbers[i];
        }
    }
    g_extras[cup][extras] = 0;
}

/* The Cruiserweight title's pick: the added contenders are the EWF and DAW wrestlers. Its list of contenders gains
 * the picked. */
static void pick_cruiserweight(int cup) {
    const u8 *own = g_own[cup];
    int numbers[12];
    int m = 0, n = 0, groups = 0, seen = 0;
    int share, number, id, page, i, out;

    for (out = 0; own[out] != 0 && out < LIST_ROOM - 1; out++) {
        g_list[cup][out] = own[out];
        id = func_8002B528(own[out]);
        page = page_of(id);
        if (page >= 0 && func_800B0EC4(id) != 0) {
            count_own(page, &n, &groups, &seen);
        }
    }
    for (number = 1; number < FIRST_EXTRA_NUMBER; number++) {
        id = func_8002B528(number);
        page = page_of(id);
        if ((page == EWF || page == DAW) && func_800B0EC4(id) != 0 && !on_list(own, number) && m < 12) {
            numbers[m++] = number;
        }
    }
    share = share_of(n, groups, m);
    shuffle(numbers, m, share);
    for (i = 0; i < share && out < LIST_ROOM - 1; i++) {
        g_list[cup][out++] = (u8)numbers[i];
    }
    g_list[cup][out] = 0;
}

static int team_shares(int a, int b) {
    return kTeams[a][0] == kTeams[b][0] || kTeams[a][0] == kTeams[b][1] || kTeams[a][1] == kTeams[b][0] ||
           kTeams[a][1] == kTeams[b][1];
}

/* The Tag Team title's pick: the added teams are kTeams; a team's group is its first wrestler's page. Its list of
 * teams gains the picked, no two of which share a wrestler, so a run never meets one twice. */
static void pick_tag_team(int cup) {
    const u8 *own = g_own[cup];
    int teams[TEAMS];
    int picked[TEAMS];
    int n = 0, groups = 0, seen = 0, count = 0;
    int share, page, i, j, out;

    for (out = 0; own[out] != 0 && own[out + 1] != 0 && out < LIST_ROOM - 2; out += 2) {
        int a = func_8002B528(own[out]);
        int b = func_8002B528(own[out + 1]);

        g_list[cup][out] = own[out];
        g_list[cup][out + 1] = own[out + 1];
        page = page_of(a);
        if (page >= 0 && func_800B0EC4(a) != 0 && func_800B0EC4(b) != 0) {
            count_own(page, &n, &groups, &seen);
        }
    }
    for (i = 0; i < TEAMS; i++) {
        teams[i] = i;
    }
    share = share_of(n, groups, TEAMS);
    shuffle(teams, TEAMS, TEAMS);
    for (i = 0; i < TEAMS && count < share; i++) {
        for (j = 0; j < count && !team_shares(teams[i], picked[j]); j++) {
        }
        if (j == count) {
            picked[count++] = teams[i];
        }
    }
    for (i = 0; i < count && out < LIST_ROOM - 2; i++) {
        g_list[cup][out++] = kTeams[picked[i]][0];
        g_list[cup][out++] = kTeams[picked[i]][1];
    }
    g_list[cup][out] = 0;
}

static void pick(void) {
    int cup;

    for (cup = 0; cup < CUPS; cup++) {
        if (g_own[cup] == NULL) {
            g_own[cup] = D_8003A484[cup].list;
        }
        g_extras[cup][0] = 0;
        if (g_on) {
            switch (kind_of(cup)) {
            case LEAVE_OUT:
                pick_leave_out(cup);
                break;
            case CRUISERWEIGHT:
                pick_cruiserweight(cup);
                break;
            default:
                pick_tag_team(cup);
                break;
            }
            D_8003A484[cup].list = g_list[cup];
        } else {
            D_8003A484[cup].list = g_own[cup];
        }
    }
    g_touched = g_on;
}

/* What the game drew a run's opponents from, as func_800B0774 makes it, into `pool`: wrestlers, or teams of two
 * (`size` 2). Asked when the draw is done, so func_800B0524 sees what the game's draw saw: the run's cup, the player,
 * the holder. Returns the number of wrestlers or teams. */
static int draw_pool(int cup, u16 *pool, int room, int *size) {
    const u8 *list = D_8003A484[cup].list;
    int n = 0;
    int number, i;
    u16 a, b;

    *size = 1;
    switch (kind_of(cup)) {
    case LEAVE_OUT:
        for (number = 1; number < FIRST_EXTRA_NUMBER && n < room; number++) {
            a = func_8002B528(number);
            if (func_800B0524(a) != 0) {
                pool[n++] = a;
            }
        }
        for (i = 0; (number = port_extra_number(i)) != 0 && n < room; i++) {
            a = func_8002B528(number);
            if (func_800B0524(a) != 0) {
                pool[n++] = a;
            }
        }
        break;
    case CRUISERWEIGHT:
        for (; *list != 0 && n < room; list++) {
            a = func_8002B528(*list);
            if (func_800B0524(a) != 0) {
                pool[n++] = a;
            }
        }
        break;
    default:
        *size = 2;
        for (; list[0] != 0 && 2 * n + 1 < room; list += 2) {
            a = func_8002B528(list[0]);
            b = func_8002B528(list[1]);
            if (func_800B0524(a) != 0 && func_800B0524(b) != 0) {
                pool[2 * n] = a;
                pool[2 * n + 1] = b;
                n++;
            }
        }
        break;
    }
    return n;
}

/* The shuffle fix, which the Extended pool has too: draws the run's 8 opponents (or teams) again, at random from what
 * the game drew from. With fewer than 8 to draw from, the game's draw stays, as the game's own. */
static void draw_again(int cup) {
    u16 pool[128];
    u16 t;
    int size, n, i, j, k;

    n = draw_pool(cup, pool, (int)(sizeof pool / sizeof pool[0]), &size);
    if (n < 8) {
        return;
    }
    for (i = 0; i < 8; i++) {
        j = i + (int)(next_random() % (uint32_t)(n - i));
        for (k = 0; k < size; k++) {
            t = pool[i * size + k];
            pool[i * size + k] = pool[j * size + k];
            pool[j * size + k] = t;
        }
    }
    memcpy(D_8007EF30 + OPPONENTS, pool, 8 * (size_t)size * sizeof pool[0]);
}

void championship_draw_set_extended_pool(int on) {
    g_on = on != 0;
    g_redraw = 1;
}

void championship_draw_set_shuffle_fix(int on) {
    g_fix = on != 0;
}

void championship_draw_frame(void) {
    if (!loaded() || (!g_on && !g_touched)) {
        return;
    }
    if (g_redraw || ++g_frames >= PICK_FRAMES) {
        pick();
        g_redraw = 0;
        g_frames = 0;
    }
}

/* Whether a picked character is still in a place and wrestles in the ring. */
static int still_in_ring(int number) {
    int i, n;

    for (i = 0; (n = extra_ring_number(i)) != 0; i++) {
        if (n == number) {
            return 1;
        }
    }
    return 0;
}

void championship_draw_done(void) {
    u16 opponents[16];
    int cup = current_cup();
    int i;

    if (cup < 0) {
        return;
    }
    if (g_fix || g_on) {
        draw_again(cup);
    }
    if (!g_on) {
        return;
    }
    g_redraw = 1;
    if (kind_of(cup) != TAG_TEAM) {
        return;
    }
    memcpy(opponents, D_8007EF30 + OPPONENTS, sizeof opponents);
    for (i = 0; i < 16; i += 2) {
        if (opponents[i] == AKI_MAN && opponents[i + 1] == AKI_MAN) {
            opponents[i + 1] = AKI_MAN | THQ_MAN_COSTUME << 12;
        }
    }
    memcpy(D_8007EF30 + OPPONENTS, opponents, sizeof opponents);
}

/* ---- The function the game's code calls (port.h) ---- */

/* func_800B0774 asks it for each number after the numbers 1 to 63, for a U.S., World or TV title run: the picked
 * characters in the places, then 0. */
s32 port_extra_number(s32 i) {
    int k = current_cup();
    int e;
    int n = 0;

    if (!g_on || k < 0 || kind_of(k) != LEAVE_OUT) {
        return 0;
    }
    for (e = 0; g_extras[k][e] != 0; e++) {
        if (still_in_ring(g_extras[k][e]) && n++ == i) {
            return g_extras[k][e];
        }
    }
    return 0;
}
