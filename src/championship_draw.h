/* How a championship run draws its opponents, and the port's two settings that change it (the F1 menu's Enhancements,
 * Championship), done by the port alone (src/championship_draw.c): the Extended pool and the opponent shuffle fix.
 * Both are off by default, as the original game.
 *
 * How the game picks a title run's opponents (the decompilation's func_800B0774 and func_800B0524): for the U.S., World
 * and TV titles it takes the wrestler numbers 1 to 63, leaves out those on the title's own list (its cup's list:
 * every one leaves out the EWF and DAW wrestlers, the game's made-up promotions, and each a few more), the player, the
 * title holder and a wrestler not unlocked yet, shuffles the rest and takes the first 8; the title holder is the ninth
 * match. The Cruiserweight title draws from its list of 14, the Tag Team title from its 18 teams.
 *
 * The game's shuffle (guRandom, two values a swap, as many swaps as it has to draw from) changes nothing when it has 8,
 * 16, 32 or 64 to draw from: guRandom's values, taken modulo such a number, repeat with that period, so the shuffle
 * makes the same swaps twice and each undoes itself. Such a run meets the first 8 in the game's order, every time: a
 * Tag Team run with 16 teams left, as when the player's two wrestlers are a team of the list and all are unlocked.
 *
 * The Extended pool. With it on, the port adds contenders to the U.S., World and TV titles:
 * - the EWF and DAW wrestlers;
 * - the seven the game unlocks (Curt Hennig, Kidman, Meng, Barbarian, Roddy Piper, Kanyon, Wrath), once unlocked, for a
 *   title whose list leaves them out (where it does not, they are among its contenders already);
 * - the characters in Extra Characters' places that wrestle in the ring (extra_characters.h, extra_ring_number).
 * To the Cruiserweight title it adds the EWF and DAW wrestlers, and to the Tag Team title eight EWF and DAW teams:
 * AKI man & THQ man (AKI man in his second costume), Executioner & Dr. Frank, Jekel & Maya Inca Boy, Shogun &
 * Executioner, Shogun & Dr. Frank, Hawk Hana & Han Zo Mon, Dake Ken & Brickowski, Kim Chee & Ming Chee.
 * The added get the chances of one group: each run, the port picks as many of them as an average group of the title's
 * own contenders (or teams) has, their number over the number of select pages they come from, and only those can be
 * drawn. So a run has about as many of them as of any one group, not more. The picked teams never share a wrestler.
 * The game's own draw does the rest, with the shuffle fix (below) on too: the added can change how many there are to
 * draw from, and the Extended pool is not the original game anyway (the user, 2026-12-07).
 *
 * The opponent shuffle fix. With it on, or with the Extended pool on, when the game has drawn a run's opponents, the
 * port draws them again from the same wrestlers (or teams), shuffled fairly with its own random numbers, so no run is
 * stuck with the same 8. It changes nothing else: the game's random numbers (guRandom) go on as without it, and the
 * title holder stays the last match.
 *
 * How, without changing the game's code: only func_800B0774 and func_800B0524 read a title's list, so the Extended
 * pool points each title at a copy of its list: the U.S., World and TV titles' less the picked game wrestlers, the
 * Cruiserweight's and the Tag Team's with the picked added. The picked characters in the places reach the draw through
 * port_extra_number, which func_800B0774 asks after the numbers 1 to 63. When the draw is done, func_800B0774 asks
 * port_championship_matches for the run's length, before anything reads the opponents, and the port's answer first
 * calls championship_draw_done: the shuffle fix draws again there, the Extended pool puts THQ man's costume on and has
 * the port pick again for the next run (it also picks again every 60 game frames, 2 seconds, while the menus run).
 * With the Extended pool off every title has its own list again, and port_extra_number gives none. C and C++. */
#ifndef TD_CHAMPIONSHIP_DRAW_H
#define TD_CHAMPIONSHIP_DRAW_H

#ifdef __cplusplus
extern "C" {
#endif

/* The Extended pool: on (nonzero) or off (0, the original game's opponents, the default). Takes effect at the next
 * championship_draw_frame. */
void championship_draw_set_extended_pool(int on);

/* The opponent shuffle fix: on (nonzero) or off (0, the original game's draw, the default). From the next run. The
 * Extended pool has it on whatever this says. */
void championship_draw_set_shuffle_fix(int on);

/* Between two of the game's frames while the menus run: picks again when the setting changed, after a run's draw, or a
 * second after the last pick. Does nothing before the game's variables are loaded. */
void championship_draw_frame(void);

/* func_800B0774 has drawn a run's opponents (port_championship_matches, src/game_sdk.c): with the shuffle fix or the
 * Extended pool on, the port draws them again; with the Extended pool on, the second AKI man of a drawn team of two
 * becomes THQ man (his costume 1), and the next frame picks again. */
void championship_draw_done(void);

#ifdef __cplusplus
}
#endif

#endif
