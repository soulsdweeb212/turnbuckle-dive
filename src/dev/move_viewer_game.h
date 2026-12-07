/* The Move Viewer's scene (src/dev/move_viewer_game.c): two stand-in wrestlers, AKI man and THQ man (AKI man in his
 * other costume), that the game's own code builds, poses and draws in memory of the viewer's own, apart from the game.
 * The first (the doer) plays a move's own animations; in a grapple, a counter or a hold the second (the receiver)
 * plays the other side's. The window (src/dev/move_viewer.cpp) says what they play and how they are seen; this side
 * does it and hands back the display list of the picture. C, and C++ inside extern "C". */
#ifndef TD_MOVE_VIEWER_GAME_H
#define TD_MOVE_VIEWER_GAME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOVE_VIEWER_SLOTS 279          /* the entries of a wrestler's move table */
#define MOVE_VIEWER_LIST_VALUES 0x300  /* the values of a profile's animation list */
#define MOVE_VIEWER_FIRST_PROFILE 0x12B /* the wrestlers' profiles: 0x12B, 0x12E, ... 0x20C */
#define MOVE_VIEWER_LAST_PROFILE 0x20C
#define MOVE_VIEWER_COSTUMES 4         /* a character's costumes, 0 to 3 */

/* Where the receiver stands when the two animations start, measured in the doer's terms: `forward` along the way the
 * doer faces and `side` across it, 0x1000 to a full turn for `turn`, the receiver's facing less the doer's, and `rise`
 * how much higher it stands. With by_hips, the receiver's hips are put there from the doer's hips at the animations'
 * first frame; else its root (the point the game poses a wrestler from) from the doer's root. */
typedef struct {
    int by_hips;
    float forward;
    float side;
    int32_t turn;
    float rise;
} MoveViewerPlace;

/* What the camera does: it looks at a point `height` above the floor, between where the two stand-ins' hips are when
 * their animations start, from `distance` away, turned `turn` degrees round it (0: from the side, square to the way
 * the doer faces when the animations start) and `tilt` degrees above the floor; `fov` is the picture's height in
 * degrees. */
typedef struct {
    float turn;
    float tilt;
    float distance;
    float height;
    float fov;
} MoveViewerView;

/* One picture: the animation and frame of each stand-in (an animation of 0 leaves the receiver out), where the
 * receiver starts, and whether the doer's hips stay over the middle (keep_in_place) or the animations carry the two
 * across the floor. */
typedef struct {
    uint16_t anim[2];
    int frame[2];
    MoveViewerPlace place;
    int keep_in_place;
    MoveViewerView view;
} MoveViewerScene;

/* NULL when the scene can be made now; else why not, in a few words. */
const char *move_viewer_unavailable(void);

/* Poses the stand-ins as the scene says and builds the picture's display list: *count commands of the port's 16-byte
 * Gfx, which stay as they are until the next call. NULL (and 0) when the scene cannot be made yet. The list sets its
 * own colour image, clears the picture to black and draws; the window runs it inside a framebuffer of its own. */
const void *move_viewer_draw(const MoveViewerScene *scene, uint32_t *count);

/* Loads profile `profile`'s move table and animation list for the two functions below, and an edited move profile's
 * again whenever the Profile Move Editor has changed one since (src/move_set.h). 1 when they are there. */
int move_viewer_load_profile(uint16_t profile);
/* Whether entry `entry` of the loaded move table holds a move (its six words are not all zero). */
int move_viewer_entry_filled(int entry);
/* The six words of entry `entry` of the loaded move table, in the PC's order; 0 (and nothing written) when the entry
 * holds no move. */
int move_viewer_entry_words(int entry, uint32_t words[6]);

#define MOVE_VIEWER_PROFILES ((MOVE_VIEWER_LAST_PROFILE - MOVE_VIEWER_FIRST_PROFILE) / 3 + 1) /* 76 */
#define MOVE_VIEWER_NO_MOVE 0xFFFF
/* The move id of every entry of every profile (the game's own number for a move, the entry's nameId, the same for a
 * move whichever profile has it): [p][entry] for profile MOVE_VIEWER_FIRST_PROFILE + 3 * p, MOVE_VIEWER_NO_MOVE for an
 * entry that holds no move. Read once, the first time it is asked for (76 move tables, through the game's loader in
 * the viewer's memory), and the edited move profiles' rows again whenever the Profile Move Editor changes one
 * (src/move_set.h); NULL while the scene cannot be made. */
const uint16_t (*move_viewer_move_ids(void))[MOVE_VIEWER_SLOTS];

/* The animations the game plays for entry `entry` of the loaded profile, in order: up to max ids into ids; returns
 * how many there are (which may be more than max). */
int move_viewer_entry_animations(int entry, uint16_t *ids, int max);

/* An animation's number of frames, 0 for an id that is not an animation's. */
int move_viewer_animation_frames(uint16_t anim);

/* A character of the game's character banks: its id ((bank << 8) | number), the profile it plays with, and its name in
 * each costume as the game spells it. */
typedef struct {
    uint16_t id;
    uint16_t profile;
    char name[MOVE_VIEWER_COSTUMES][26];
} MoveViewerCharacter;

/* The characters, read once (their names by the game's own code, in the viewer's memory); NULL and 0 while the scene
 * cannot be made yet. */
const MoveViewerCharacter *move_viewer_characters(int *count);

#ifdef __cplusplus
}
#endif

#endif
