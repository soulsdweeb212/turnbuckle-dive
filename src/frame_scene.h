/* Where everything 3D is in a frame of the game: for the pictures the window draws between two of the game's frames
 * (src/frame_blend.h). The game places every 3D thing with one matrix (gSPForceMatrix) of a work block; a block belongs
 * to a scene object, and an object may hang from another (the parts of a wrestler from its body, a hat from the head).
 * This reads them for the frame the game handed over last, by their types; the rest of the port sees only these plain
 * values. */
#ifndef TD_FRAME_SCENE_H
#define TD_FRAME_SCENE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The game's pool has 512 work blocks (func_80001694). An object is listed once, and before what hangs from it. */
#define FRAME_SCENE_BLOCKS 512
#define FRAME_SCENE_OBJECTS 1024

typedef struct {
    uint32_t object;   /* the scene object, the same number from one frame to the next */
    int parent;        /* which object of the list it hangs from, or -1 */
    float world[4][4]; /* its place, turn and size in the world: a point times the matrix */
} FrameObject;

typedef struct {
    const void *matrix; /* the matrix the frame's display list uses, if it draws the block */
    const void *mesh;   /* the first block of its chain: the blocks of a chain are parts of one mesh, whose triangles may
                         * join vertices of several parts */
    int object;         /* which object of the list it belongs to */
} FrameBlock;

typedef struct {
    float camera[4][4]; /* from the world to the picture: the camera's place and turn, then its perspective */
    int object_count;
    int block_count;
    FrameObject objects[FRAME_SCENE_OBJECTS];
    FrameBlock blocks[FRAME_SCENE_BLOCKS];
} FrameScene;

/* Reads the frame the game handed over last. Call it in the hand-off (port_present), when the frame drew something. The
 * blocks that the game left out of the list because they are outside the picture are read too: their place is known,
 * and the next frame may draw them. Left out are hidden objects, whose place may be an old one, and flat ones (the HUD,
 * the fades), which are placed straight in the picture. */
void frame_scene_read(FrameScene *out);

#ifdef __cplusplus
}
#endif

#endif
