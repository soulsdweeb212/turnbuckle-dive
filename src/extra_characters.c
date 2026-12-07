/* Extra Characters (src/extra_characters.h): the work in the game's tables. This file is compiled with the game's
 * settings and headers (common.h), because it reads and changes the game's own records on PC:
 * - D_8003A4F8, the 13 name tables: tables 0 to 8 are the select screen's nine pages, 9 the managers, 10 the valets.
 *   Each holds the addresses of its name entries (common.h's Nw2NameEntry) and their count. D_8003A4FC is the same
 *   tables in the N64's layout, and four game functions read the counts there (findIdSubTableIndex,
 *   findIdSubTableEntryIndex, func_8002B7E0, func_800AEB68), so a count is changed in both.
 * - D_8003A594, the costume memory: four costume records for each wrestler number (0x2A bytes: the long name, the
 *   short name, then five appearance bytes from +0x24).
 * - D_8007EF30 + 0x14E, the title holders and challengers.
 * - D_80032B44, the head lists: for each bank of characters, the address of each character's list of head records,
 *   which ends with NULL (docs/CHARACTERS.md, "The heads").
 * It also answers the functions the game's code calls on PC (the decompilation's port.h, "Extra Characters").
 *
 * How a character gets a place:
 * 1. It gets a name entry of the port's (g_entries): for a manager or valet a copy of its own (tables 9 and 10 keep
 *    theirs), with its own number; for 0x20A or a wrestler with no name a new one, with a number from 77 up. The
 *    entry holds the window's name, height and weight.
 * 2. The page's table points at a list of the port's (g_lists): the page's own entries, then the extra ones in place
 *    order, and its count grows by as many. Every game function that goes through the page sees them: the select
 *    screen, the battle royal's line-up. A search by character id goes through the tables in order, so it finds a
 *    manager's entry on its page before its own in table 9: the manager counts as a member of that group.
 * 3. Its costume records are built again from the entry (buildWrestlerNameRecord), as func_8002BAB8 builds them all,
 *    and the costumes the game's Costume Change menu left it are put back, as the game's load puts a wrestler's back
 *    from the save (func_800BA4B4). The save has room for the first 64 numbers only, so the port keeps these costumes
 *    in the window's file (port_extra_costumes_changed).
 * 4. With "Head Model", its entry in the head lists holds the other character's list in place of its own, so every game
 *    function that looks its heads up finds that one: buildPlayerBodyParts (the shapes), func_8000C1B8 (the pictures
 *    and palettes), func_8000C91C, func_8000CFD4 and func_8000BB40 (the head's skin tone, which func_8000B884 gives the
 *    body's bare skin) and func_8000B41C (how many heads the Costume Change menu offers). The lists themselves are not
 *    changed: characters share them (Sting's serves 0x006, Jackreen and Sister Sherri too).
 * With the setting off, each page points at the game's own list again, with its own count, and each character at its
 * own heads. */
#include <stdio.h>
#include <string.h> /* system headers come before common.h, whose port.h renames some C library functions */

#include "common.h"

#include "extra_characters.h"
#include "move_set.h"

/* The game's tables (above). Each game file declares them with a view of its own; these follow common.h. */
extern Nw2IdSubTable D_8003A4F8[];
extern u16 D_8003A4FC[][4];
extern Nw2NameEntry D_8003A59C;
extern u8 *D_8003A594;
extern Nw2Cup D_8003A484[];
extern u8 D_8007EF30[];
extern void ***D_80032B44[]; /* bank -> each character's list of head records (func_8000C91C declares it so) */
extern u16 D_8006A2A4[];     /* the character in each player slot */
extern s16 D_8007DFB0[];     /* the head each slot wears: its place in the character's list */
/* The game's functions this file calls, with the types of their PC definitions. */
void buildWrestlerNameRecord(s32 id, s32 variant, u8 *out);
u16 func_8002B528(s32 number);

#define PAGE_TABLES 9 /* tables 0 to 8: the select pages */
#define MANAGERS 9    /* the managers' table; the valets' is the next */
#define VALETS 10
#define PAGE_ROOM 9   /* a page shows nine wrestlers at most (fillSelectPagePlaces) */
#define RECORD 0x2A   /* a costume record */
#define SHORT_AT 0x19 /* where its short name starts */
#define LOOKS 0x24    /* where its five appearance bytes start */
#define LONG_ROOM 24  /* buildWrestlerNameRecord's room for the long name: 0x18 bytes, then its end */
#define SHORT_ROOM 10 /* and for the short name: 0x19 to 0x22, then its end at 0x23 */
#define SIZE_ROOM 8   /* a height or weight: the game's are 7 at most */
#define STING 0x001
#define SLOTS 4 /* the player slots that wear a 3D model (func_8000C91C sets up four) */

/* The characters that can have a place, in the menu's order. The managers' and valets' numbers are their own entries'
 * (64 to 71, 72 to 76); a character with no entry gets the numbers that follow: 0x20A 77, the eleven with Sting's
 * profile 78 to 88. */
static const u16 kCandidates[EXTRA_CANDIDATES] = {
    0x20A,                                                                       /* index 0 */
    0x801, 0x802, 0x803, 0x804, 0x805, 0x806, 0x807, 0x808,                      /* 1 to 8: managers */
    0x901, 0x902, 0x903, 0x904, 0x905,                                           /* 9 to 13: valets */
    0x006, 0x102, 0x103, 0x104, 0x109, 0x10A, 0x10C, 0x20B, 0x30A, 0x402, 0x906, /* 14 to 24: Sting's profile */
};
#define FIRST_MANAGER 1
#define FIRST_VALET 9
#define FIRST_STING_PROFILE 14

/* The stand-ins: characters whose name entry in the game's data names someone they do not show (docs/CHARACTERS.md).
 * The window marks their names and says who each one is (the user, 2026-12-05). The truck driver of the intro is
 * named Woman there, so the port names it Trucker; the others keep the game's names, marked. */
static const struct {
    u16 id;
    const char *name; /* the port's name for it, as a name text, or NULL to keep the game's */
    const char *game; /* for one the port renames, the game's name text, which a file saved before 0.2.1 holds */
    const char *who;  /* what it is */
} kStandIns[] = {
    { 0x806, NULL, NULL, "wears Vincent's head" },
    { 0x807, NULL, NULL, "wears Vincent's head" },
    { 0x903, NULL, NULL, "is the intro's Sting, in white face paint and a trench coat, with a bat" },
    { 0x904, NULL, NULL, "is Sting: his heads, his profile, moves and animations" },
    { 0x905, "<Trucker>", "<Woman>", "is the truck driver of the intro" },
};

static int stand_in_index(int id) {
    int i;

    for (i = 0; i < (int)(sizeof kStandIns / sizeof kStandIns[0]); i++) {
        if (kStandIns[i].id == id) {
            return i;
        }
    }
    return -1;
}

/* The table (select page - 1) of each place, and the three tables in place order: nWo Red, EWF, DAW. */
static const u8 kPlaceTable[EXTRA_PLACES] = { 1, 1, 1, 1, 7, 7, 7, 8, 8, 8 };
static const u8 kTables[3] = { 1, 7, 8 };

/* The setting and the characters' data as the window last gave them. */
typedef struct {
    ExtraCharacter data;
    int set; /* the window's data (or costumes the game changed since), not the defaults */
} Staged;
static Staged g_staged[EXTRA_CANDIDATES];
static int g_staged_enabled;
static u16 g_staged_places[EXTRA_PLACES];
static int g_pending;

/* What the tables hold since the last extra_characters_apply. */
static ExtraCharacter g_live[EXTRA_CANDIDATES];
static int g_live_enabled;
static u16 g_live_places[EXTRA_PLACES];
static int g_applied;

static Nw2NameEntry g_entries[EXTRA_CANDIDATES];  /* each character's name entry on its page */
static Nw2IdTableEntry *g_lists[3][PAGE_ROOM];    /* the three pages' lists of the port */
static Nw2IdTableEntry **g_own_list[3];           /* each page's own list, as the game built it, and its count */
static u16 g_own_count[3];

static void **g_head_own[EXTRA_CANDIDATES];     /* each character's own list of heads, as the game has it */
static void **g_head_written[EXTRA_CANDIDATES]; /* the list the last apply gave it */

static int g_titles_loaded; /* the save's title holders have been read (port_titles_loaded) */
static void (*g_costume_hook)(void);

static int candidate_index(int id) {
    int c;

    for (c = 0; c < EXTRA_CANDIDATES; c++) {
        if (kCandidates[c] == id) {
            return c;
        }
    }
    return -1;
}

/* Whether the game's variables of main are loaded, and with them the name tables. */
static int loaded(void) {
    return D_8003A4F8[MANAGERS].entries != NULL;
}

/* A manager's or valet's own name entry, in table 9 or 10; NULL for any other character. */
static const Nw2NameEntry *own_entry(int id) {
    int k, j;

    if (!loaded()) {
        return NULL;
    }
    for (k = MANAGERS; k <= VALETS; k++) {
        for (j = 0; j < D_8003A4F8[k].count; j++) {
            const Nw2NameEntry *e = (const Nw2NameEntry *)D_8003A4F8[k].entries[j];

            if (e->id == id) {
                return e;
            }
        }
    }
    return NULL;
}

static int candidate_number(int c) {
    const Nw2NameEntry *own;

    if (c == 0) {
        return 77;
    }
    if (c >= FIRST_STING_PROFILE) {
        return 78 + (c - FIRST_STING_PROFILE);
    }
    own = own_entry(kCandidates[c]);
    if (own != NULL) {
        return own->value;
    }
    return c < FIRST_VALET ? 64 + (c - FIRST_MANAGER) : 72 + (c - FIRST_VALET); /* the game's, before it is loaded */
}

/* Whether id is a wrestler on one of the nine pages as the game has them (the port's places left out). */
static int page_wrestler(int id) {
    int k, j;

    if (!loaded()) {
        return 0;
    }
    for (k = 0; k < PAGE_TABLES; k++) {
        for (j = 0; j < D_8003A4F8[k].count; j++) {
            const Nw2NameEntry *e = (const Nw2NameEntry *)D_8003A4F8[k].entries[j];

            if (e->id == id && candidate_index(id) < 0) {
                return 1;
            }
        }
    }
    return 0;
}

/* The wrestler a manager or valet borrows its moves from unless the window says otherwise: the first wrestler on the
 * pages it comes to ringside with in the game (the name entry's f15), else Sting. Sister Sherri (0x904) has Sting's
 * profile already, so she wrestles with her own (docs/CHARACTERS.md). */
static u16 default_moves(int c) {
    const Nw2NameEntry *own = own_entry(kCandidates[c]);
    int k, j;

    if (kCandidates[c] == 0x904) {
        return 0;
    }
    if (own != NULL) {
        for (k = 0; k < PAGE_TABLES; k++) {
            for (j = 0; j < D_8003A4F8[k].count; j++) {
                const Nw2NameEntry *e = (const Nw2NameEntry *)D_8003A4F8[k].entries[j];

                if (e->f15 == own->value && candidate_index(e->id) < 0) {
                    return e->id;
                }
            }
        }
    }
    return STING;
}

static void copy_text(char *to, const u8 *from) {
    snprintf(to, EXTRA_TEXT, "%s", from != NULL ? (const char *)from : "");
}

static void defaults(int c, ExtraCharacter *out) {
    u16 id = kCandidates[c];

    memset(out, 0, sizeof(*out));
    if (c == 0) {
        /* The user's name for him (2026-12-03), and his size. */
        copy_text(out->name, (const u8 *)"Giant-<Stinger>");
        copy_text(out->height, (const u8 *)"6'7\"");
        copy_text(out->weight, (const u8 *)"300lbs.");
    } else if (c >= FIRST_STING_PROFILE) {
        /* No name in the game: one the user can change, and the size of Sting, whose profile it has. */
        snprintf(out->name, EXTRA_TEXT, "<Unnamed> %03X", id);
        copy_text(out->height, (const u8 *)"6'3\"");
        copy_text(out->weight, (const u8 *)"252lbs.");
    } else {
        const Nw2NameEntry *own = own_entry(id);
        int s = stand_in_index(id);

        if (own != NULL) {
            copy_text(out->name, own->name);
            copy_text(out->height, own->height);
            copy_text(out->weight, own->weight);
        }
        if (s >= 0 && kStandIns[s].name != NULL) {
            copy_text(out->name, (const u8 *)kStandIns[s].name);
        }
        out->moves_from = default_moves(c);
    }
}

const char *extra_name_check(const char *name) {
    int inside = 0, brace = 0, longs = 0, shorts = 0;
    const char *p;

    for (p = name; *p != '\0'; p++) {
        unsigned char ch = (unsigned char)*p;

        if (ch < 0x20 || ch > 0x7E) {
            return "only the characters from space to ~";
        }
        if (ch == '<' || ch == '{') {
            if (inside) {
                return "a < or { inside another";
            }
            inside = 1;
            brace = ch == '{';
            continue;
        }
        if (ch == '>' || ch == '}') {
            if (!inside || (ch == '}') != brace) {
                return "a > or } with no < or { before it";
            }
            inside = 0;
            continue;
        }
        /* The long name leaves out what is between { and }; the short name is what is between the marks. */
        if (!(inside && brace)) {
            longs++;
        }
        if (inside) {
            shorts++;
        }
    }
    if (inside) {
        return "a < or { with no > or } after it";
    }
    if (longs < 1 || longs > LONG_ROOM) {
        return "the long name needs 1 to 24 characters";
    }
    if (shorts < 1 || shorts > SHORT_ROOM) {
        return "the short name, between < and >, needs 1 to 10 characters";
    }
    return NULL;
}

const char *extra_size_check(const char *text) {
    size_t n = strlen(text);
    size_t i;

    if (n < 1 || n > SIZE_ROOM) {
        return "it needs 1 to 8 characters";
    }
    for (i = 0; i < n; i++) {
        if ((unsigned char)text[i] < 0x20 || (unsigned char)text[i] > 0x7E) {
            return "only the characters from space to ~";
        }
    }
    return NULL;
}

/* Whether moves_from names a character a wrestler can borrow from: its own (0), a wrestler on the game's pages, or the
 * owner of an edited move profile (src/move_set.h; whether that one is offered is asked when the match loads it,
 * port_moves_from). */
static int moves_ok(u16 moves_from) {
    return moves_from == 0 || page_wrestler(moves_from) || move_set_slot_of_owner(moves_from) >= 0;
}

/* Whether head_from names a character whose head a character can wear: its own (0), a wrestler on the game's pages, a
 * manager or a valet. */
static int head_ok(u16 head_from) {
    return head_from == 0 || page_wrestler(head_from) || own_entry(head_from) != NULL;
}

void extra_long_name(const char *name, char *out, int size) {
    int braced = 0;
    int n = 0;

    for (; *name != '\0' && n < size - 1; name++) {
        if (*name == '{') {
            braced = 1;
        } else if (*name == '}') {
            braced = 0;
        } else if (*name != '<' && *name != '>' && !braced) {
            out[n++] = *name;
        }
    }
    if (size > 0) {
        out[n] = '\0';
    }
}

/* The short name a name text gives: only what is between < and >, or { and } (func_80028BB8). */
static void short_name_of(const char *name, char *out, int size) {
    int inside = 0;
    int n = 0;

    for (; *name != '\0' && n < size - 1; name++) {
        if (*name == '<' || *name == '{') {
            inside = 1;
        } else if (*name == '>' || *name == '}') {
            inside = 0;
        } else if (inside) {
            out[n++] = *name;
        }
    }
    if (size > 0) {
        out[n] = '\0';
    }
}

/* Whether the game can show a byte of a costume's name: space to ~, or a symbol of the Costume Change menu's
 * keyboard (D_800C9434: 0xB1 to 0xC5). */
static int name_byte_ok(unsigned char ch) {
    return (ch >= 0x20 && ch <= 0x7E) || (ch >= 0xB1 && ch <= 0xC5);
}

/* Whether a costume's names fit the record and hold only bytes the game can show (td-extra-characters.json can be
 * changed by hand). */
static int costume_ok(const ExtraCostume *k) {
    int i;

    for (i = 0; k->name[i] != '\0'; i++) {
        if (i >= LONG_ROOM || !name_byte_ok((unsigned char)k->name[i])) {
            return 0;
        }
    }
    for (i = 0; k->short_name[i] != '\0'; i++) {
        if (i >= SHORT_ROOM || !name_byte_ok((unsigned char)k->short_name[i])) {
            return 0;
        }
    }
    return 1;
}

/* A costume into its record, as the game's load puts a wrestler's back from the save (func_800BA4B4): the two names,
 * the look, and 0 at +0x26, which the save does not keep. */
static void put_costume(u8 *record, const ExtraCostume *k) {
    memset(record, 0, LONG_ROOM + 1);
    memset(record + SHORT_AT, 0, SHORT_ROOM + 1);
    memcpy(record, k->name, strlen(k->name));
    memcpy(record + SHORT_AT, k->short_name, strlen(k->short_name));
    record[LOOKS] = k->look[0];
    record[LOOKS + 1] = k->look[1];
    record[LOOKS + 2] = 0;
    record[LOOKS + 3] = k->look[2] & 0x1F;
    record[LOOKS + 4] = k->look[3] & 0x1F;
}

/* A costume from its record, as the game's save keeps it (func_800BA1A4). */
static void take_costume(const u8 *record, ExtraCostume *k) {
    memset(k, 0, sizeof(*k));
    memcpy(k->name, record, LONG_ROOM);
    memcpy(k->short_name, record + SHORT_AT, SHORT_ROOM);
    k->look[0] = record[LOOKS];
    k->look[1] = record[LOOKS + 1];
    k->look[2] = record[LOOKS + 3] & 0x1F;
    k->look[3] = record[LOOKS + 4] & 0x1F;
}

void extra_rename_costumes(uint16_t id, ExtraCharacter *data) {
    int c = candidate_index(id);
    ExtraCharacter fallback;
    const char *name = data->name;
    int v;

    if (c < 0 || !data->has_costumes) {
        return;
    }
    if (name[0] == '\0' || extra_name_check(name) != NULL) {
        defaults(c, &fallback);
        name = fallback.name;
    }
    for (v = 0; v < 4; v++) {
        extra_long_name(name, data->costumes[v].name, sizeof(data->costumes[v].name));
        short_name_of(name, data->costumes[v].short_name, sizeof(data->costumes[v].short_name));
    }
}

int extra_page_wrestler(int i, uint16_t *id, char *name, int size) {
    int k, j;

    if (!loaded()) {
        return 0;
    }
    for (k = 0; k < PAGE_TABLES; k++) {
        for (j = 0; j < D_8003A4F8[k].count; j++) {
            const Nw2NameEntry *e = (const Nw2NameEntry *)D_8003A4F8[k].entries[j];

            if (candidate_index(e->id) < 0 && i-- == 0) {
                *id = e->id;
                extra_long_name((const char *)e->name, name, size);
                return 1;
            }
        }
    }
    return 0;
}

int extra_head_donor(int i, uint16_t *id, char *name, int size) {
    int k, j;

    if (!loaded()) {
        return 0;
    }
    /* The pages' own wrestlers (a page's extra entries are the port's: left out), then tables 9 and 10. */
    for (k = 0; k <= VALETS; k++) {
        for (j = 0; j < D_8003A4F8[k].count; j++) {
            const Nw2NameEntry *e = (const Nw2NameEntry *)D_8003A4F8[k].entries[j];

            if ((k >= MANAGERS || candidate_index(e->id) < 0) && i-- == 0) {
                int s = stand_in_index(e->id);

                *id = e->id;
                extra_long_name(s >= 0 && kStandIns[s].name != NULL ? kStandIns[s].name : (const char *)e->name, name,
                                size);
                return 1;
            }
        }
    }
    return 0;
}

int extra_stand_in(uint16_t id, const char **who, char *game_name, int size) {
    const Nw2NameEntry *own = own_entry(id);
    int s = stand_in_index(id);

    if (s < 0) {
        return 0;
    }
    *who = kStandIns[s].who;
    if (own != NULL) {
        extra_long_name((const char *)own->name, game_name, size);
    } else if (size > 0) {
        game_name[0] = '\0';
    }
    return 1;
}

int extra_saved_name(uint16_t id, ExtraCharacter *data) {
    int s = stand_in_index(id);
    char from[EXTRA_TEXT];
    int v;

    if (s < 0 || kStandIns[s].game == NULL || strcmp(data->name, kStandIns[s].game) != 0) {
        return 0;
    }
    snprintf(data->name, EXTRA_TEXT, "%s", kStandIns[s].name);
    for (v = 0; v < 4 && data->has_costumes; v++) {
        ExtraCostume *k = &data->costumes[v];

        /* A costume keeps a name the player gave it in the game's Costume Change menu. */
        extra_long_name(kStandIns[s].game, from, sizeof(from));
        if (strcmp(k->name, from) == 0) {
            extra_long_name(kStandIns[s].name, k->name, sizeof(k->name));
        }
        short_name_of(kStandIns[s].game, from, sizeof(from));
        if (strcmp(k->short_name, from) == 0) {
            short_name_of(kStandIns[s].name, k->short_name, sizeof(k->short_name));
        }
    }
    return 1;
}

int extra_place_page(int place) {
    return place >= 0 && place < EXTRA_PLACES ? kPlaceTable[place] + 1 : 0;
}

int extra_place_row(int place) {
    int row = 0;
    int p;

    for (p = 0; p < place && p < EXTRA_PLACES; p++) {
        row += kPlaceTable[p] == kPlaceTable[place];
    }
    return row;
}

uint16_t extra_candidate(int i) {
    return i >= 0 && i < EXTRA_CANDIDATES ? kCandidates[i] : 0;
}

int extra_candidate_kind(uint16_t id) {
    int c = candidate_index(id);

    if (c < 0) {
        return -1;
    }
    return c >= FIRST_MANAGER && c < FIRST_VALET         ? EXTRA_KIND_MANAGER
           : c >= FIRST_VALET && c < FIRST_STING_PROFILE ? EXTRA_KIND_VALET
                                                         : EXTRA_KIND_UNNAMED;
}

int extra_candidate_number(uint16_t id) {
    int c = candidate_index(id);

    return c < 0 ? 0 : candidate_number(c);
}

void extra_characters_set(int enabled, const uint16_t places[EXTRA_PLACES]) {
    g_staged_enabled = enabled != 0;
    memcpy(g_staged_places, places, sizeof(g_staged_places));
    g_pending = 1;
}

int extra_character_get(uint16_t id, ExtraCharacter *out) {
    int c = candidate_index(id);

    if (c < 0) {
        memset(out, 0, sizeof(*out));
        return 0;
    }
    if (g_staged[c].set) {
        *out = g_staged[c].data;
        return 1;
    }
    defaults(c, out);
    return 0;
}

void extra_character_defaults(uint16_t id, ExtraCharacter *out) {
    int c = candidate_index(id);

    if (c < 0) {
        memset(out, 0, sizeof(*out));
    } else {
        defaults(c, out);
    }
}

void extra_character_set(uint16_t id, const ExtraCharacter *data) {
    int c = candidate_index(id);
    int v;

    if (c >= 0) {
        g_staged[c].data = *data;
        g_staged[c].data.name[EXTRA_TEXT - 1] = '\0';
        g_staged[c].data.height[EXTRA_TEXT - 1] = '\0';
        g_staged[c].data.weight[EXTRA_TEXT - 1] = '\0';
        for (v = 0; v < 4; v++) {
            g_staged[c].data.costumes[v].name[LONG_ROOM] = '\0';
            g_staged[c].data.costumes[v].short_name[SHORT_ROOM] = '\0';
        }
        g_staged[c].set = 1;
        g_pending = 1;
    }
}

void extra_character_clear(uint16_t id) {
    int c = candidate_index(id);

    if (c >= 0) {
        g_staged[c].set = 0;
        g_pending = 1;
    }
}

int extra_characters_pending(void) {
    return g_pending;
}

void extra_characters_set_costume_hook(void (*hook)(void)) {
    g_costume_hook = hook;
}

/* The character in a place since the last apply, as a candidate index; -1 for a place not in use: empty, the setting
 * off, or a character already in an earlier place. */
static int place_character(int place) {
    int c, p;

    if (!g_applied || !g_live_enabled) {
        return -1;
    }
    c = candidate_index(g_live_places[place]);
    for (p = 0; p < place && c >= 0; p++) {
        if (g_live_places[p] == g_live_places[place]) {
            c = -1;
        }
    }
    return c;
}

static int placed(int c) {
    int p;

    for (p = 0; p < EXTRA_PLACES; p++) {
        if (place_character(p) == c) {
            return 1;
        }
    }
    return 0;
}

/* Whether candidate c, in a place, wrestles in the ring (extra_ring_number). */
static int in_ring(int c) {
    int slot;

    if (c == 0 || c >= FIRST_STING_PROFILE || kCandidates[c] == 0x904 || port_moves_from(kCandidates[c]) != 0) {
        return 1;
    }
    slot = move_set_slot_of_owner(kCandidates[c]);
    return slot >= 0 && move_set_in_use(slot);
}

int extra_ring_number(int i) {
    int n = 0;
    int p;

    for (p = 0; p < EXTRA_PLACES; p++) {
        int c = place_character(p);

        if (c >= 0 && in_ring(c) && n++ == i) {
            return candidate_number(c);
        }
    }
    return 0;
}

/* The name entry with a number, as func_8002BAB8 finds it: the first in tables 0 to 10, else the blank D_8003A59C. */
static const Nw2NameEntry *entry_of_number(int number) {
    int k, j;

    for (k = 0; k <= VALETS; k++) {
        for (j = 0; j < D_8003A4F8[k].count; j++) {
            const Nw2NameEntry *e = (const Nw2NameEntry *)D_8003A4F8[k].entries[j];

            if (e->value == number) {
                return e;
            }
        }
    }
    return &D_8003A59C;
}

/* Builds the four costume records of a character's number again from the tables, as func_8002BAB8 does, and puts back
 * the costumes the game's Costume Change menu left a character in a place. */
static void build_costumes(int c) {
    int number = candidate_number(c);
    u8 *records = D_8003A594 + number * 4 * RECORD;
    const Nw2NameEntry *e = entry_of_number(number);
    int v;

    for (v = 0; v < 4; v++) {
        buildWrestlerNameRecord(e->id, v, records + v * RECORD);
        if (placed(c) && g_live[c].has_costumes) {
            put_costume(records + v * RECORD, &g_live[c].costumes[v]);
        }
    }
}

static void build_entry(int c) {
    const Nw2NameEntry *own = own_entry(kCandidates[c]);
    Nw2NameEntry *e = &g_entries[c];

    if (own != NULL) {
        *e = *own; /* a manager or valet: its own entry, number and entrance included */
    } else {
        memset(e, 0, sizeof(*e));
        e->id = kCandidates[c];
        e->value = (u8)candidate_number(c);
        e->f4 = 0x1D131D36; /* the value most name entries hold; no code reads it */
        e->f14 = 10;        /* the entrance most wrestlers have */
        e->f16 = 0x80;
    }
    e->f15 = 0; /* no manager comes to ringside with it */
    e->name = (u8 *)g_live[c].name;
    e->height = (u8 *)g_live[c].height;
    e->weight = (u8 *)g_live[c].weight;
}

/* Whether a character is on one of the nine pages now (the port's places included), by the id a title keeps. */
static int on_a_page(int id) {
    int k, j;

    for (k = 0; k < PAGE_TABLES; k++) {
        for (j = 0; j < D_8003A4F8[k].count; j++) {
            if (D_8003A4F8[k].entries[j]->id == (id & 0xFFF)) {
                return 1;
            }
        }
    }
    return 0;
}

/* Gives each title holder or challenger on no page back the title's original one, as a new save has them
 * (func_800B8C4C): the five titles' holders at D_8007EF30 + 0x14E and challengers at + 0x15A, the numbers of
 * D_8003A484's f2 and f4; the Tag Team title (2) has a partner for each, at + 0x158 and + 0x164 (f3, f5), and a pair
 * goes back as a pair. */
static void check_titles(void) {
    u16 *holder = (u16 *)(D_8007EF30 + 0x14E);
    u16 *partner = (u16 *)(D_8007EF30 + 0x158);
    u16 *challenger = (u16 *)(D_8007EF30 + 0x15A);
    u16 *challenger_partner = (u16 *)(D_8007EF30 + 0x164);
    int t;

    for (t = 0; t < 5; t++) {
        if (t == 2) {
            if (!on_a_page(holder[t]) || !on_a_page(*partner)) {
                holder[t] = func_8002B528(D_8003A484[t].f2);
                *partner = func_8002B528(D_8003A484[t].f3);
            }
            if (!on_a_page(challenger[t]) || !on_a_page(*challenger_partner)) {
                challenger[t] = func_8002B528(D_8003A484[t].f4);
                *challenger_partner = func_8002B528(D_8003A484[t].f5);
            }
        } else {
            if (!on_a_page(holder[t])) {
                holder[t] = func_8002B528(D_8003A484[t].f2);
            }
            if (!on_a_page(challenger[t])) {
                challenger[t] = func_8002B528(D_8003A484[t].f4);
            }
        }
    }
}

/* A character's entry in the head lists: where the address of its list of head records is kept. */
static void ***head_entry(int id) {
    return &D_80032B44[(id >> 8) & 0x1F][(id & 0x1F) - 1];
}

static int head_count(void **list) {
    int n = 0;

    while (list != NULL && list[n] != NULL) {
        n++;
    }
    return n;
}

/* Gives each character in a place the heads of its "Head Model" character (that character's own, not ones it borrows
 * itself), and every other its own. Then a player slot that wears one of these characters, and whose head number its
 * list no longer has, takes the first head, as func_8000C91C and func_8000CFD4 do when they set a slot up: a slot set
 * up just before (its shapes built, its pictures still to load) must not look past the end of its new list. */
static void apply_heads(void) {
    int c, s;

    for (c = 0; c < EXTRA_CANDIDATES; c++) {
        void **now = *head_entry(kCandidates[c]);

        if (now != g_head_written[c]) {
            g_head_own[c] = now; /* the game's own: the first apply, or main's variables were loaded again since */
        }
    }
    for (c = 0; c < EXTRA_CANDIDATES; c++) {
        u16 from = g_live[c].head_from;
        void **list = g_head_own[c];

        if (placed(c) && from != 0 && from != kCandidates[c]) {
            int d = candidate_index(from);

            list = d >= 0 ? g_head_own[d] : *head_entry(from);
        }
        *head_entry(kCandidates[c]) = list;
        g_head_written[c] = list;
    }
    for (s = 0; s < SLOTS; s++) {
        if (candidate_index(D_8006A2A4[s]) >= 0 && D_8007DFB0[s] >= head_count(*head_entry(D_8006A2A4[s]))) {
            D_8007DFB0[s] = 0;
        }
    }
}

void extra_characters_apply(void) {
    int c, t, p, v;

    if (!loaded()) {
        return;
    }
    /* The setting as the window gave it, each text checked again (td-extra-characters.json can be changed by hand). */
    g_live_enabled = g_staged_enabled;
    memcpy(g_live_places, g_staged_places, sizeof(g_live_places));
    for (c = 0; c < EXTRA_CANDIDATES; c++) {
        ExtraCharacter fallback;

        defaults(c, &fallback);
        g_live[c] = g_staged[c].set ? g_staged[c].data : fallback;
        if (extra_name_check(g_live[c].name) != NULL) {
            memcpy(g_live[c].name, fallback.name, EXTRA_TEXT);
        }
        if (extra_size_check(g_live[c].height) != NULL) {
            memcpy(g_live[c].height, fallback.height, EXTRA_TEXT);
        }
        if (extra_size_check(g_live[c].weight) != NULL) {
            memcpy(g_live[c].weight, fallback.weight, EXTRA_TEXT);
        }
        if (!moves_ok(g_live[c].moves_from)) {
            g_live[c].moves_from = fallback.moves_from;
        }
        if (!head_ok(g_live[c].head_from)) {
            g_live[c].head_from = fallback.head_from;
        }
        for (v = 0; v < 4 && g_live[c].has_costumes; v++) {
            if (!costume_ok(&g_live[c].costumes[v])) {
                g_live[c].has_costumes = 0; /* the game's costumes, with the name above */
            }
        }
        build_entry(c);
    }
    g_applied = 1;
    g_pending = 0;
    /* The pages: each the game's own list, then the extra entries of its places. */
    for (t = 0; t < 3; t++) {
        Nw2IdSubTable *table = &D_8003A4F8[kTables[t]];
        int n;

        if (table->entries != g_lists[t]) {
            /* The game's own list: the first apply, or main's variables were loaded again since. */
            g_own_list[t] = table->entries;
            g_own_count[t] = table->count <= PAGE_ROOM ? table->count : PAGE_ROOM;
        }
        n = g_own_count[t];
        memcpy(g_lists[t], g_own_list[t], (size_t)n * sizeof(g_lists[t][0]));
        for (p = 0; p < EXTRA_PLACES; p++) {
            c = place_character(p);
            if (kPlaceTable[p] == kTables[t] && c >= 0 && n < PAGE_ROOM) {
                g_lists[t][n++] = (Nw2IdTableEntry *)&g_entries[c];
            }
        }
        table->entries = n > g_own_count[t] ? g_lists[t] : g_own_list[t];
        table->count = (u16)n;
        D_8003A4FC[kTables[t]][0] = (u16)n;
    }
    apply_heads();
    /* The costume records of every character that can have a place, so that one taken off is the game's again. */
    if (D_8003A594 != NULL) {
        for (c = 0; c < EXTRA_CANDIDATES; c++) {
            build_costumes(c);
        }
    }
    if (g_titles_loaded) {
        check_titles();
    }
}

/* ---- The functions the game's code calls (port.h) ---- */

s32 port_moves_from(s32 id) {
    int c = candidate_index(id);
    int slot;

    if (c < 0 || !placed(c)) {
        return 0;
    }
    /* An edited move profile it was given that is not offered now (off, not changed, or cannot be used): its default
     * moves instead. */
    slot = move_set_slot_of_owner(g_live[c].moves_from);
    if (slot >= 0 && !move_set_offered(slot)) {
        ExtraCharacter fallback;

        defaults(c, &fallback);
        return fallback.moves_from;
    }
    return g_live[c].moves_from;
}

void port_extra_costumes_changed(s32 id) {
    int c = candidate_index(id);
    u8 *records;
    int v;

    if (c < 0 || D_8003A594 == NULL) {
        return;
    }
    records = D_8003A594 + candidate_number(c) * 4 * RECORD;
    for (v = 0; v < 4; v++) {
        take_costume(records + v * RECORD, &g_live[c].costumes[v]);
    }
    g_live[c].has_costumes = 1;
    /* The window's copy too, so that the next apply keeps them and the window saves them. */
    if (!g_staged[c].set) {
        g_staged[c].data = g_live[c];
        g_staged[c].set = 1;
    }
    g_staged[c].data.has_costumes = 1;
    memcpy(g_staged[c].data.costumes, g_live[c].costumes, sizeof(g_live[c].costumes));
    if (g_costume_hook != NULL) {
        g_costume_hook();
    }
}

void port_costume_memory_built(void) {
    int c;

    for (c = 0; c < EXTRA_CANDIDATES; c++) {
        if (placed(c) && g_live[c].has_costumes) {
            u8 *records = D_8003A594 + candidate_number(c) * 4 * RECORD;
            int v;

            for (v = 0; v < 4; v++) {
                put_costume(records + v * RECORD, &g_live[c].costumes[v]);
            }
        }
    }
}

void port_titles_loaded(void) {
    g_titles_loaded = 1;
    check_titles();
}
