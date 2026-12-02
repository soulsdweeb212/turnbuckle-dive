/* Reads where everything 3D is in a frame (src/frame_scene.h). It is compiled with the game's settings and includes the
 * game's headers, so it reads the records by their types. It only reads. */
#include <string.h> /* system headers come before common.h, whose port.h renames some C library functions */

#include "common.h"

#include "frame_scene.h"

extern f32 D_80048288[4][4]; /* the camera's matrix (func_800014AC); func_80001EA8 puts every 3D object through it */
extern s16 D_80047062;       /* how many chains of blocks D_80046860 holds: all of the scene's */
extern s16 D_8002EECA;       /* which of a block's two matrices the next frame uses (func_80002CC4) */

/* Where each object is in the list: 1 more than its place, found by its number (twice as many entries as objects, so a
 * search ends soon). */
#define PLACES (2 * FRAME_SCENE_OBJECTS)
static int g_places[PLACES];

/* The place in the list of the object that `handle` (port.h's PTR_TO_SLOT) stands for, which is added, after the ones it
 * hangs from, when it is not there yet; -1 for none, or when the list is full. */
static int add_object(FrameScene *out, u32 handle) {
    const Nw2SceneObj *obj = SLOT_TO_PTR(handle);
    u32 at = (handle * 0x9E3779B1u) % PLACES;
    int parent;
    FrameObject *o;

    if (obj == NULL) {
        return -1;
    }
    for (; g_places[at] != 0; at = (at + 1) % PLACES) {
        if (out->objects[g_places[at] - 1].object == handle) {
            return g_places[at] - 1;
        }
    }
    parent = add_object(out, obj->parent);
    if (out->object_count == FRAME_SCENE_OBJECTS) {
        return -1;
    }
    /* The ones it hangs from may have taken the free place found above. */
    while (g_places[at] != 0) {
        at = (at + 1) % PLACES;
    }
    o = &out->objects[out->object_count++];
    g_places[at] = out->object_count;
    o->object = handle;
    o->parent = parent;
    memcpy(o->world, obj->world, sizeof(o->world));
    return out->object_count - 1;
}

void frame_scene_read(FrameScene *out) {
    int bank = (D_8002EECA & 1) ^ 1; /* the last frame's: port_render_frame ends by changing it */
    int i;

    memcpy(out->camera, D_80048288, sizeof(out->camera));
    out->object_count = 0;
    out->block_count = 0;
    memset(g_places, 0, sizeof(g_places));
    for (i = 0; i < D_80047062; i++) {
        Nw2SceneWork *mesh = D_80046860[i];
        Nw2SceneWork *w;

        if ((((const Nw2SceneObj *)SLOT_TO_PTR(mesh->owner))->group & 0x80) != 0 || (mesh->kind & 0x80) != 0) {
            continue;
        }
        for (w = mesh; w != NULL; w = SLOT_TO_PTR(w->next)) {
            FrameBlock *b;
            int object;

            if (((const Nw2SceneObj *)SLOT_TO_PTR(w->owner))->flat != 0) {
                continue;
            }
            object = add_object(out, w->owner);
            if (object < 0 || out->block_count == FRAME_SCENE_BLOCKS) {
                return;
            }
            b = &out->blocks[out->block_count++];
            b->matrix = w->mtx[bank];
            b->mesh = mesh;
            b->object = object;
        }
    }
}
