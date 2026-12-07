/* Extra Characters (F1, Enhancements, Extra Characters): characters the game never offers on its select screen, put
 * on the select pages that have room and no wrestler to unlock.
 *
 * The game's character select shows nine pages, one per group, each with up to nine wrestlers. Three pages have room
 * and hold no wrestler that has to be unlocked: nWo Red (5 wrestlers), EWF (6) and DAW (6). The setting adds up to
 * ten places under their lists: four on nWo Red, three on EWF, three on DAW. Each place can hold one of 25 characters
 * the game has but never offers: 0x20A (the user named him Giant-Stinger), the eight managers, the five valets and
 * eleven wrestlers with no name that wrestle with Sting's profile, moves and animations (docs/CHARACTERS.md). Nothing
 * else of a page changes, so a page with no extra place in use is the original's.
 *
 * A manager or valet has no grapples and stays outside the ring (its own profile marks it as a ringside companion), so
 * in a place it wrestles with the profile, moves and animations of a wrestler it borrows them from ("Move Profile"). It
 * keeps its own look, name and sounds. Where a singles match brings it to ringside with the wrestler it manages, it
 * stays a manager, as in the original game.
 *
 * Any of them can also wear another character's head ("Head Model"): its face, hair and neck, and the skin tone the
 * head gives the body. It wears it wherever the game builds its 3D model while it has a place (a match, ringside, the
 * intro), and the game's Costume Change menu then offers that character's heads. The select screen's picture of it
 * stays its own.
 *
 * src/extra_characters.c does the work in the game's tables; the window (src/dev/extra_characters_window.cpp) keeps
 * the choices in the settings file and the characters' own data (names, moves, costumes) in td-extra-characters.json.
 * Changes take effect at extra_characters_apply, which the window calls when no match runs. C and C++. */
#ifndef TD_EXTRA_CHARACTERS_H
#define TD_EXTRA_CHARACTERS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EXTRA_PLACES 10     /* nWo Red 4, EWF 3, DAW 3 */
#define EXTRA_CANDIDATES 25 /* 0x20A, 8 managers, 5 valets, 11 with no name and Sting's profile */
#define EXTRA_TEXT 32       /* the room for a text with its end; extra_name_check gives the game's limits */

/* The select page a place is on, counted from 1 as the screen shows them (2 nWo Red, 8 EWF, 9 DAW), and its row among
 * that page's extra places, from 0. */
int extra_place_page(int place);
int extra_place_row(int place);

/* The characters that can have a place, in the menu's order (i from 0 to EXTRA_CANDIDATES - 1). */
uint16_t extra_candidate(int i);

/* What a character is: a wrestler with no name entry in the game (0x20A and the eleven with Sting's profile), a
 * manager or a valet; -1 for a character that cannot have a place. */
enum { EXTRA_KIND_UNNAMED = 0, EXTRA_KIND_MANAGER = 1, EXTRA_KIND_VALET = 2 };
int extra_candidate_kind(uint16_t id);

/* The wrestler number a character has on a page: a manager's or valet's own (64 to 76), or the port's (77 to 88) for
 * a character with no name entry, which the game's costume memory has room for on PC (port.h,
 * PORT_WRESTLER_NUMBERS). */
int extra_candidate_number(uint16_t id);

/* One of a character's four costumes, as the game's save keeps a wrestler's (func_800BA1A4): the long and short names
 * it shows, which the game's Costume Change menu can change for each costume, and its look, the bytes at +0x24, +0x25,
 * +0x27 and +0x28 of its costume record (the last two are colours, 0 to 31). A name holds the game's own bytes: the
 * characters from space to ~ and the symbols of the menu's keyboard, 0xB1 to 0xC5 (D_800C9434). */
typedef struct {
    char name[25];       /* at most 24 characters */
    char short_name[11]; /* at most 10 */
    uint8_t look[4];
} ExtraCostume;

/* One character's own data. */
typedef struct {
    /* The name as the game writes them: the long name is the text without the marks; the short name is only what is
     * between < and >, or between { and } (text the long name leaves out). "Giant-<Stinger>" gives "Giant-Stinger"
     * and "Stinger". */
    char name[EXTRA_TEXT];
    char height[EXTRA_TEXT]; /* as the game writes it: 6'7" */
    char weight[EXTRA_TEXT]; /* 300lbs. */
    /* The character whose profile, moves and animations it wrestles with, 0 for its own: a wrestler on the pages, or
     * the owner of an edited move profile (src/move_set.h), which gives that profile while it is offered, else the
     * defaults' moves. */
    uint16_t moves_from;
    /* The character whose heads it wears (face, hair and neck, and the skin tone they give its body), 0 for its own. */
    uint16_t head_from;
    /* The four costumes as the game's Costume Change menu left them (has_costumes), else the game's, which carry the
     * name above. */
    uint8_t has_costumes;
    ExtraCostume costumes[4];
} ExtraCharacter;

/* The long name a name text gives (the text without its marks and what is between { and }), as the game makes it. */
void extra_long_name(const char *name, char *out, int size);

/* Gives the four costumes of a character with costumes of its own the long and short names of its name (its default
 * when the name is empty or does not fit), as the window does when the user types a new one. */
void extra_rename_costumes(uint16_t id, ExtraCharacter *data);

/* The wrestlers a character can borrow moves from: those on the game's nine pages, in page order (i from 0). Returns 1
 * and fills *id and name (the long name), or 0 past the last and before the game's variables are loaded. */
int extra_page_wrestler(int i, uint16_t *id, char *name, int size);

/* The characters a character can take its head from: the wrestlers on the game's nine pages in page order, then the
 * managers and the valets. Returns 1 and fills *id and name (the long name; the port's for a stand-in it renames, as
 * extra_stand_in), or 0 past the last and before the game's variables are loaded. */
int extra_head_donor(int i, uint16_t *id, char *name, int size);

/* Whether a character is a stand-in: one whose name entry in the game's data names someone it does not show. 0x806
 * Ted Debisas and 0x807 James Bandenderg wear Vincent's head, 0x903 Jackreen is the intro's Sting in white face paint,
 * 0x904 Sister Sherri is Sting, and 0x905 Woman is the intro's truck driver, whose default name is the port's,
 * Trucker. For one, 1 with what it is in *who ("wears Vincent's head") and the game's own long name for it in
 * game_name (empty before the game's variables are loaded); 0 for any other character. */
int extra_stand_in(uint16_t id, const char **who, char *game_name, int size);

/* A name saved before the port renamed a stand-in: Turnbuckle Dive 0.2.0 saved 0x905's name as the game's, "<Woman>",
 * and the window would give it back over the port's Trucker. The window passes each character it reads from its file;
 * for such a name this gives the port's instead, and the costume names that came from the old one (a name the player
 * gave a costume stays), and returns 1. Returns 0, and changes nothing, for any other name. */
int extra_saved_name(uint16_t id, ExtraCharacter *data);

/* Checks a name, height or weight before it reaches the game, whose name buffers have fixed sizes: 0 when it fits,
 * else a message that says why not. A name needs 1 to 24 characters in its long name and 1 to 10 in its short name
 * (between < and >); a height or weight 1 to 8 characters. Only the characters the game's font has: space to ~. */
const char *extra_name_check(const char *name);
const char *extra_size_check(const char *text);

/* The setting, as the window last gave it (it takes effect at extra_characters_apply): on or off, and the character
 * in each place (0 for none). A character in two places keeps the first. */
void extra_characters_set(int enabled, const uint16_t places[EXTRA_PLACES]);

/* A character's data, as the window last gave it, or its defaults; returns 1 when it is the window's (or the game
 * changed its costumes since), 0 for the defaults. The defaults of a manager or valet come from the game's name entry
 * (but for the name of a stand-in the port renames, extra_stand_in),
 * read once the game's variables are loaded (empty texts before), and it borrows the moves of the first wrestler it
 * manages in the game (Sting's when it manages none). extra_character_set gives the window's; extra_character_clear
 * goes back to the defaults. Each takes effect at extra_characters_apply. */
int extra_character_get(uint16_t id, ExtraCharacter *out);
void extra_character_set(uint16_t id, const ExtraCharacter *data);
void extra_character_clear(uint16_t id);
/* The defaults alone, whatever the window gave. */
void extra_character_defaults(uint16_t id, ExtraCharacter *out);

/* Whether a change waits for extra_characters_apply. */
int extra_characters_pending(void);

/* The wrestler number of the i-th character in a place (counted from 0) that wrestles in the ring, 0 past the last:
 * Giant-Stinger and the eleven with Sting's profile always; a manager or valet when its Move Profile is another's
 * (port_moves_from), or when its own profile is a wrestler's: Sister Sherri's is Sting's, and the four that own an
 * edited move profile play it, made from a wrestler's, while it is in use (move_set_in_use). A manager or valet that
 * plays its own profile stays outside the ring, so it is not one. The championship's Extended pool draws from them
 * (src/championship_draw.h). */
int extra_ring_number(int i);

/* Puts the characters in their places on the pages, or takes them off, as set, with their names, costumes and heads;
 * then gives back the original holder of any title held by a character no page has any more. Only between two of the
 * game's frames while the menus run, or before the game boots: a match looks the name entries up as it goes. Does
 * nothing before the game's variables of main are loaded. */
void extra_characters_apply(void);

/* Who hears that the game changed an extra character's costumes (the window, which saves them); NULL for no one. */
void extra_characters_set_costume_hook(void (*hook)(void));

#ifdef __cplusplus
}
#endif

#endif
