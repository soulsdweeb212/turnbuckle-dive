/* The game trace (the "trace" preset, TD_GAME_TRACE; docs/TESTING.md, "The game trace").
 *
 * What it is for: seeing which of the game's functions run at each moment of a run (the intro, a menu, a match), so
 * that the decompilation's code can be read in the order the game uses it. The program runs as usual; this file only
 * watches.
 *
 * How it watches: GCC's and Clang's -finstrument-functions, given to the game's files only (td_game_code in
 * CMakeLists.txt), puts a call to __cyg_profile_func_enter at the start of every function of those files, with the
 * function's address. This file provides that call. For each function it counts the calls and the frames it ran in,
 * and keeps the stretches of frames in which it ran: a function that has not run for more than a second (30 of the
 * game's frames) starts a new stretch when it runs again. It also notes each time the program loads other game code
 * into the overlay area (game_vars_overlay: 1 the menus, 2 a match). A frame is one of the game's frame hand-offs
 * (game_sdk_frames), 30 a second.
 *
 * At the end of the program (or at game_trace_write, which the developer boot calls before its _Exit) it writes what
 * it noted to a text file (TD_GAME_TRACE_OUT, or game_trace.txt in the current folder); tools/game_trace.py turns the
 * addresses into the functions' names and files and writes the report. The file holds addresses counted from where
 * the program is loaded, so it is only read with the program that wrote it.
 *
 * Only the thread that first runs game code is watched: the program runs all game code on that thread (the game's
 * render and audio threads are never started on PC, src/game_sdk.c's osCreateThread). Calls from any other thread
 * are only counted, and the file says how many there were, so that a change to that shows. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_trace.h"

#define NO_TRACE __attribute__((no_instrument_function))

/* The program's frame count and its overlay (src/game_sdk.c, src/game_vars.c). Weak, so that a program without them
 * still links: its frames then all count as frame 0. */
uint32_t game_sdk_frames(void) __attribute__((weak));
int game_vars_overlay(void) __attribute__((weak));

void __cyg_profile_func_enter(void *fn, void *site) NO_TRACE;
void __cyg_profile_func_exit(void *fn, void *site) NO_TRACE;

#define GAP 30        /* frames without a call after which a function's next call starts a new stretch */
#define SLOTS 16384   /* room for the functions, twice what the game has and more (a power of two) */
#define EVENTS 4096   /* room for the overlay changes */

typedef struct {
    uint32_t first, last;
} Stretch;

typedef struct {
    uintptr_t fn;       /* the function's address; 0 for a free slot */
    uint64_t calls;     /* how many times it ran */
    uint32_t frames;    /* in how many frames */
    uint32_t last;      /* the last frame it ran in */
    Stretch *stretches; /* the stretches of frames it ran in */
    uint32_t count, room;
} Function;

static Function g_functions[SLOTS];
static uint32_t g_used; /* slots in use */
static struct {
    uint32_t frame;
    int overlay;
} g_events[EVENTS];
static uint32_t g_events_used;
static int g_overlay = -1;            /* the overlay at the last frame seen */
static uint32_t g_frame = UINT32_MAX; /* the last frame seen */
static uint32_t g_last_frame;         /* the run's last frame */
static uintptr_t g_base;              /* where the program is loaded */
static int g_started;                 /* 1 once the game thread is chosen */
static int g_full;                    /* 1 when a function found no room */
static int g_written;                 /* 1 once the file is written */
static int g_paused;                  /* 1 while the trace notes nothing (game_trace_pause) */
static uint64_t g_other_calls;        /* calls from other threads (counted atomically) */
static _Thread_local int t_role;      /* 0 not yet known, 1 the game thread, -1 another thread */
static _Thread_local int t_inside;    /* 1 while this file's own code runs */

void game_trace_pause(int on) {
    g_paused = on;
}

void game_trace_write(void) {
    const char *path = getenv("TD_GAME_TRACE_OUT");
    FILE *f;
    uint32_t i, k;

    if (g_written || !g_started) {
        return;
    }
    g_written = 1;
    if (path == NULL || path[0] == '\0') {
        path = "game_trace.txt";
    }
    f = fopen(path, "w");
    if (f == NULL) {
        fprintf(stderr, "game trace: cannot write %s\n", path);
        return;
    }
    fprintf(f, "# game trace: read it with tools/game_trace.py and the program that wrote it\n");
    fprintf(f, "last-frame\t%u\n", g_last_frame);
    if (g_full) {
        fprintf(f, "full\t1\n");
    }
    if (__atomic_load_n(&g_other_calls, __ATOMIC_RELAXED) != 0) {
        fprintf(f, "other-threads\t%llu\n", (unsigned long long)__atomic_load_n(&g_other_calls, __ATOMIC_RELAXED));
    }
    for (i = 0; i < g_events_used; i++) {
        fprintf(f, "overlay\t%u\t%d\n", g_events[i].frame, g_events[i].overlay);
    }
    for (i = 0; i < SLOTS; i++) {
        const Function *fn = &g_functions[i];

        if (fn->fn == 0) {
            continue;
        }
        fprintf(f, "function\t%#lx\t%llu\t%u\t", (unsigned long)(fn->fn - g_base), (unsigned long long)fn->calls,
                fn->frames);
        for (k = 0; k < fn->count; k++) {
            fprintf(f, "%s%u-%u", k != 0 ? "," : "", fn->stretches[k].first, fn->stretches[k].last);
        }
        fprintf(f, "\n");
    }
    fclose(f);
    fprintf(stderr, "game trace: %u functions written to %s\n", g_used, path);
}

static NO_TRACE void start(void) {
    Dl_info info;

    if (dladdr((void *)(uintptr_t)game_trace_write, &info) != 0) {
        g_base = (uintptr_t)info.dli_fbase;
    }
    g_started = 1;
    atexit(game_trace_write);
}

/* A new frame: notes an overlay change. */
static NO_TRACE void new_frame(uint32_t frame) {
    int overlay = game_vars_overlay != NULL ? game_vars_overlay() : 0;

    g_frame = frame;
    if (frame > g_last_frame) {
        g_last_frame = frame;
    }
    if (overlay != g_overlay && g_events_used < EVENTS) {
        g_events[g_events_used].frame = frame;
        g_events[g_events_used].overlay = overlay;
        g_events_used++;
        g_overlay = overlay;
    }
}

static NO_TRACE Function *find(uintptr_t fn) {
    uint32_t i = (uint32_t)((fn >> 2) * 2654435761u) & (SLOTS - 1);

    while (g_functions[i].fn != fn) {
        if (g_functions[i].fn == 0) {
            if (g_used >= SLOTS / 2) {
                g_full = 1;
                return NULL;
            }
            g_functions[i].fn = fn;
            g_used++;
            return &g_functions[i];
        }
        i = (i + 1) & (SLOTS - 1);
    }
    return &g_functions[i];
}

void __cyg_profile_func_enter(void *fn, void *site) {
    Function *f;
    uint32_t frame;

    (void)site;
    if (t_role < 0) {
        __atomic_fetch_add(&g_other_calls, 1, __ATOMIC_RELAXED);
        return;
    }
    if (t_inside || g_paused) {
        return;
    }
    t_inside = 1;
    if (t_role == 0) {
        /* The first thread to run game code is the game thread; any other thread is left out. */
        if (g_started) {
            t_role = -1;
            t_inside = 0;
            __atomic_fetch_add(&g_other_calls, 1, __ATOMIC_RELAXED);
            return;
        }
        t_role = 1;
        start();
    }
    frame = game_sdk_frames != NULL ? game_sdk_frames() : 0;
    if (frame != g_frame) {
        new_frame(frame);
    }
    f = find((uintptr_t)fn);
    if (f != NULL) {
        if (f->calls == 0 || frame != f->last) {
            if (f->count == 0 || frame > f->stretches[f->count - 1].last + GAP) {
                if (f->count == f->room) {
                    uint32_t room = f->room != 0 ? f->room * 2 : 4;
                    Stretch *more = realloc(f->stretches, room * sizeof(*more));

                    if (more == NULL) {
                        t_inside = 0;
                        return;
                    }
                    f->stretches = more;
                    f->room = room;
                }
                f->stretches[f->count].first = frame;
                f->count++;
            }
            f->stretches[f->count - 1].last = frame;
            f->frames++;
            f->last = frame;
        }
        f->calls++;
    }
    t_inside = 0;
}

void __cyg_profile_func_exit(void *fn, void *site) {
    (void)fn;
    (void)site;
}
