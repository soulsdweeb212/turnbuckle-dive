/* The developer match (src/dev/dev_match.c). C and C++. */
#ifndef TD_DEV_MATCH_H
#define TD_DEV_MATCH_H

#include <stdint.h>

#include "rom.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* A file to write the wrestler log to (tools/wr_log.py reads it), or NULL for none. */
    const char *wr_log;
    /* A text file to list the resources the game loads in, one line each with the frame, or NULL for none. */
    const char *res_log;
    /* 1: no watchdog (a debugger stopped at a breakpoint for longer is fine without it as well). */
    int no_watchdog;
    /* 1: start guRandom's seed (xseed) at `seed` instead of the ROM's value, for a different match. */
    int has_seed;
    uint32_t seed;
    /* Called after every frame the game hands over, while the game waits; it may take its time (a window that is
     * paused keeps drawing in it), but must call dev_match_alive() at least once a second while it does. NULL for a
     * headless run, which runs as fast as it can. */
    void (*on_frame)(void *user);
    void *user;
    /* The draw groups not to draw from the start, bit n for group n (dev_records_hide_groups); 0 for none. */
    uint32_t hide_groups;
    /* 1: no random numbers drawn in place of the N64's idle thread (game_sdk_set_idle_randoms), to compare with the
     * original game run by Project64's td_lockstep.js, which turns the idle thread's calls off. */
    int no_idle_randoms;
    /* 1: wrestler slot 0 (Sting) is played on controller 1, against the CPU; 0: CPU against CPU. */
    int players;
    /* Where a player's controller comes from: the pads of a file that --record-pads wrote (replay_pads), else the pad
     * script below, else the pad bot when has_pad_bot (button presses and stick moves drawn from pad_bot_seed, never
     * Start), else the window's controllers (dev_pads_set_window, src/dev/dev_pads.h). record_pads, when not NULL,
     * saves every pad read, for a replay. */
    const char *replay_pads;
    const char *record_pads;
    int has_pad_bot;
    uint32_t pad_bot_seed;
    /* A pad script (--pad-script), which comes before the bot and the window: lines "FRAME BUTTONS [FRAMES]" press
     * BUTTONS (names joined with +: A, B, Z, START, L, R, DUP, DDOWN, DLEFT, DRIGHT, CUP, CDOWN, CLEFT, CRIGHT) on
     * controller 1 from that frame of the match for FRAMES frames (1 if left out); # starts a comment. */
    const char *pad_script;
    /* How many matches to play one after the other (0 is 1). Before each one after the first, overlay 2 is loaded
     * afresh, as the N64's boot loop does, the settings are written again, guRandom's seed goes back to its value at
     * the first match's start, and the pads start again from that match's first read; so each match plays as the
     * first. Match n's wrestler log is wr_log with ".n" after it. */
    int matches;
    /* The time limit: 0 for the default, 5 minutes; -1 for none (the match then ends only by a fall, a count-out and
     * the like); otherwise 10, 15, 30 or 60 minutes. */
    int time_limit;
    /* 1: a battle royal of four wrestlers, each on their own (Sting, Hollywood Hogan, Giant and Ultimo Dragon), with
     * the settings the menus write for one; 0: the singles match, Sting against Hollywood Hogan. */
    int battle_royal;
    /* Bytes to allocate at every frame and never free: a leak on purpose, which the memory check must catch (the test
     * dev_match_detects_leak); 0 for none. */
    int leak_per_frame;
    /* The wrestlers by character id (0xBNN, as dev_records.h says), in place of the match's own: wrestlers[0] and [1]
     * for a singles match, all four for a battle royal; 0 keeps the match's own wrestler for that slot. Any id the
     * game's character tables hold may be given, also one the menus never offer (--wrestlers). */
    int32_t wrestlers[4];
    /* For each wrestler, in the same order, the character whose profile, moves and animations it takes in place of its
     * own (the three resources the game's character table D_80038A64 names); 0 keeps its own. It keeps its own look,
     * name and sounds. The table is the game's, by character, so a character in two slots takes the same for both; two
     * different ones for one character are refused (--moves-from). */
    int32_t moves_from[4];
} DevMatchOptions;

/* Checks the character ids of --wrestlers and --moves-from: 1 when each is one of the game's 88 characters and no
 * character in two slots borrows from two different ones; else it says which is wrong, on stderr, and gives 0. A
 * profile number given in place of a character id is named as one, with a character that has it (read from rom, which
 * may be NULL). dev_match_run checks them too, but the program asks first, before the window opens. */
int dev_match_check_ids(const Rom *rom, const DevMatchOptions *options);

/* Runs one CPU-vs-CPU match on the checked ROM and checks the G6 gate (docs/game-code/the-match.md, "The developer
 * match"): 0 when the match ended in phase 4 and every check passed, 1 when one failed (it says which). */
int dev_match_run(const Rom *rom, const DevMatchOptions *options);

/* Tells the watchdog the program is alive while on_frame keeps the game waiting. */
void dev_match_alive(void);

/* The draw groups not drawn from the next frame on, bit n for group n (the Match Inspector's switches), and those
 * hidden now. Only the picture changes: the game's code never sees it. */
void dev_match_hide_groups(uint32_t mask);
uint32_t dev_match_hidden_groups(void);

/* How many frames the game has handed over since the match started. */
uint32_t dev_match_frames(void);

#ifdef __cplusplus
}
#endif

#endif
