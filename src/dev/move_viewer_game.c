/* The Move Viewer's scene (move_viewer_game.h): two stand-in wrestlers that the game's own code builds, poses, lights
 * and draws, in memory of the viewer's own. Compiled with the game's settings and headers, like dev_records.c.
 *
 * The viewer's copy of main's variables. Everything the game's code for one wrestler uses is a variable of main (the
 * decompilation's src/main): the wrestler slots, the pool of work blocks, the animation streams, the camera, the draw
 * lists and so on (notes: "Move Viewer rework"). So the viewer keeps a whole copy of main's variables of its own (the
 * blocks of main.data and main.bss, their variables with storage of their own, and main's display-list copy; about
 * 400 KB, the ranges of game_var_sections for overlay 0). To run game code for itself, it puts the game's variables
 * aside and its own in their place (enter), calls the game's functions, and then puts its own away and the game's back
 * (leave). While its copy is in, these switches of the port are on:
 * - the game's heap (allocateHeap) gives memory the viewer owns (port_heap_divert). The viewer keeps that memory and
 *   uses it again itself, and never gives it back to the system, so the game never gets one of its addresses;
 * - new handles come from the top of the handle table down (port_slots_from_top), so the game's handles keep the
 *   numbers they would have without the viewer;
 * - each graphics task's display list comes to the viewer (port_gfx_divert), not into the game's frame;
 * - the viewer's resource loads are not counted as the game's (port_res_quiet);
 * - in the trace build, the game trace notes nothing (game_trace_pause).
 * Nothing of the game's is changed: not its slots, its pool, its random numbers, its counters or its sounds. A debug
 * build checks that after every pass (check_before, check_after): main's variables must come back byte for byte, and
 * the overlays' must not change at all.
 *
 * The copy is made the first time a picture is asked for (make_world), as the game makes its own: main's variables
 * as they start (game_vars_load(0)), with three values taken over from the game's, which the viewer only reads (the
 * resource tables D_800482E0 and D_800482E4, and the segment-1 block D_8007E228); then what func_80001260 does the
 * first time, except the render thread and the screen, which are the game's (the four render-list records and the
 * pool of work blocks, from the viewer's memory); func_80001260 itself for the counters; func_80008810 for the
 * animations (with the sounds then turned off, D_8006E440 = 0); and func_8000C91C for slots 0 and 1, the doer and the
 * receiver, as the menus start their scene (func_800C5010). A model is set as the character select sets one
 * (func_800C33F4): the costume's record (func_8002B7E0), func_8000CFD4, then the textures (func_8000C1B8 with 1, then
 * 0).
 *
 * A picture (move_viewer_draw): each stand-in is posed (poseEntityAtAnimFrame, which decodes one frame of the
 * animation's stream per call, so the stream is taken through the frames before the one asked for), its shadow laid
 * on the floor (func_8000CD18) and its vertices lit (func_800018C4). The camera is set (setCameraView), the blocks are
 * sorted (func_80001EA8), and port_render_frame builds the list as it does for the game's frame, from the viewer's
 * frame record; its tasks' lists come to sList. */
#include <stdlib.h>
#include <string.h> /* system headers come before common.h, whose port.h renames some C library functions */

#include "common.h"

#include "game.h"
#include "game_vars.h"
#include "move_set.h"
#include "move_viewer_game.h"
#ifdef TD_GAME_TRACE
#include "game_trace.h"
#endif

/* ---- The game's variables and functions this file uses (the PC types of their definitions) ---- */

extern s16 D_8002EEC4;   /* func_80001260's first time still to come */
extern s16 D_8002EEC6;   /* buildSceneSetupDisplayList clears the picture in the next frame's first task */
extern s16 D_8006E440;   /* sounds of the animations' events are played */
extern u8 *D_80046858;   /* the pool of work blocks */
extern void *D_800445A0, *D_800445A4, *D_800445A8; /* a task's stack, yield and output buffers */
extern u8 D_80046768[];  /* the render queue: the render lists' done messages go there */
extern s32 D_8007E228;   /* the segment-1 block, a handle */
extern u8 D_800651A0[];  /* each slot's 23 objects, 0x13C4 bytes a slot */
extern s16 D_80030570[]; /* each move-table entry's first index in an animation list */
extern u16 *D_80038A64[]; /* the character banks: bank b's list of profiles, entry e for character (b << 8) | (e + 1) */
typedef struct {
    s16 frames;
    s16 b;
} AnimFrames;
extern AnimFrames D_8006A2B2[]; /* each animation's frame count, by animation id less 0xE39 (func_80008574) */
/* A slot's 23 body parts after its last pose, as poseEntityAtAnimFrame.c's Bone8CE8 (0x7C bytes): every part but the
 * root (0) and the hair (20) has a point of itself at +0x54 (x, y, z) in the game's terms, the terms of the
 * position. */
typedef struct {
    u8 pad0[0x54];
    f32 x;
    f32 y;
    f32 z;
    u8 pad60[0x1C];
} BodyPart;
_Static_assert(sizeof(BodyPart) == 0x7C, "a body part's record is 0x7C bytes");
extern BodyPart D_80070C40[][23];

void func_80001260(void);
void func_80008810(void);
void func_8000C91C(s16 slot, u16 character, s16 look, s16 head, s32 colour, s8 colour2, s8 colour3);
void func_8000CFD4(s16 slot, u32 character, s16 look, s16 head, s32 colour, s8 colour2, s8 colour3);
void func_8000C1B8(s16 slot, s16 step);
void func_8000D238(s16 slot, s8 group);
void poseEntityAtAnimFrame(s16 slot, s16 anim, s16 frame, void *pos, f32 *look, u8 flags);
void func_8000CD18(s32 slot, f32 low, f32 high);
void func_800018C4(void *objects, f32 *light, u8 scale, u8 ambient);
void setCameraView(void *record, f32 fov, f32 aspect, f32 near, f32 far, f32 scale, f32 eyeX, f32 eyeY, f32 eyeZ,
                   f32 atX, f32 atY, f32 atZ);
void func_80001EA8(s32 sort);
void *func_8002B7E0(s32 character, u32 costume);
void buildWrestlerNameRecord(s32 character, s32 costume, u8 *out);
s32 func_8002B750(void);
void *allocateHeap(u32 bytes);
/* The game's sine and cosine (port.h names them n64_sinf and n64_cosf), which the camera and the placement use. */
f32 sinf(f32 angle);
f32 cosf(f32 angle);

#define ANIM_BASE 0x110B /* func_800D5438 adds it to an animation list's value */
#define ANIM_FIRST 0xE39 /* the animations' ids */
#define ANIM_END 0x1DEA
#define HIPS 1           /* the body part the placement goes by */
#define STAND_INS 2
#define GROUP_SHOWN 0    /* the draw group the menus give a wrestler they show (func_800BF65C) */
#define GROUP_HIDDEN 0x80
#define FULL_TURN 4096.0f

/* ---- The viewer's memory (port_heap_divert) ---- */

/* A block of the viewer's memory: a header, then the block that allocateHeap returns, in the game's 16-byte units. */
typedef struct ViewerBlock {
    struct ViewerBlock *next;
    uint32_t size; /* bytes after the header */
    uint32_t used;
} ViewerBlock;
_Static_assert(sizeof(ViewerBlock) == 16, "the header keeps the block on a 16-byte boundary");

static ViewerBlock *sBlocks;

/* As port_heap_alloc: zeros, rounded up to whole 16-byte units. A free block of the same size is taken again. */
static void *viewer_alloc(void *user, uint32_t bytes) {
    uint32_t size = ((bytes + 15) & ~15u) != 0 ? (bytes + 15) & ~15u : 16;
    ViewerBlock *b;

    (void)user;
    for (b = sBlocks; b != NULL; b = b->next) {
        if (!b->used && b->size == size) {
            memset(b + 1, 0, size);
            b->used = 1;
            return b + 1;
        }
    }
    b = calloc(1, sizeof(ViewerBlock) + size);
    if (b == NULL) {
        port_fatal("Move Viewer: no memory for a block of 0x%X bytes", bytes);
    }
    b->size = size;
    b->used = 1;
    b->next = sBlocks;
    sBlocks = b;
    return b + 1;
}

static void viewer_release(void *user, void *block) {
    ViewerBlock *b;

    (void)user;
    for (b = sBlocks; b != NULL; b = b->next) {
        if ((void *)(b + 1) == block && b->used) {
            b->used = 0;
            return;
        }
    }
    port_fatal("Move Viewer: game code freed %p, which is not a block of the viewer's", block);
}

static const PortHeapDivert sDivert = { viewer_alloc, viewer_release, NULL };

/* ---- The picture's list (port_gfx_divert) ---- */

static Gfx *sList;
static uint32_t sListCount;
static uint32_t sListCap;

static void add_list(void *user, const struct Gfx *list, uint32_t count) {
    (void)user;
    if (sListCount + count > sListCap) {
        uint32_t cap = sListCap != 0 ? sListCap : 1024;
        Gfx *grown;

        while (cap < sListCount + count) {
            cap *= 2;
        }
        grown = realloc(sList, cap * sizeof(Gfx));
        if (grown == NULL) {
            port_fatal("Move Viewer: no memory for a list of %u commands", cap);
        }
        sList = grown;
        sListCap = cap;
    }
    memcpy(sList + sListCount, list, count * sizeof(Gfx));
    sListCount += count;
}

/* ---- The copy of main's variables ---- */

typedef struct {
    uint8_t *data;
    size_t size;
} Range;

/* The ranges of a set of sections, sorted by address, with ranges that overlap or touch made one. */
typedef struct {
    Range *ranges;
    uint32_t count;
    size_t bytes;
} RangeSet;

static void range_add(RangeSet *set, void *data, size_t size, uint32_t *cap) {
    if (data == NULL || size == 0) {
        return;
    }
    if (set->count == *cap) {
        *cap = *cap != 0 ? *cap * 2 : 256;
        set->ranges = realloc(set->ranges, *cap * sizeof(Range));
        if (set->ranges == NULL) {
            port_fatal("Move Viewer: no memory for the list of the game's variables");
        }
    }
    set->ranges[set->count].data = data;
    set->ranges[set->count].size = size;
    set->count++;
}

static int range_order(const void *a, const void *b) {
    uintptr_t x = (uintptr_t)((const Range *)a)->data;
    uintptr_t y = (uintptr_t)((const Range *)b)->data;

    return x < y ? -1 : x > y;
}

/* Every variable of the sections of overlay `overlay` (0: main), or of both overlays for -1. */
static void range_find(RangeSet *set, int overlay) {
    uint32_t cap = 0;
    uint32_t i;
    uint32_t j;
    uint32_t n;

    for (i = 0; i < GAME_VAR_SECTIONS; i++) {
        const GameVarSection *sec = &game_var_sections[i];

        if (overlay >= 0 ? sec->overlay != overlay : sec->overlay == 0) {
            continue;
        }
        range_add(set, sec->block, sec->size, &cap);
        for (j = 0; j < sec->own_count; j++) {
            range_add(set, sec->own[j].data, sec->own[j].size, &cap);
        }
        for (j = 0; j < sec->fill_count; j++) {
            range_add(set, sec->fills[j].data, (size_t)sec->fills[j].count * sec->fills[j].pc_size, &cap);
        }
        for (j = 0; j < sec->gfx_count; j++) {
            range_add(set, sec->gfx[j].data, (size_t)sec->gfx[j].count * sizeof(Gfx), &cap);
        }
    }
    qsort(set->ranges, set->count, sizeof(Range), range_order);
    for (i = 0, n = 0; i < set->count; i++) {
        Range r = set->ranges[i];

        if (n > 0 && r.data <= set->ranges[n - 1].data + set->ranges[n - 1].size) {
            Range *last = &set->ranges[n - 1];
            uint8_t *end = r.data + r.size;

            if (end > last->data + last->size) {
                last->size = (size_t)(end - last->data);
            }
        } else {
            set->ranges[n++] = r;
        }
    }
    set->count = n;
    set->bytes = 0;
    for (i = 0; i < set->count; i++) {
        set->bytes += set->ranges[i].size;
    }
}

static void range_save(const RangeSet *set, uint8_t *to) {
    uint32_t i;

    for (i = 0; i < set->count; i++) {
        memcpy(to, set->ranges[i].data, set->ranges[i].size);
        to += set->ranges[i].size;
    }
}

static void range_restore(const RangeSet *set, const uint8_t *from) {
    uint32_t i;

    for (i = 0; i < set->count; i++) {
        memcpy(set->ranges[i].data, from, set->ranges[i].size);
        from += set->ranges[i].size;
    }
}

static RangeSet sMain;  /* main's variables */
static uint8_t *sMine;  /* the viewer's copy of them */
static uint8_t *sAside; /* the game's, while the viewer's is in */
static int sMade;       /* the copy has been made */
static const char *sWhyNot = "it has not been asked for yet";

/* Where the variable at address p lies in the viewer's copy; NULL for an address outside main's variables. */
static const void *mine(const void *p) {
    const uint8_t *at = p;
    uint8_t *copy = sMine;
    uint32_t i;

    for (i = 0; i < sMain.count; i++) {
        if (at >= sMain.ranges[i].data && at < sMain.ranges[i].data + sMain.ranges[i].size) {
            return copy + (at - sMain.ranges[i].data);
        }
        copy += sMain.ranges[i].size;
    }
    return NULL;
}

/* ---- The picture's list, made to read the viewer's variables ---- */

/* Fast3D reads a list's matrices, vertices and textures from memory when it draws the list, in the window's frame,
 * after the viewer has put the game's variables back. So every address in the picture's lists that names one of main's
 * variables (the camera's matrix D_80048288, for one) is turned into the same place in the viewer's copy, sMine, which
 * holds the viewer's values until the next pass. The picture's own list (sList) is the viewer's and is changed in
 * place; a list it calls is copied if it, or a list it calls, holds such an address, and the copy is called instead.
 * Odd addresses are segment addresses (Fast3D's SegAddr), not pointers, and are left as they are. */

#define LIST_MAX 0x40000 /* commands: a list that does not end within this many is not followed */

typedef struct {
    const Gfx *from;
    const Gfx *to;
} ListMove;
static ListMove *sMoves;   /* the lists looked at in this pass, and what is called in their place */
static uint32_t sMoveCount;
static uint32_t sMoveCap;
static Gfx **sCopies;      /* the copies made in this pass */
static uint32_t sCopyCount;
static uint32_t sCopyCap;

static int in_main(uintptr_t p) {
    return p != 0 && (p & 1) == 0 && mine((const void *)p) != NULL;
}

/* What command c's second word holds: 0 a value, 1 the address of data, 2 the address of a list. A G_RDPHALF_1 holds
 * the list that the G_BRANCH_Z after it may jump to. */
static int operand(const Gfx *c, const Gfx *next) {
    switch ((c->w0 >> 24) & 0xFF) {
    case 0x01: /* G_VTX */
    case 0xDA: /* G_MTX */
    case 0xDC: /* G_MOVEMEM */
    case 0xFD: /* G_SETTIMG */
    case 0xFE: /* G_SETZIMG */
    case 0xFF: /* G_SETCIMG */
        return 1;
    case 0xDB: /* G_MOVEWORD: a segment's base */
        return ((c->w0 >> 16) & 0xFF) == 6 ? 1 : 0;
    case 0xDE: /* G_DL */
        return 2;
    case 0xE1: /* G_RDPHALF_1 */
        return next != NULL && ((next->w0 >> 24) & 0xFF) == 0x04 ? 2 : 0;
    default:
        return 0;
    }
}

static void *grow(void *array, uint32_t *cap, size_t size) {
    uint32_t want = *cap != 0 ? *cap * 2 : 64;
    void *grown = realloc(array, want * size);

    if (grown == NULL) {
        port_fatal("Move Viewer: no memory for the picture's lists");
    }
    *cap = want;
    return grown;
}

static const Gfx *move_list(const Gfx *list, int depth);

/* Changes the second words of commands[0 .. n - 1] as the header comment says. */
static void move_commands(Gfx *commands, uint32_t n, int depth) {
    uint32_t i;

    for (i = 0; i < n; i++) {
        int kind = operand(&commands[i], i + 1 < n ? &commands[i + 1] : NULL);

        if (kind == 1 && in_main(commands[i].w1)) {
            commands[i].w1 = (uintptr_t)mine((const void *)commands[i].w1);
        } else if (kind == 2 && commands[i].w1 != 0 && (commands[i].w1 & 1) == 0) {
            commands[i].w1 = (uintptr_t)move_list((const Gfx *)commands[i].w1, depth + 1);
        }
    }
}

/* The list to call in place of `list`: itself, or a copy that reads the viewer's variables. */
static const Gfx *move_list(const Gfx *list, int depth) {
    const Gfx *src;
    uint32_t at;
    uint32_t n;
    uint32_t i;
    int change;
    Gfx *copy;

    for (i = 0; i < sMoveCount; i++) {
        if (sMoves[i].from == list) {
            return sMoves[i].to;
        }
    }
    if (depth > 32) {
        return list;
    }
    /* Remembered before its calls are looked at, so a list that calls itself is left as it is. */
    if (sMoveCount == sMoveCap) {
        sMoves = grow(sMoves, &sMoveCap, sizeof(ListMove));
    }
    at = sMoveCount++;
    sMoves[at].from = list;
    sMoves[at].to = list;
    src = in_main((uintptr_t)list) ? mine(list) : list;
    for (n = 0; n < LIST_MAX; n++) {
        uint32_t op = (src[n].w0 >> 24) & 0xFF;

        if (op == 0xDF || (op == 0xDE && ((src[n].w0 >> 16) & 0xFF) == 1)) { /* G_ENDDL, or a G_DL that jumps */
            n++;
            break;
        }
    }
    if (n >= LIST_MAX) {
        return list;
    }
    change = src != list;
    for (i = 0; i < n && !change; i++) {
        int kind = operand(&src[i], i + 1 < n ? &src[i + 1] : NULL);

        if (kind == 1) {
            change = in_main(src[i].w1);
        } else if (kind == 2 && src[i].w1 != 0 && (src[i].w1 & 1) == 0) {
            change = move_list((const Gfx *)src[i].w1, depth + 1) != (const Gfx *)src[i].w1;
        }
    }
    if (!change) {
        return list;
    }
    copy = malloc(n * sizeof(Gfx));
    if (copy == NULL) {
        port_fatal("Move Viewer: no memory for a copy of a list of %u commands", n);
    }
    memcpy(copy, src, n * sizeof(Gfx));
    if (sCopyCount == sCopyCap) {
        sCopies = grow(sCopies, &sCopyCap, sizeof(Gfx *));
    }
    sCopies[sCopyCount++] = copy;
    sMoves[at].to = copy;
    move_commands(copy, n, depth);
    return copy;
}

/* Makes sList read the viewer's variables, after the pass that made it, and ends it. */
static void move_picture(void) {
    uint32_t i;

    for (i = 0; i < sCopyCount; i++) {
        free(sCopies[i]);
    }
    sCopyCount = 0;
    sMoveCount = 0;
    move_commands(sList, sListCount, 0);
    add_list(NULL, &(const Gfx){ 0xDF000000u, 0 }, 1); /* G_ENDDL */
}

static void switches(int on) {
    port_heap_divert(on ? &sDivert : NULL);
    port_slots_from_top(on);
    port_gfx_divert(on ? add_list : NULL, NULL);
    port_res_quiet(on);
#ifdef TD_GAME_TRACE
    game_trace_pause(on); /* the trace build notes the game's run, and this is not part of it */
#endif
}

static void enter(void) {
    range_save(&sMain, sAside);
    range_restore(&sMain, sMine);
    switches(1);
}

static void leave(void) {
    switches(0);
    range_save(&sMain, sMine);
    range_restore(&sMain, sAside);
}

/* ---- The check of a debug build: a pass leaves the game's variables as they were ---- */

#ifndef NDEBUG
static RangeSet sOverlays;   /* both overlays' variables */
static uint8_t *sCheckMain;  /* main's and the overlays' before the pass */
static uint8_t *sCheckOverlays;

/* The game variable at address p, for the message: its section and its offset there. */
static void check_fail(const char *what, const uint8_t *p) {
    uint32_t i;

    for (i = 0; i < GAME_VAR_SECTIONS; i++) {
        const GameVarSection *sec = &game_var_sections[i];
        uint32_t j;

        if (p >= sec->block && p < sec->block + sec->size) {
            port_fatal("Move Viewer: %s changed at %s + 0x%X (N64 0x%08X)", what, sec->name,
                       (unsigned)(p - sec->block), (unsigned)(sec->vram + (p - sec->block)));
        }
        for (j = 0; j < sec->own_count; j++) {
            if (p >= sec->own[j].data && p < sec->own[j].data + sec->own[j].size) {
                port_fatal("Move Viewer: %s changed in %s + 0x%X", what, sec->own[j].name,
                           (unsigned)(p - sec->own[j].data));
            }
        }
    }
    port_fatal("Move Viewer: %s changed at %p", what, (const void *)p);
}

static void check_set(const RangeSet *set, const uint8_t *before, const char *what) {
    uint32_t i;

    for (i = 0; i < set->count; i++) {
        if (memcmp(set->ranges[i].data, before, set->ranges[i].size) != 0) {
            size_t k = 0;

            while (set->ranges[i].data[k] == before[k]) {
                k++;
            }
            check_fail(what, set->ranges[i].data + k);
        }
        before += set->ranges[i].size;
    }
}

static void check_before(void) {
    if (sCheckMain == NULL) {
        range_find(&sOverlays, -1);
        sCheckMain = malloc(sMain.bytes);
        sCheckOverlays = malloc(sOverlays.bytes);
        if (sCheckMain == NULL || sCheckOverlays == NULL) {
            port_fatal("Move Viewer: no memory for the check of the game's variables");
        }
    }
    range_save(&sMain, sCheckMain);
    range_save(&sOverlays, sCheckOverlays);
}

static void check_after(void) {
    check_set(&sMain, sCheckMain, "a variable of main");
    check_set(&sOverlays, sCheckOverlays, "an overlay's variable");
}
#else
static void check_before(void) {
}
static void check_after(void) {
}
#endif

/* ---- The two stand-ins ---- */

/* The two stand-ins, the same whatever the profile, since who plays a move does not change it: AKI man (character
 * 0x601) in his first costume, and THQ man, his second. Built at the first picture. */
typedef struct {
    uint16_t character;
    int costume;
    int built;
} Model;

static Model sModel[STAND_INS] = { { 0x601, 0, 0 }, { 0x601, 1, 0 } };

/* The frame record of the viewer's pictures, laid out as the frame record of the game's (func_80002CC4.c's Task2CC4 and
 * buildSceneSetupDisplayList.c's Obj2664): the two framebuffers' handles, then the perspective's norm, which
 * setCameraView writes. */
typedef struct {
    u32 fb0;
    u32 fb1;
    u16 norm;
    u16 clear;
} ViewerFrame;
static ViewerFrame sFrame;
/* The colour image the list names. Fast3D draws into the viewer's framebuffer and never into this memory; it only has
 * to be a real address, not the depth image's (a fill into the depth image is a depth clear for Fast3D). */
static u64 sImage[2];

static void build_model(int k) {
    u8 *costume = func_8002B7E0(sModel[k].character, (u32)sModel[k].costume);

    func_8000D238((s16)k, (s8)GROUP_HIDDEN);
    func_8000CFD4((s16)k, sModel[k].character, costume[0x25], costume[0x24], costume[0x26], (s8)costume[0x27],
                  (s8)costume[0x28]);
    func_8000C1B8((s16)k, 1);
    func_8000C1B8((s16)k, 0);
    sModel[k].built = 1;
}

static int make_world(void) {
    uint32_t *tables[2];
    s32 segment;
    int i;

#ifdef TD_ORDER_CHECK
    /* The byte-order check follows the widths the game's code writes in memory, and the swaps of the copy are not game
     * code: the check would take the viewer's values for the game's. */
    sWhyNot = "this build checks byte order";
    return 0;
#endif
    if (D_800482E0 == NULL || D_800482E4 == NULL) {
        sWhyNot = "the game has not read its resource table yet";
        return 0;
    }
    if (D_8007E228 == 0) {
        sWhyNot = "the game has not started drawing yet";
        return 0;
    }
    range_find(&sMain, 0);
    sMine = malloc(sMain.bytes);
    sAside = malloc(sMain.bytes);
    if (sMine == NULL || sAside == NULL) {
        port_fatal("Move Viewer: no memory for a copy of the game's variables (%zu bytes)", sMain.bytes);
    }
    check_before();
    tables[0] = D_800482E0;
    tables[1] = D_800482E4;
    segment = D_8007E228;
    range_save(&sMain, sAside);
    switches(1);
    game_vars_load(0);
    D_800482E0 = tables[0];
    D_800482E4 = tables[1];
    D_8007E228 = segment;
    /* What func_80001260 does the first time and the viewer needs, as its PC code does it: the three blocks a task
     * names (its stack, yield and output buffers, which the port never uses but submitGraphicsTask writes into the
     * task), the four render-list records, and the pool of work blocks. The rest of that first time is the render
     * thread, the queues and the screen, which are the game's. */
    D_8002EEC4 = 0;
    D_800445A0 = allocateHeap(0x400);
    D_800445A4 = allocateHeap(0xC00);
    D_800445A8 = allocateHeap(0x10008);
    for (i = 0; i < 4; i++) {
        Nw2RenderList *rl = allocateHeap(sizeof(Nw2RenderList));

        D_80044590[i] = rl;
        rl->done.type = 2;
        rl->sc.msgQ = D_80046768;
        rl->sc.msg = PTR_TO_SLOT(&rl->done);
    }
    D_80046858 = allocateHeap(0x17000);
    func_80001260();
    func_80008810();
    D_8006E440 = 0;
    /* The costume records (D_8003A594), which the game builds the first time its menus need them: from the name
     * tables, so the viewer's are the default costumes, with the colours of the port's Costume Colours window
     * (port_costume_ramp, which game code asks while it colours a model). */
    func_8002B750();
    for (i = 0; i < 3; i++) {
        D_8002EEB0[i] = sImage;
    }
    for (i = 0; i < STAND_INS; i++) {
        func_8000C91C((s16)i, 1, 0, 0, 0, 0, 0);
        func_8000D238((s16)i, (s8)GROUP_HIDDEN);
    }
    switches(0);
    range_save(&sMain, sMine);
    range_restore(&sMain, sAside);
    check_after();
    sMade = 1;
    sWhyNot = NULL;
    return 1;
}

const char *move_viewer_unavailable(void) {
    return sMade ? NULL : sWhyNot;
}

/* ---- Posing ---- */

/* Where stand-in k stands: x, y and z, then the way it faces, as poseEntityAtAnimFrame reads them. */
typedef struct {
    f32 x;
    f32 y;
    f32 z;
    s32 heading;
} Stand;
_Static_assert(sizeof(Stand) == 16, "poseEntityAtAnimFrame reads three floats and the facing after them");

static int frames_of(uint16_t anim) {
    return anim >= ANIM_FIRST && anim < ANIM_END ? D_8006A2B2[anim - ANIM_FIRST].frames : 0;
}

/* Poses stand-in k at frame `frame` of `anim`, standing at *at. The stream decodes the next frame at each call, and
 * starts over at frame 0 (and at any new animation), so it is taken through the frames before `frame` first. Asked
 * for the frame it shows, poseEntityAtAnimFrame decodes nothing and only moves the body to *at. */
static void pose(int k, uint16_t anim, int frame, Stand *at) {
    int n = frames_of(anim);
    int shown = D_800706A8[k].anim == (s16)anim ? D_800706A8[k].frame : -1;
    int f;

    if (frame >= n) {
        frame = n - 1;
    }
    if (frame < 0) {
        frame = 0;
    }
    if (shown < 0 || frame < shown) {
        f = 0;
    } else {
        f = shown + 1;
    }
    for (; f < frame; f++) {
        poseEntityAtAnimFrame((s16)k, (s16)anim, (s16)f, at, NULL, 0);
    }
    poseEntityAtAnimFrame((s16)k, (s16)anim, (s16)frame, at, NULL, 0);
}

/* Stand-in k's hips, less where it stands: x and z. */
static void hips_from(int k, const Stand *at, f32 out[2]) {
    out[0] = D_80070C40[k][HIPS].x - at->x;
    out[1] = D_80070C40[k][HIPS].z - at->z;
}

/* The point `forward` along the way `heading` faces and `side` across it, in the game's terms (0 faces +z, 0x400
 * +x). */
static void ahead(s32 heading, f32 forward, f32 side, f32 out[2]) {
    f32 a = (f32)heading * (2.0f * 3.14159265f / FULL_TURN);

    out[0] = forward * sinf(a) + side * cosf(a);
    out[1] = forward * cosf(a) - side * sinf(a);
}

/* What the stand-ins played last, and where they stood when it started. */
typedef struct {
    uint16_t anim[2];
    MoveViewerPlace place;
    Stand start[2];   /* where each stood at frame 0 */
    f32 centre[2];    /* between the two's hips at frame 0 */
} Step;
static Step sStep;

static int same_place(const MoveViewerPlace *a, const MoveViewerPlace *b) {
    return a->by_hips == b->by_hips && a->forward == b->forward && a->side == b->side && a->turn == b->turn &&
           a->rise == b->rise;
}

/* At the start of new animations: the doer's hips over the middle (0, 0) at frame 0, facing +x... (heading 0x400),
 * and the receiver where `place` puts it. */
static void start_step(const MoveViewerScene *s, int pair) {
    Stand at;
    f32 doer[2];
    f32 recv[2];
    f32 rel[2];

    memset(&sStep, 0, sizeof(sStep));
    sStep.anim[0] = s->anim[0];
    sStep.anim[1] = pair ? s->anim[1] : 0;
    sStep.place = s->place;
    memset(&at, 0, sizeof(at));
    at.heading = 0x400;
    pose(0, s->anim[0], 0, &at);
    hips_from(0, &at, doer);
    sStep.start[0] = at;
    sStep.start[0].x = -doer[0];
    sStep.start[0].z = -doer[1];
    sStep.centre[0] = 0.0f;
    sStep.centre[1] = 0.0f;
    if (!pair) {
        return;
    }
    memset(&at, 0, sizeof(at));
    at.heading = (0x400 + s->place.turn) & 0xFFF;
    pose(1, s->anim[1], 0, &at);
    hips_from(1, &at, recv);
    ahead(0x400, s->place.forward, s->place.side, rel);
    sStep.start[1] = at;
    sStep.start[1].y = s->place.rise;
    if (s->place.by_hips) {
        sStep.start[1].x = rel[0] - recv[0];
        sStep.start[1].z = rel[1] - recv[1];
    } else {
        sStep.start[1].x = sStep.start[0].x + rel[0];
        sStep.start[1].z = sStep.start[0].z + rel[1];
    }
    sStep.centre[0] = (sStep.start[1].x + recv[0]) * 0.5f;
    sStep.centre[1] = (sStep.start[1].z + recv[1]) * 0.5f;
}

static void light(int k, const f32 eye[3], const f32 target[3]) {
    f32 dir[3];

    /* From above, on the camera's side, as the menus' light comes from above and round the wrestler. */
    dir[0] = eye[0] - target[0];
    dir[1] = 1000.0f;
    dir[2] = eye[2] - target[2];
    func_800018C4(D_800651A0 + k * 0x13C4, dir, 0xFF, 0x80);
}

const void *move_viewer_draw(const MoveViewerScene *s, uint32_t *count) {
    int pair = s->anim[1] >= ANIM_FIRST && s->anim[1] < ANIM_END;
    Stand at[2];
    f32 shift[2] = { 0.0f, 0.0f };
    f32 eye[3];
    f32 target[3];
    f32 turn;
    f32 tilt;
    int k;

    *count = 0;
    if (!sMade && !make_world()) {
        return NULL;
    }
    if (s->anim[0] < ANIM_FIRST || s->anim[0] >= ANIM_END) {
        return NULL;
    }
    check_before();
    enter();
    for (k = 0; k < STAND_INS; k++) {
        if (!sModel[k].built) {
            build_model(k);
            sStep.anim[0] = 0; /* placed afresh, with the model's own hips */
        }
    }
    if (sStep.anim[0] != s->anim[0] || sStep.anim[1] != (pair ? s->anim[1] : 0) ||
        !same_place(&sStep.place, &s->place)) {
        start_step(s, pair);
    }
    /* The doer first; with keep_in_place, both are moved so that its hips stay over the middle. */
    at[0] = sStep.start[0];
    pose(0, s->anim[0], s->frame[0], &at[0]);
    if (s->keep_in_place) {
        shift[0] = -D_80070C40[0][HIPS].x;
        shift[1] = -D_80070C40[0][HIPS].z;
        at[0].x += shift[0];
        at[0].z += shift[1];
        pose(0, s->anim[0], s->frame[0], &at[0]);
    }
    func_8000D238(0, GROUP_SHOWN);
    func_8000CD18(0, 0.0f, 0.0f);
    if (pair) {
        at[1] = sStep.start[1];
        at[1].x += shift[0];
        at[1].z += shift[1];
        pose(1, s->anim[1], s->frame[1], &at[1]);
        func_8000D238(1, GROUP_SHOWN);
        func_8000CD18(1, 0.0f, 0.0f);
    } else {
        func_8000D238(1, (s8)GROUP_HIDDEN);
    }
    /* The camera, in the game's terms; the picture's x runs the other way (poseEntityAtAnimFrame turns x over), so the
     * camera gets -x. */
    turn = s->view.turn * (3.14159265f / 180.0f);
    tilt = s->view.tilt * (3.14159265f / 180.0f);
    target[0] = sStep.centre[0];
    target[1] = s->view.height;
    target[2] = sStep.centre[1];
    eye[0] = target[0] + s->view.distance * sinf(turn) * cosf(tilt);
    eye[1] = target[1] + s->view.distance * sinf(tilt);
    eye[2] = target[2] + s->view.distance * cosf(turn) * cosf(tilt);
    setCameraView(&sFrame, s->view.fov, 4.0f / 3.0f, 100.0f, 6000.0f, 1.0f, -eye[0], eye[1], eye[2], -target[0],
                  target[1], target[2]);
    {
        f32 eyeR[3] = { -eye[0], eye[1], eye[2] };
        f32 targetR[3] = { -target[0], target[1], target[2] };

        light(0, eyeR, targetR);
        if (pair) {
            light(1, eyeR, targetR);
        }
    }
    func_80001EA8(1);
    sListCount = 0;
    D_8002EEC6 = 1; /* the black clear, in the first task */
    D_800467FC = &sFrame;
    port_render_frame();
    leave();
    check_after();
    if (sListCount == 0) {
        return NULL;
    }
    move_picture();
    *count = sListCount;
    return sList;
}

/* ---- The profile's tables ---- */

static uint8_t *sTable;   /* the loaded move table */
static int32_t sTableSize;
static s16 *sList16;      /* the loaded animation list */
static int32_t sList16Size;
static uint16_t sProfile;
static uint32_t sProfileChanges; /* move_set_changes() when sProfile's tables were loaded */

/* Loads resource id into a buffer of the viewer's (malloc), inside the viewer's copy of main's variables. */
static uint8_t *load(uint32_t id, int32_t *size) {
    ResDesc desc;
    uint8_t *buf;

    lookupResourceDescriptor(&desc, id);
    buf = malloc(desc.size > 0 ? (size_t)desc.size : 1);
    if (buf == NULL) {
        port_fatal("Move Viewer: no memory for resource 0x%X", id);
    }
    func_80003684(&desc, (s32)id, buf);
    *size = desc.size;
    return buf;
}

int move_viewer_load_profile(uint16_t profile) {
    if (profile < MOVE_VIEWER_FIRST_PROFILE || profile > MOVE_VIEWER_LAST_PROFILE ||
        (profile - MOVE_VIEWER_FIRST_PROFILE) % 3 != 0) {
        return 0;
    }
    if (profile == sProfile && sTable != NULL &&
        (move_set_slot_of_profile(profile) < 0 || sProfileChanges == move_set_changes())) {
        return 1;
    }
    if (!sMade && !make_world()) {
        return 0;
    }
    free(sTable);
    free(sList16);
    check_before();
    enter();
    sTable = load(profile + 1u, &sTableSize);
    sList16 = (s16 *)load(profile + 2u, &sList16Size);
    leave();
    check_after();
    sProfile = profile;
    sProfileChanges = move_set_changes();
    return 1;
}

int move_viewer_entry_filled(int entry) {
    int i;

    if (sTable == NULL || entry < 0 || (entry + 1) * 0x18 > sTableSize) {
        return 0;
    }
    for (i = 0; i < 0x18; i++) {
        if (sTable[entry * 0x18 + i] != 0) {
            return 1;
        }
    }
    return 0;
}

int move_viewer_entry_words(int entry, uint32_t words[6]) {
    if (!move_viewer_entry_filled(entry)) {
        return 0;
    }
    memcpy(words, sTable + entry * 0x18, 0x18); /* the game's loader has put them in the PC's order (res_convert) */
    return 1;
}

static uint16_t (*sMoveIds)[MOVE_VIEWER_SLOTS];
static uint32_t sMoveIdsChanges; /* move_set_changes() when the edited profiles' rows were read */

/* Reads row p of sMoveIds: the move ids of profile MOVE_VIEWER_FIRST_PROFILE + 3 * p. */
static void read_move_ids(int p) {
    int32_t size;
    uint32_t *words;
    int e;

    check_before();
    enter();
    words = (uint32_t *)load(MOVE_VIEWER_FIRST_PROFILE + 3u * (uint32_t)p + 1u, &size);
    leave();
    check_after();
    for (e = 0; e < MOVE_VIEWER_SLOTS; e++) {
        const uint32_t *w = words + e * 6;
        int any = (e + 1) * 0x18 <= size && (w[0] | w[1] | w[2] | w[3] | w[4] | w[5]) != 0;

        sMoveIds[p][e] = any ? (uint16_t)((w[5] >> 5) & 0xFFF) : MOVE_VIEWER_NO_MOVE;
    }
    free(words);
}

const uint16_t (*move_viewer_move_ids(void))[MOVE_VIEWER_SLOTS] {
    int p;

    if (sMoveIds == NULL) {
        if (!sMade && !make_world()) {
            return NULL;
        }
        sMoveIds = malloc(sizeof(uint16_t) * MOVE_VIEWER_PROFILES * MOVE_VIEWER_SLOTS);
        if (sMoveIds == NULL) {
            port_fatal("Move Viewer: no memory for the move ids");
        }
        for (p = 0; p < MOVE_VIEWER_PROFILES; p++) {
            read_move_ids(p);
        }
        sMoveIdsChanges = move_set_changes();
    } else if (sMoveIdsChanges != move_set_changes()) {
        for (p = 0; p < MOVE_SET_SLOTS; p++) {
            read_move_ids((int)(move_set_profile(p) - MOVE_VIEWER_FIRST_PROFILE) / 3);
        }
        sMoveIdsChanges = move_set_changes();
    }
    return (const uint16_t (*)[MOVE_VIEWER_SLOTS])sMoveIds;
}

int move_viewer_entry_animations(int entry, uint16_t *ids, int max) {
    int values = sList16Size / 2;
    int first;
    int end;
    int n = 0;
    int i;

    if (sList16 == NULL || entry < 0 || entry >= MOVE_VIEWER_SLOTS) {
        return 0;
    }
    first = D_80030570[entry];
    end = entry + 1 < MOVE_VIEWER_SLOTS ? D_80030570[entry + 1] : values;
    for (i = first; i < end && i < values; i++) {
        int id = sList16[i] + ANIM_BASE;

        if (id < ANIM_FIRST || id >= ANIM_END) {
            continue; /* not an animation the game could play */
        }
        if (n < max) {
            ids[n] = (uint16_t)id;
        }
        n++;
    }
    return n;
}

int move_viewer_animation_frames(uint16_t anim) {
    const AnimFrames *f;

    if (!sMade || anim < ANIM_FIRST || anim >= ANIM_END) {
        return 0;
    }
    f = mine(&D_8006A2B2[anim - ANIM_FIRST]);
    return f != NULL ? f->frames : 0;
}

/* ---- Characters ---- */

/* A big-endian value of the ROM. */
static uint32_t rom_value(uint32_t at, int bytes) {
    uint8_t b[4];
    uint32_t v = 0;
    int i;

    port_rom_read(b, at, (uint32_t)bytes);
    for (i = 0; i < bytes; i++) {
        v = v << 8 | b[i];
    }
    return v;
}

static MoveViewerCharacter *sCharacters;
static int sCharacterCount;

const MoveViewerCharacter *move_viewer_characters(int *count) {
    /* D_80038A64 (ROM 0x39664) holds the addresses of the banks' lists of profiles, which lie before it in the ROM's
     * main data, one after another: each runs up to the next one, the last up to the table itself. Entry e of bank b
     * is character (b << 8) | (e + 1) (func_800C33F4). */
    const uint32_t table = 0x39664;
    const uint32_t ramToRom = 0x7FFFF400;
    const int banks = 10;
    uint32_t start[11];
    int pass;
    int b;
    int i;
    int c;

    *count = 0;
    if (sCharacters == NULL) {
        if (!sMade && !make_world()) {
            return NULL;
        }
        for (b = 0; b < banks; b++) {
            start[b] = rom_value(table + 4u * (uint32_t)b, 4) - ramToRom;
        }
        start[banks] = table;
        /* Counted first, then read. */
        for (pass = 0; pass < 2; pass++) {
            int n = 0;

            for (b = 0; b < banks; b++) {
                uint32_t at;
                int e;

                for (at = start[b], e = 0; at + 2 <= start[b + 1] && e < 0xFF; at += 2, e++) {
                    uint32_t profile = rom_value(at, 2);

                    if (profile < MOVE_VIEWER_FIRST_PROFILE || profile > MOVE_VIEWER_LAST_PROFILE ||
                        (profile - MOVE_VIEWER_FIRST_PROFILE) % 3 != 0) {
                        continue;
                    }
                    if (pass == 1) {
                        sCharacters[n].id = (uint16_t)((b << 8) | (e + 1));
                        sCharacters[n].profile = (uint16_t)profile;
                    }
                    n++;
                }
            }
            if (pass == 0) {
                sCharacters = calloc((size_t)(n > 0 ? n : 1), sizeof(MoveViewerCharacter));
                if (sCharacters == NULL) {
                    port_fatal("Move Viewer: no memory for the list of characters");
                }
            }
            sCharacterCount = n;
        }
        /* The names, by the game's own code: the long name of the record buildWrestlerNameRecord makes. */
        check_before();
        enter();
        for (i = 0; i < sCharacterCount; i++) {
            for (c = 0; c < MOVE_VIEWER_COSTUMES; c++) {
                u8 record[0x2A];
                int k;

                buildWrestlerNameRecord(sCharacters[i].id, c, record);
                for (k = 0; k < 25 && record[k] != 0; k++) {
                    sCharacters[i].name[c][k] = (char)record[k];
                }
                sCharacters[i].name[c][k] = 0;
            }
        }
        leave();
        check_after();
    }
    *count = sCharacterCount;
    return sCharacters;
}
