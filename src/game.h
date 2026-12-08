/* The meeting point of the port and the game's C (the files compiled from the decompilation, see
 * docs/game-code/how-the-port-runs-the-game.md): the game functions the port calls, the functions the port provides to
 * the game, and the port's stand-ins for game parts that are not compiled yet.
 *
 * The decompilation's include/port.h declares the same functions for the game's side. Port code includes this file
 * instead, because port.h needs the game's own headers. src/game_check.c includes both, so a build with game code
 * stops with an error if the two ever declare a function differently. C, and C++ inside extern "C"
 * (src/archive_read.cpp). */
#ifndef TD_GAME_H
#define TD_GAME_H

#include <stdint.h>

/* Lets GCC and Clang check the arguments of every port_fatal call against its format string, as they do for printf. */
#if defined(__GNUC__)
#define TD_PRINTF_FORMAT __attribute__((format(printf, 1, 2)))
#else
#define TD_PRINTF_FORMAT
#endif

/* A function that never returns: C11's _Noreturn, which C++ spells [[noreturn]]. */
#ifdef __cplusplus
#define TD_NORETURN [[noreturn]]
#else
#define TD_NORETURN _Noreturn
#endif

/* Resource ids run from 1 to GAME_RES_COUNT (RES_COUNT in port.h). */
#define GAME_RES_COUNT 0x1DE9u

/* The 16-byte resource descriptor that the game's lookupResourceDescriptor and func_80003684 write (ResDesc in
 * port.h). The two addresses are ROM addresses, that is offsets into the ROM image, never pointers. */
typedef struct {
    uint32_t start;  /* ROM address of the resource's data */
    uint32_t end;    /* ROM address where the next resource starts */
    int32_t size;    /* size in RAM once loaded (unpacked) */
    int32_t packed;  /* end - start if the resource is LZSS-compressed in ROM, else 0 */
} GameResDesc;

/* ---- Game functions the port calls (the decompilation's src/main) ---- */

/* Reads the resource table from ROM and works out every resource's size (D_800482E0, D_800482E4). The game calls it
 * once at boot; every other loader function needs it first. */
void initializeAssetSizeTable(void);
/* Writes the GameResDesc of resource id to out. Only the low 16 bits of id count, as on the N64, where the parameter is
 * a u16: 0x10001 gives resource 1. If those 16 bits are not an id from 1 to GAME_RES_COUNT, it stops the program.
 * res_load (src/resources.c) checks the whole id before it calls the game's loader. */
void lookupResourceDescriptor(void *out, uint32_t id);
/* Loads resource id into buf, which must hold its size: a compressed resource is unpacked by the game's LZSS
 * decompressor decompressLzss, any other is copied. Writes the resource's GameResDesc to out and returns out. Like
 * lookupResourceDescriptor, it only uses the low 16 bits of id. */
void *func_80003684(void *out, int32_t id, void *buf);

/* The game's heap functions (the decompilation's src/main/allocateHeap.c and releaseHeapBlock.c). On PC they hand the
 * work to port_heap_alloc and port_heap_free. */
void *allocateHeap(uint32_t bytes);
void releaseHeapBlock(void *block);

/* ---- Functions the port provides to the game (port.h declares them for the game's side) ---- */

/* Prints the message and stops the program; the game's PC code calls it where the N64 would hang or crash
 * (src/port.c). */
TD_NORETURN void port_fatal(const char *fmt, ...) TD_PRINTF_FORMAT;
/* Copies size bytes of the ROM, starting at ROM address src, to dst (src/rom.c). */
void port_rom_read(void *dst, uint32_t src, uint32_t size);
/* func_80003684 calls this once a whole resource is in RAM (src/port.c). */
void port_res_loaded(uint32_t id, void *buf, int32_t size);
/* func_80003684 calls this first: when a source is set (port_res_source), the source gives resource id's size bytes
 * and this returns 1; otherwise it returns 0 and the loader reads the ROM (src/port.c). */
int32_t port_res_read(uint32_t id, void *buf, int32_t size);
/* Sets where port_res_read takes resources from: the game's archive (archive_open, src/archive.h) sets it, and NULL
 * goes back to the ROM. A source returns 1 when it gave the bytes; it stops the program when it cannot. */
void port_res_source(int (*source)(uint32_t id, void *buf, int32_t size));
/* PTR_TO_SLOT and SLOT_TO_PTR in port.h (src/slots.c): turn an address into the 32-bit handle that a 4-byte address
 * field of an N64-layout record holds on the PC, and back. The same address always gives the same handle, NULL gives
 * 0, and port_slot_to_ptr stops the program on a handle that was never given out. */
uint32_t port_ptr_to_slot(void *p);
void *port_slot_to_ptr(uint32_t slot);

/* Turns resource id, just loaded into buf, into the PC's byte order where the game reads it as integers
 * (src/res_convert.c); port_res_loaded calls it. */
void res_convert(uint32_t id, uint8_t *buf, int32_t size);

/* How many times the game has called port_res_loaded since the program started (src/port.c). */
uint32_t port_res_loaded_count(void);
/* Sets a function that port_res_loaded calls with the id of each resource the game loads, after converting it; NULL
 * for none (src/port.c). The developer match logs loads with it. */
void port_res_hook(void (*hook)(uint32_t id));
/* While on is nonzero, port_res_loaded still converts each resource but neither counts it nor calls the hook
 * (src/port.c): the Move Viewer's loads are not the game's. */
void port_res_quiet(int on);
/* The most handles the handle table holds, handle 0 (NULL) included: 2^20 (src/slots.c). */
#define PORT_SLOT_CAP 0x100000u
/* How many handles the table has given out so far, 0 not counted (src/slots.c); the Move Viewer's are not counted. */
uint32_t port_slot_count(void);
/* While on is nonzero, a new address gets its handle from the top of the table down, apart from the game's numbers
 * (src/slots.c). The Move Viewer turns it on while it runs game code on memory of its own. */
void port_slots_from_top(int on);

/* The game's heap on PC (src/game_heap.c; port.h says why the game's own cannot run on a 64-bit PC). port_heap_alloc
 * returns a block of at least `bytes` bytes, filled with zeros, and stops the program when there is no memory left;
 * port_heap_free frees one. */
void *port_heap_alloc(uint32_t bytes);
void port_heap_free(void *block);
/* Hands port_heap_alloc and port_heap_free over to divert's two functions, with its user pointer, until it is called
 * again with NULL (src/game_heap.c). alloc must give zeros, rounded and aligned as port_heap_alloc does. The Move
 * Viewer uses it while it runs game code on memory of its own. */
typedef struct {
    void *(*alloc)(void *user, uint32_t bytes);
    void (*release)(void *user, void *block);
    void *user;
} PortHeapDivert;
void port_heap_divert(const PortHeapDivert *divert);

/* The overlays (src/game_vars.c; port.h says how the boot loop uses them): port_overlay_of gives the overlay (1 or 2)
 * whose code and data the ROM holds from rom_start to rom_end, the range of an entry of the overlay table D_80036E30,
 * and stops the program on any other range; port_overlay_load starts that overlay's variables afresh
 * (game_vars_load). func_80000700 and func_8000082C, the N64's loader and the call of an overlay's entry, use them on
 * PC. */
int32_t port_overlay_of(uint32_t rom_start, uint32_t rom_end);
void port_overlay_load(int32_t overlay);

/* The game's frame hand-offs (func_80002BC0, func_80002C0C, func_80002C74) call this on PC with what they ask for
 * (src/game_sdk.c; port.h's PORT_PRESENT_FRAME, _IDLE and _SYNC are the same numbers). */
#define GAME_PRESENT_FRAME 0
#define GAME_PRESENT_IDLE 1
#define GAME_PRESENT_SYNC 2
void port_present(int32_t kind);

/* Drawing (port.h says how it fits together): port_render_frame, game code (func_80002CC4.c), does the N64 render
 * thread's work for one frame, and each graphics task it builds reaches the port through port_gfx_submit
 * (src/game_sdk.c): the task's display list of port.h's 16-byte commands (struct Gfx, two uintptr_t words), its number
 * of commands, and whether it is the frame's last task. */
struct Gfx;
void port_render_frame(void);
void port_gfx_submit(const struct Gfx *list, uint32_t count, int32_t last);
/* While add is not NULL, port_gfx_submit hands each task's list to add, with user, the list's commands without its
 * G_ENDDL, instead of adding them to the frame (src/game_sdk.c). The Move Viewer collects its picture's list so. */
void port_gfx_divert(void (*add)(void *user, const struct Gfx *list, uint32_t count), void *user);

/* Game variables the port reads: the loader's two tables. Like every game variable, they are defined in the C file that
 * tools/game_vars.py writes into the build folder (src/game_vars.h). */
extern uint32_t *D_800482E0;
extern uint32_t *D_800482E4;
/* And the addresses of the game's three framebuffers, which the window copies the picture into for the monitors
 * (src/screen_copy.h). */
extern void *D_8002EEB0[];
/* And the menu on the screen (an index into the game's menus, D_800E8230), by which the Sound Player sees the screen
 * change (src/game_sdk.h, game_sdk_scene_changed). */
extern int16_t D_80038A90;
/* And where each move-table entry's animations start in a profile's animation list (an index into it), which the move
 * set needs to copy a move's animations into an edited profile's list (src/move_set.h). */
extern int16_t D_80030570[];

#endif
