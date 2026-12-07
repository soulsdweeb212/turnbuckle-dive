/* Functions the game's C calls in the port, as the decompilation's include/port.h declares them. port_rom_read is in
 * rom.c, next to the ROM image it reads. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "game.h"
#include "move_set.h"

static uint32_t g_res_loaded;
static void (*g_res_hook)(uint32_t id);
static int g_res_quiet;
static int (*g_res_source)(uint32_t id, void *buf, int32_t size);

void port_res_hook(void (*hook)(uint32_t id)) {
    g_res_hook = hook;
}

/* stdout is flushed first so that everything the program printed before stays in order with the message. abort()
 * rather than exit(): under a debugger the program stops right here, and the call stack shows which game function
 * gave up. */
_Noreturn void port_fatal(const char *fmt, ...) {
    va_list args;

    fflush(stdout);
    fputs("Turnbuckle Dive stopped: ", stderr);
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
    abort();
}

/* func_80003684 (the game's resource loader) calls this once a whole resource is in RAM: the one place every loaded
 * resource passes. It checks what the loader passes, turns the resource into the PC's byte order where the game reads
 * it as integers (res_convert, src/res_convert.c), gives the edited move profiles what the Profile Move Editor gave
 * them (move_set_loaded, src/move_set.h; nothing while they are off, but for the Move Viewer's own loads), and counts
 * the call. */
void port_res_loaded(uint32_t id, void *buf, int32_t size) {
    if (id < 1 || id > GAME_RES_COUNT) {
        port_fatal("port_res_loaded: resource id 0x%X is outside 1..0x%X", id, GAME_RES_COUNT);
    }
    if (size < 0 || (size > 0 && buf == NULL)) {
        port_fatal("port_res_loaded: resource 0x%X has size %d at %p", id, (int)size, buf);
    }
    res_convert(id, buf, size);
    move_set_loaded(id, buf, size, g_res_quiet);
    if (g_res_quiet) {
        return; /* the Move Viewer's own load (port_res_quiet) */
    }
    g_res_loaded++;
    if (g_res_hook != NULL) {
        g_res_hook(id);
    }
}

void port_res_quiet(int on) {
    g_res_quiet = on;
}

void port_res_source(int (*source)(uint32_t id, void *buf, int32_t size)) {
    g_res_source = source;
}

int32_t port_res_read(uint32_t id, void *buf, int32_t size) {
    return g_res_source != NULL && g_res_source(id, buf, size);
}

uint32_t port_res_loaded_count(void) {
    return g_res_loaded;
}
