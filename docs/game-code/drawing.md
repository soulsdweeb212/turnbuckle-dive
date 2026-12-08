# Drawing

This page explains how the game builds each picture, how that picture reaches your screen on the PC, and the settings
that change how it looks.

## In short

- The game never draws pixels itself. Each frame it writes a *display list*: a list of drawing commands for the N64's
  graphics chip. On the PC, LibUltraShip's renderer, *Fast3D*, reads the same commands and draws them with OpenGL or
  DirectX.
- A 3D scene is made of *work blocks*: one block per piece of a model, such as a wrestler's forearm. Each frame the game
  poses the models, sorts the blocks from far to near, and writes their commands in that order.
- Every block belongs to a *draw group* (the arena, the ring posts, the wrestlers, the HUD, the mat). The match draws
  without a depth buffer, so the sorting alone decides what covers what.
- On the PC the game's render thread never runs. At each frame hand-off, the port runs the render thread's work
  itself (`port_render_frame`) and hands the finished list to the window.
- The window can show 60 pictures a second by drawing an extra picture between every two of the game's frames.

## Contents

1. [How the game builds a picture](#1-how-the-game-builds-a-picture)
2. [How a frame reaches the screen](#2-how-a-frame-reaches-the-screen)
3. [Draw groups and draw order](#3-draw-groups-and-draw-order)
4. [The monitors](#4-the-monitors)
5. [Textures that change in place](#5-textures-that-change-in-place)
6. [The graphics settings](#6-the-graphics-settings)
7. [60 pictures a second](#7-60-pictures-a-second)
8. [The game's functions on this page](#the-games-functions-on-this-page)

## 1. How the game builds a picture

Here is what happens for a wrestler on screen, from the start of a scene to the drawing commands. `k` is the
wrestler's *slot*, 0 to 3. Each step's function has an entry at the end of the page.

1. **A scene starts** (`func_80001260`). The first time only, the game makes four *render lists* (`D_80044590[4]`,
   room for 0x800 commands each) and a pool of 512 work blocks (`D_80046858`). Every time, it empties the pool and
   the list of blocks to draw.
2. **The animations get ready** (`func_80008810`): every animation's header is read, and each slot gets a buffer to
   unpack its animation into.
3. **A wrestler's model is built** (`func_8000C91C`, or `func_8000CFD4` when the character changes). Slot `k` gets its
   23 objects (`D_800651A0[k]`), room for its meshes, its body parts (`buildPlayerBodyParts`: parts 1 to 19 and the
   hair), its pictures (`func_8000C1B8`) and the 19 objects of its shadow. Each body part takes work blocks from the
   pool and registers them for drawing.
4. **Every frame, the wrestler is posed.** `poseEntityAtAnimFrame` unpacks the animation's frame and sets each body
   part's place and turn (its *matrices*). `func_8000CD18` lays the shadow's blobs on the floor. `func_800018C4` sets
   the light, and the game then shades every vertex on the CPU.
5. **The camera is set** (`setCameraView`): where the eye is, where it looks, and how wide it sees.
6. **The blocks are sorted** (`func_80001EA8`): each registered block gets its place as the camera sees it and a
   distance, and the list of blocks is sorted, farthest first.
7. **The drawing commands are written.** The blocks are filed into draw lists by draw group. Then the game writes the
   scene's setup (where to draw, the black clear, the render modes) and, for each block in order, its matrix, its
   vertices and its commands (`func_80002454`). The finished list is handed on as a *graphics task*.

The menus use the same blocks for their 3D scenes (`func_800C5214`). Their 2D pictures are drawn as tiles of texture
rectangles (`func_80096D8C`).

## 2. How a frame reaches the screen

On the N64, the game hands each frame to its render thread and waits for an answer. It does that in three functions:
`func_80002BC0` (a frame to draw), `func_80002C0C` (nothing to draw) and `func_80002C74` (wait for the next retrace).
A *retrace* is the moment the TV starts a new picture, 60 times a second. On the PC, all three call `port_present`
instead. `port_present` then:

1. writes the save file, if the game wrote to the save memory since the last hand-off;
2. hands the sound device as much sound as it wants (`sound_present`, below);
3. for a frame: counts it, calls the program's `before_render` hook, runs the render thread's work for this frame
   (`port_render_frame`), calls `after_render`, and ends the frame's list with `G_ENDDL`;
4. for a frame or a retrace wait: draws one random number with the game's `guRandom`, in place of the N64's idle
   thread, so the same match gives the same numbers on every run (`--no-idle-randoms` makes it 0);
5. calls the program's `present` hook, through which the window draws the frame and paces the game.

During step 3, each graphics task the game builds reaches `port_gfx_submit`. It checks the task's list ends with
`G_ENDDL` and sets the frame's colour image only once, with a real address. It then copies the commands at once,
because the game reuses its four task records. The commands of all the frame's tasks form one list
(`game_sdk_frame`).

The window shows the match as the game draws it. A *display list* is the list of drawing commands the game hands to the
graphics chip.

1. On the N64 a render thread (`func_80002CC4`) builds each frame's display lists and gives them to the graphics chip.
2. On PC nothing runs beside the game. At each frame hand-off, `port_present` calls `port_render_frame`, the PC version
   of that thread's loop (in the decompilation's `func_80002CC4.c`).
3. It builds the frame's lists with the game's own functions. The game sends each finished list to `port_gfx_submit`,
   which copies its commands into one list for the whole frame.
4. The window then has Fast3D, LibUltraShip's renderer, draw that list (`src/dev/inspector.cpp`).

Fast3D decodes each texture once and keeps it. A texture whose bytes the game changes is decoded again (LibUltraShip
patch `cmake/patches/libultraship/0009-decode-a-cached-texture-again-when-its-bytes-change.patch`;
[how the game is compiled](how-the-port-runs-the-game.md#2-how-it-is-compiled)). While the match is paused, the window draws the same frame's list again at
each of its own frames. The window can also show 60 pictures a second ([Drawing](drawing.md#7-60-pictures-a-second)).

The developer match plays no sound ([sound](sound.md) says where sound plays).

## 3. Draw groups and draw order

Beside the map is one switch per draw group. The game files each object of the scene under a group. Hiding a group
shows what it holds:

| Group | What it holds |
|---|---|
| 0 | The arena: crowd, stage, signs |
| 3 | The ring posts and turnbuckles |
| 4 | The wrestlers and the ropes |
| 5 | The HUD (the meters and text on screen) |
| 6 | The ring mat |

A switch takes effect from the next frame the game hands over, so press F7 to see it while paused. `--hide-group N` on
the command line starts the match with group N hidden. The switches work in the developer match only.

Under "Draw order (depth sort)" is the list of the scene's *work blocks*: the pieces the game draws, in the order it
sorts them, farthest first. The match draws without a depth buffer (no per-pixel record of what is nearest), so that
order alone decides which object covers which.

| Column | What it shows |
|---|---|
| # | The block's place in the order |
| group | Its object's draw group |
| kind | `mesh` or `list` (a display list, a list of drawing commands); `2D` when it is drawn without perspective |
| depth | The sort key |
| z | Its centre's distance in front of the camera |
| drawn | `yes`, `hidden` (the game hides it) or `switched off` (a draw switch hides it) |

The game draws the blocks by group, in this order: group 0, group 6, group 3, then the meshes of the other groups, then
group 5's display lists.

### Hiding a draw group

The game's own code must not see a hidden group, or the match would change. So the switch acts only while the port
builds the frame's picture:

1. Just before `port_render_frame` builds the frame, the developer match's hook sets the hide bit (0x80) of the draw
   group of every object in a hidden group (`dev_records_hide_groups`).
2. The game's drawing code then skips those objects.
3. Right after, the hook puts each group back (`dev_records_unhide_groups`).

The match itself runs as before: the wrestler log stays the same.

## 4. The monitors

Some screens show the game's own picture on a screen inside the picture:

- the big screen behind the menus, from the arena select to the rules;
- the screens of the entrance sets of Souled Out, Bash at the Beach and Halloween Havoc, which show the wrestlers
  walking out.

Both are drawn by the menus' code (overlay 1). So the developer match (no menus, arena 0) shows none of them; the
[developer boot](boot-and-menus.md#1-the-developer-boot) and the game do. The window's copy below works the same in all of them.

How the N64 does it:

1. The N64 draws each frame into one of three *framebuffers* (blocks of memory that hold a picture), in turn. Each is
   480 × 240 pixels of RGBA16 (16 bits a pixel). `D_8002EEB0` holds their addresses.
2. A monitor is a grid of 6 × 12 squares. Each square's texture is a piece of the framebuffer the frame before was
   drawn into (`func_80091718`). The menus keep that framebuffer's address in `D_800E9F80` (`func_800C5214`).
3. The squares' texture coordinates run over the whole 480 × 240 picture, so together they show all of it.
4. The menus' full-screen flash and fade (`emitFullscreenOverlay99908`, which draws an effect over the whole screen)
   load the same framebuffer whole.

Fast3D draws on the graphics card and never writes those framebuffers. Without help, the monitors would show what the
game cleared them to. So the port copies the picture back (`src/screen_copy.h`, called from `src/dev/inspector.cpp`):

1. After Fast3D draws a frame, the port looks at the frame's list. If any texture comes from inside a framebuffer, the
   copy is switched on.
2. The port copies the picture Fast3D drew into the framebuffer that frame was drawn into, as the N64 keeps it:
   480 × 240, RGBA16, the biggest byte first, and the alpha bit set. On the N64 that bit is the pixel's coverage, full
   wherever the frame drew; the monitors blend by it.
3. The next frame's monitor then loads it with the game's own commands, unchanged.

Details:

- With OpenGL, Fast3D shrinks the picture into a 480 × 240 framebuffer of its own on the graphics card, and that is
  read back. With Direct3D 11, the read-back shrinks Fast3D's game picture itself. These are the renderer's own copy
  and read-back, the ones behind LibUltraShip's `G_COPYFB` and `G_READFB` commands.
- The monitors' last squares load one row (240) and one column (480) more than the picture has. On the N64 those are
  the first bytes of what follows the framebuffer in memory: the next framebuffer, or the 0x400 free bytes before the
  heap. So the port gives each framebuffer 0x400 more bytes, and the copy puts the picture's first 0x400 bytes there.
  The next framebuffer holds a picture a frame or two older, so this is close to what the N64 shows.
- The copy runs while frames read a framebuffer and for 120 drawn frames after the last one did. A monitor that comes
  back into view then finds a fresh picture. At other times the window reads nothing back. Only the first frame of a
  monitor's first appearance shows an older picture.
- With anti-aliasing (smoothing of edges), Fast3D's framebuffer holds several samples a pixel, which cannot be shrunk or
  read back. The copy is then made from the finished picture Fast3D makes of it.
- On Direct3D 11, a picture that Fast3D draws straight into the window (a window exactly the picture's shape, at an
  internal resolution of 100 %) cannot be read back. The monitors then keep their last picture.

The test `screen_copy` checks how a frame's list is read for this.

## 5. Textures that change in place

Fast3D, LibUltraShip's renderer, keeps every texture it has decoded, filed under the addresses of its texels and
palette. The game loads new textures and palettes into buffers it already has (`func_80004E08` and `func_8000670C`
keep a buffer when the new resource fits). It also changes palettes where they are (`convertRgba16ToGrayscale`). So
the port's patch `cmake/patches/libultraship/0009-decode-a-cached-texture-again-when-its-bytes-change.patch` gives
each cached texture a fingerprint of the bytes it was decoded from. Fast3D decodes the texture again when they change,
and the game does not have to tell it. The viewer still clears the texture cache after it frees a subject.

## 6. The graphics settings

The window does the work through LibUltraShip, the library that gives the port its window, renderer and menus.
`src/graphics_settings.cpp` draws the menu items and keeps the values in range. Left alone, each setting keeps its
starting value, the first one listed in its row.

| Setting | Name in the settings file | Choices | Takes effect |
| :-- | :-- | :-- | :-- |
| Fullscreen (F11) | `Window.Fullscreen.Enabled` | off, on | at once |
| Borderless fullscreen | `gSdlWindowedFullscreen` | off, on. Shown only where the renderer has the choice (OpenGL): DirectX 11's fullscreen is always borderless. | the next time fullscreen is turned on |
| VSync | `gVsyncEnabled` | on, off. The game keeps its speed either way. Greyed out where the renderer cannot turn it off. | at once |
| Frame rate | `gFrameRate` | 30 (the game's own), 60 (below) | at once |
| Internal resolution | `gInternalResolution` | 100 %; from 50 % to 200 % of the picture's size in the window, in steps of 25 % | at once |
| Anti-aliasing (MSAA) | `gMSAAValue` | off, 2, 4 or 8 samples a pixel. A graphics card that cannot do that many does as many as it can. | at once |
| Texture filter | `gTextureFilter` | three-point (the N64's), linear, none | from the next start or Reset |
| Renderer | `Window.Backend.Id` | OpenGL, DirectX 11. Shown only where there are two, on Windows. | from the next start or Reset |

More details:

- The game draws a 480x240 picture. The window always shows it at the shape 4:3 (`ShowGamePicture` in
  `src/context.cpp`).
- On Windows the window draws with OpenGL unless the settings file names DirectX 11. Where OpenGL cannot draw, the
  window uses DirectX 11 for that run, and the settings file goes back to OpenGL for the next start.
- Before the window starts, `CheckGraphicsSettings` corrects values that someone edited by hand. Each becomes the
  nearest choice the menu offers. A frame rate of 45 or more becomes 60, anything less 30. Anti-aliasing rounds down to
  8, 4, 2 or off. An unknown texture filter becomes three-point. The resolution is kept between 50 % and 200 %.
- The test `graphics_settings` checks these corrections with a settings file of its own.

## 7. 60 pictures a second

The game makes 30 frames a second. Everything in it is timed by them: its moves, its clock, its sound. At 60, the game
still makes 30. The window draws each frame's display list twice (a *display list* is the list of drawing commands the
game hands over for one frame):

1. first with every 3D thing halfway between where the frame before had it and where this frame has it;
2. then as the game made it.

The game's own picture appears when it would at 30, so the picture is never later than at 30. The halfway one comes
a sixtieth of a second before it.

### How the game places 3D things

1. The game keeps every 3D object in a *scene*: a tree of objects, each with its place in the world as a *matrix* (a
   4x4 table of numbers that moves, turns and sizes a thing).
2. An object can hang from another. A wrestler's 33 body parts hang from the body; a hat hangs from the head.
3. Each object is drawn through one or more *work blocks* (`Nw2SceneWork`). A chain of blocks is one mesh.
4. `func_80001EA8` multiplies each object's world matrix by the camera matrix `D_80048288`, which turns the world into
   what the camera sees. The game then copies the result into each block's own matrix, in a fixed-point form.
5. When the game writes the frame's display list, `func_80002454` loads each block's matrix with one command,
   `gSPForceMatrix`. Every vertex after that command is placed by that matrix.

So changing one matrix per block moves a whole part of the picture.

### What the window does each frame

1. The window asks `FrameRate` whether it may draw 60 now (below). If not, it draws the frame once, as at 30.
2. `frame_scene_read` (`src/frame_scene.c`) copies out of the game's memory:
   - the camera matrix `D_80048288`;
   - every block in the scene list `D_80046860` (it holds `D_80047062` chains of blocks), with the matrix the frame
     used. `D_8002EECA` says which of a block's two matrices that was;
   - each block's object and the objects it hangs from, with their world matrices in full precision.

   It leaves out hidden objects and flat ones (the HUD, the fades), which are placed straight on the picture.
3. `FrameBlender` (`src/frame_blend.cpp`) keeps this frame and the one before. It works out halfway matrices:
   - the camera halfway between its two places;
   - each object halfway along the straight line between its two places, turned halfway round the shorter way, and
     sized halfway;
   - an object that hangs from another is blended on its parent, so a body that turns takes its parts round with it.
4. Fast3D, LibUltraShip's renderer, draws the frame's list with these matrices in place of the blocks' own (the second
   argument of `Interpreter::Run`). Only the matrices change. The vertices, textures, colours, the HUD and the fades
   are the frame's own.
5. Then it draws the frame as the game made it.

### What is not blended

Some things cannot be shown halfway: a camera cut, or a wrestler who snaps into a new pose. These are drawn as the
frame has them. The limits come from measuring 21000 frames of the intro, the menus, the entrances and matches:

- **A camera cut.** The camera turns by more than 13 degrees or moves by more than 118 units in one frame. Then nothing
  is blended. (The camera that follows the action turns by up to 11.4 degrees and moves by up to 108.)
- **A jump.** An object moves by more than 190 units, or an object without a parent turns by more than 90 degrees. The
  fastest moving things, the menu panels, move by up to 172. Everything that hangs from it stays too.
- **A new pose.** A fifth or more of a body's parts move that far or turn by more than 60 degrees. A strike or a throw
  turns up to 6 of a wrestler's 33 parts that far; a change of pose turns 7 or more. One part alone may turn as far as
  it likes: a kicking leg really is on its way round.
- **A new thing.** Anything that was not in the frame before.
- **A part on a blended body.** A part that is new on its body, or jumped to another spot on it, is not blended
  itself. It goes along with the body, at the spot where this frame has it.
- **A whole mesh.** A mesh whose triangles join several blocks (one chain) is blended whole or not at all.

### When the window stays at 30

Each picture is drawn in full, so 60 costs about twice the drawing of 30. It costs nothing more of the game. Drawing
must never slow the game down, so `FrameRate` (`src/frame_blend.h`) keeps the window at 30:

- on a screen that shows fewer than 59 pictures a second (59.94 may be rounded down to 59). The menu then says
  "This screen shows N a second, so the game stays at 30";
- for a rest, when the computer cannot keep up. A doubled frame that takes more than 40 milliseconds is late. After 15
  late frames in a row (half a second), the window rests at 30 for ten seconds. Each later rest is twice as long, up to
  five minutes. Changing the setting starts afresh.

Screenshots, frame dumps and the monitors' copy are taken from the game's own picture only, never from a halfway one.
Frames that the window skips (see the splash screen below) are not blended. The test `frame_blend` checks the blending
and the rests with frames it makes up.

## The game's functions on this page

`func_80008810`, which gets the animations ready, is explained on [How the port runs the game](how-the-port-runs-the-game.md).

### func_80001260: sets up the scene's counters (address 0x80001260)

Starts a scene. The first time, it also sets up the drawing machinery.

```
func_80001260():
    if D_8002EEC4 is set (the first call is still to come):
        clear D_8002EEC4
        make the segment-1 block D_8007E228 (the viewport and the first commands of every frame)
            (on PC: a block of the port's, kept as a handle)
        set up the render queue and start the render thread
        borrow the three task buffers D_800445A0, D_800445A4, D_800445A8 (allocateHeap)
        set the screen mode, and black the screen
        borrow the four render-list records D_80044590
        borrow the pool of work blocks D_80046858 (0x17000 bytes)
    set D_80047060, D_80047062, D_80047064, D_80047066 to 0
        (the pool's next block, the blocks to draw, and the draw list's length)
```

The viewer clears `D_8002EEC4` and borrows the records and the pool itself, so only the last step runs for it.

File: `source/src/main/func_80001260.c`.

### func_8000C91C: sets up a player slot's model (address 0x8000C91C)

Gives player slot `slot` a character's 3D model, the first time that slot shows one.

```
func_8000C91C(slot, character, look, head, unused, colour1, colour2):
    the first time ever (D_80036746 set): clear the tables of all four slots
    if look is past the looks of the character's body type (D_8003673C, by D_80031998): look = 0
    if head is past the end of the character's head list (D_80032B44): head = 0
    keep character in D_8006A2A4[slot], look in D_8007DFBC[slot], head in D_8007DFB0[slot]
    keep the head's skin tone (its record's +0x16) and the two colours in D_80075440[slot]
    set up the slot's 23 objects (D_800651A0)
    give the slot room for its meshes: 700 vertices and 1200 commands
    build the body's shapes (buildPlayerBodyParts)
    load the pictures: func_8000C1B8 with 0, then with 1
    two more set-up steps, not traced here
    link the shadow's objects (buildObjectChain, at D_800517D0)
```

File: `source/src/main/func_8000C91C.c`.

### func_8000CFD4: changes the character a slot shows (address 0x8000CFD4)

Like `func_8000C91C`, for a slot that is already set up. The caller then loads the pictures.

```
func_8000CFD4(slot, character, look, head, unused, colour1, colour2):
    check look and head as func_8000C91C does, and keep them
    keep the head's skin tone and the two colours in D_80075440[slot]
    give back the slot's old palettes (D_8007C438[slot]) and empty its mesh room
    build the body's shapes again (buildPlayerBodyParts)
    two more set-up steps, not traced here
```

File: `source/src/main/func_8000CFD4.c`.

### func_8000C1B8: loads a slot's pictures (address 0x8000C1B8)

Loads the textures and palettes of one player slot's body parts, in two halves.

```
func_8000C1B8(slot, half):
    head = the head record the slot wears: D_80032B44[bank][index][D_8007DFB0[slot]]
    pictures = D_800360F0[body type][look][head's skin tone]
    if half is 0:
        load the pictures of body parts 1 to 12 (which picture each part takes: D_80031088)
        load part 4 and part 5 (the head) from the head record
        if the head has one more picture pair: load it too
    else:
        load the pictures of body parts 13 to 19
        if the head has hair: load part 20
```

File: `source/src/main/func_8000C1B8.c`.

### func_8000CD18: lays a slot's shadow on the floor (address 0x8000CD18)

Places the shadow pieces under a posed wrestler.

```
func_8000CD18(slot, upper, lower):
    for the slot's shadow pieces (its second set of objects, D_800517D0 + slot * 0x13C4):
        build each piece's matrix from the body part above it: turned and stretched by where the part is,
        at height "lower", or "upper" when the wrestler is near the middle and stands that high
            (buildEntityPartTransforms)
    update the pieces' places in the scene
```

The viewer passes 0 and 0: the floor.

File: `source/src/main/func_8000CD18.c`.

### func_800018C4: lights a model (address 0x800018C4)

Works out how bright each vertex of a model is. The game lights on the CPU, not in the graphics chip.

```
func_800018C4(objects, light, scale, ambient):
    keep scale in D_80048270 and ambient in D_80048274
    keep the light's direction in D_80048278, D_8004827C and D_80048280
    run the shading pass over every object of the model
```

The viewer passes the slot's 23 objects, a light 1000 units up on the camera's side, a scale of 0xFF and an ambient
light of 0x80.

File: `source/src/main/func_800018C4.c`.

### func_80001EA8: places every 3D object in the camera's view (address 0x80001EA8)

Works out where each object is as the camera sees it, gives each block a sort key, then sorts the scene list.

```
func_80001EA8(arg0):
    for each work block s0 in the scene list D_80046860 (D_80047062 of them):
        s0->depth = s0->bias x 1024                    (depth: the block's sort key)
        obj = the block's object (s0->owner)
        if obj is not flat (obj->flat is 0):
            obj->view = obj->world x the camera matrix D_80048288
            s0->eye = the block's centre (s0->center) put through obj->view (guMtxXFMF)
                (the centre as the camera sees it)
            s0->depth += the eye point's depth x 1024 + its distance from the middle of the view
    if arg0 is not 0: sort the whole list by depth, largest first
    else: one pass that swaps neighbours in the wrong order (a partial sort)
```

The field names come from `Nw2SceneWork` and `Nw2SceneObj` in `source/include/common.h`. The C reaches the same fields
by their offsets.

File: `source/src/main/func_80001EA8.c`.

### func_80002454: writes the drawing commands for one group of blocks (address 0x80002454)

Writes the commands that load each block's matrix and vertices, then the commands that draw them.

```
func_80002454(gfx, bank, first):
    D_80047070[bank] is the draw list for this frame's bank: up to 512 work blocks, in drawing order
    key = the key of entry "first" in that list
    for each entry i from "first", while i < D_80047066 (the number of entries) and the entry has the same key:
        for each block p in the entry's chain:
            write gSPForceMatrix with p's matrix for this bank (p->mtx[bank])
            if p has vertices: write commands that load p->count of them into slots from p->start, 32 at a time
        for each block p in the chain again:
            if p has a display list: write a command that runs it (p->dl)
    return i, the first entry of the next group
```

What the key stands for is not traced yet. On PC the addresses go into the commands as whole pointers (`DL_ADDR`), and
the blocks' links are handles that `SLOT_TO_PTR` turns back into addresses.

File: `source/src/main/func_80002454.c`.

### func_80002BC0: hands over a frame to draw (address 0x80002BC0)

Gives the render step a frame to draw and waits until it is done.

```
func_80002BC0(arg0):    arg0 is the frame record to draw
    D_800467FC = arg0     (the frame the render step will draw)
    D_80046800 = 0        (0: do not wait for a retrace)
    on PC: port_present(PORT_PRESENT_FRAME): the port draws the frame and paces the game
    on N64: send a message to the render thread (queue D_800467C0) and wait for its answer (queue D_800467E0)
```

File: `source/src/main/func_80002BC0.c`.

### func_80002C0C: a hand-off with nothing to draw (address 0x80002C0C)

Lets the render step run once with no frame and no wait.

```
func_80002C0C():
    D_800467FC = 0        (no frame)
    D_80046800 = 0        (no wait)
    on PC: port_present(PORT_PRESENT_IDLE)
    on N64: send a message to the render thread (D_800467C0) and wait for its answer (D_800467E0)
```

File: `source/src/main/func_80002C0C.c`.

### func_80002C74: waits for the next retrace (address 0x80002C74)

Lets the render step run with no frame, waiting until the TV starts its next picture.

```
func_80002C74():
    D_800467FC = 0        (no frame)
    D_80046800 = 1        (1: wait for the next retrace)
    on PC: port_present(PORT_PRESENT_SYNC)
    on N64: send a message to the render thread (D_800467C0) and wait for its answer (D_800467E0)
```

File: `source/src/main/func_80002C74.c`.

### func_80002CC4: the render thread, and port_render_frame (address 0x80002CC4)

On the N64 this is the render thread, which turns each frame into graphics tasks. On the PC no thread runs it; its
file adds `port_render_frame`, which does the same work for one frame while the game waits. A *framebuffer* is the
memory that holds one finished picture; the game has three and draws into them in turn.

```
port_render_frame():    (PC only, called from port_present)
    task = D_800467FC     (the frame record that func_80002BC0 handed over)
    if task is NULL: return (nothing to draw)
    take the current framebuffer D_8002EEC8 and the next of the three in D_8002EEB0
        store both in the frame record as handles (PTR_TO_SLOT), because it keeps its N64 layout
    D_8002EEC8 = the next one
    take the draw lists of bank D_8002EECA (0 or 1; not traced further here)
    index = 0
    while index < D_80047066 (the number of draw lists):
        start a task's list with the frame's setup (buildSceneSetupDisplayList)
        add the draw lists from "index" on, up to the task's room; this gives the next index (not traced here)
        hand the task over (submitGraphicsTask, which ends in func_800005D0)
    D_8002EECA = the other bank

func_80002CC4():    (N64: the render thread, forever)
    wait for a hand-off on queue D_800467C0
    if there is a frame: pick the framebuffers as above
    else: wait for retrace messages on D_80046768 when D_80046800 asks for it
    answer on queue D_800467E0, so the game runs on
    build and submit the frame's tasks as above, keeping up to four in flight,
        and read "task done" and retrace messages from D_80046768
        until every task is done and two retraces have passed
    switch D_8002EECA to the other bank
```

File: `source/src/main/func_80002CC4.c`.

### func_800005D0: hands a graphics task on (address 0x800005D0)

Sends one finished graphics task on to be drawn.

```
func_800005D0(arg0):    arg0 is a graphics task (Nw2ScTask in common.h)
    on PC: port_gfx_submit(the task's display list,
                           its number of 16-byte commands,
                           whether its flag 0x40 is set: the frame's last task)
    on N64: send the task to the scheduler's task queue D_800440F8 and wait
```

File: `source/src/main/func_800005D0.c`.

### func_800C5214: the menus' frame with a 3D scene (address 0x800C5214, overlay 1)

Updates and hands over one menu frame, then notes the framebuffer that frame was drawn into.

```
func_800C5214(a):
    prepare this frame's record D_800DF3C8[D_800D5F40] (two records, used in turn)
    update the scene: its objects, the wrestlers on show (two, or four), the ring-side draw groups, the camera
    sort the scene's blocks by depth
    work out the nearest object's distance and pass it on (not traced here)
    hand the frame over to be drawn, with its record
    D_800E9F80 = the record's first word: the framebuffer this frame was drawn into
        (on PC a handle, turned back into an address)
    D_800D5F40 flips between 0 and 1; D_800D5F44 counts the frames
```

The next frame's monitors read the picture at `D_800E9F80`. File: `source/src/code_80090000/func_800C5214.c`.

### func_80091718: one square of a monitor (address 0x80091718, overlay 1)

Adds the drawing commands for one 81 × 21 piece of the last picture.

```
func_80091718(cmd, x, y, c, offset):
    the piece runs from (x - 1, y - 1) to (x + 81, y + 21), kept inside 480 × 240
    add 8 commands at "cmd":
        set the texture image: 480 pixels wide, RGBA16, at D_800E9F80 + offset
            (D_800E9F80: the framebuffer the frame before was drawn into)
        load that piece into texture memory, and set the tile's size
        draw one four-cornered shape from vertices numbered from c
    move "cmd" past the new commands
```

File: `source/src/code_80090000/func_80091718.c`.

### func_8000486C: unpacks a mesh's vertices (address 0x8000486C)

Turns a mesh's packed 8-byte vertices into the 16-byte vertices that the graphics chip loads.

```
func_8000486C(o, src):    src is the packed list, o the output vertices
    scale = src[0] + 1
    count = src[1]
    base x, y, z = src[4], src[5], src[6], each times 16
    base s, t = the two halves of src[7], each times 16
    for each of the "count" packed vertices (8 bytes each, from src + 8):
        x, y, z = (the vertex's offset + the base) times scale
        flag = 0
        s, t = (the vertex's texture position + the base) times 32, plus 8
        red, green, blue = the vertex's three colour bytes; alpha = 255
```

File: `source/src/main/func_8000486C.c`.

### func_80004E08: loads a texture and its palette (address 0x80004E08)

Loads a texture and a palette into a display record, reusing the record's buffers when the new data fits.

```
func_80004E08(obj, id1, id2):    obj is the display record; id1 a texture, id2 a palette
    if id1 is not 0:
        look up its size (lookupResourceDescriptor)
        if obj already has a texture buffer and the size is over 0x808 bytes: free the buffer
        if there is no buffer now: allocate one of at least 0x808 bytes (allocateHeap)
        load the texture into it (func_80003684)
    if id2 is not 0:
        the same for the palette, with 0x20 bytes in place of 0x808
        if D_800307A0 is 1 (the game's grayscale switch):
            turn the palette grey (convertRgba16ToGrayscale), its size times D_8003B110 (0.5) colours
```

File: `source/src/main/func_80004E08.c`.

### func_8000670C: loads an effect sprite's texture and palette (address 0x8000670C)

The same loading as `func_80004E08`, into a picture pair (a texture and its palette), without the grayscale step.

```
func_8000670C(arg0, arg1, arg2):    arg0 is the pair; arg1 a texture id, arg2 a palette id
    if arg1 is not 0:
        look up its size (lookupResourceDescriptor)
        if the pair's texture buffer is too small (size over 0x808): free it, allocate at least 0x808 bytes
        if there was no buffer: allocate at least 0x808 bytes
        load the texture into it (func_80003684)
    if arg2 is not 0:
        the same for the palette buffer, with 0x20 bytes in place of 0x808
```

File: `source/src/main/func_8000670C.c`.

### func_80007920: fills in one vertex (address 0x80007920)

Writes one 16-byte vertex: a flat corner with texture coordinates and a colour.

```
func_80007920(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8):    arg0 is the vertex
    x = arg1, y = arg2, z = 0, flag = 0
    texture position s = arg3, t = arg4
    the four colour bytes = arg5, arg6, arg7, arg8
```

File: `source/src/main/func_80007920.c`.

### func_80096A6C: loads one tile of a picture (address 0x80096A6C, overlay 1)

Writes the seven commands that load one rectangle of a picture's texels into the graphics chip's texture memory.

```
func_80096A6C(out, texture, format, width, height, uls, ult, lrs, lrt):
    (out points at the display list being written; uls, ult, lrs, lrt are the tile's corners in texels)
    depending on "format":
        1: the picture has 8-bit intensity-alpha texels
        2: 16-bit RGBA texels
        anything else: 4-bit intensity-alpha texels, loaded as 8-bit ones of half the width
    write: set the texture image (on PC the whole pointer, DL_ADDR(texture)), set the load tile,
           wait for the chip, load the tile, wait again, set the render tile, set its size
    move *out past the seven commands
```

File: `source/src/code_80090000/func_80096A6C.c`.

### func_80096D8C: draws a picture as tiles (address 0x80096D8C, overlay 1)

Cuts a picture into tiles that fit the texture memory and draws each as a texture rectangle.

```
func_80096D8C(gfxp, tex, fmt, x, y, texw, h, w, dh):
    (the picture "tex" is w x h texels, drawn at x, y and dh pixels high)
    tile size: 64 texels wide, 48 rows high (24 rows when fmt is not 0)
    scale = D_800D6070 (1.0, in overlay 1's data) / h * dh
    for each row of tiles, then each tile in the row (skipping any part left of or above the screen's edge):
        load the tile with one texel more on each side, where the picture has one (func_80096A6C)
        work out the rectangle on the screen, cut at the picture's edge, at x 480 and at y 240
        write a texture rectangle command for it
    move *gfxp past the commands written
```

File: `source/src/code_80090000/func_80096D8C.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `src/game_sdk.c` | The save memory, and writing it to the save file (`game_sdk_sram_file`). |
| `src/dev/inspector.cpp` | Chooses the save file's path, draws each frame once or twice, shows the splash, the Boot menu. |
| `src/graphics_settings.cpp` | The graphics settings' menu items and their checks. |
| `src/context.cpp` | Starts LibUltraShip: the settings file, the renderer choice, the 4:3 picture. |
| `src/frame_scene.c` | Reads where every 3D thing is in the game's last frame. |
| `src/frame_blend.cpp` | Works out the halfway matrices (`FrameBlender`) and when 60 is allowed (`FrameRate`). |
| `src/splash.cpp` | Draws the splash screen. |
| `src/splash_faces.c` | Makes the cube's faces from the ROM's textures. |
| `tests/graphics_settings/main.cpp` | The test `graphics_settings`. |
| `tests/frame_blend/main.cpp` | The test `frame_blend`. |
| `src/dev/inspector.cpp`, `inspector.h` | The window and the Match Inspector: the keys, the table, the map, the switches, the draw order, the console commands. |
| `src/dev/dev_records.c`, `dev_records.h` | Reads the wrestlers, the match and the work blocks; hides and shows draw groups. Compiled with the game's settings. |
| `src/dev/dev_match.c` | Calls the window at each frame, and the hide hooks around the building of each frame. |
| `src/dev/wr_states.h` | The names of the states and phases. |
| `src/debug.cpp` | The F1 menu bar ([F1 menu bar](f1-menu-and-windows.md#1-the-menu-bar)). |


