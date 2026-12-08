# Moves and characters

This page explains where a wrestler's moves are kept, and three windows of F1, Enhancements and F1, Debug that work
with moves and characters: the Move Viewer, Extra Characters and the Profile Move Editor.

## In short

- Each character fights with a *profile*: a set of values and a move table of 279 entries, kept in the ROM as
  resources. The profiles are listed in [../PROFILES.md](../PROFILES.md), the characters in
  [../CHARACTERS.md](../CHARACTERS.md).
- The Move Viewer plays any entry of a move table on two stand-in wrestlers, in a scene of its own, without touching
  the game's match.
- Extra Characters puts characters the game never offers (managers, valets, unnamed wrestlers, Giant-Stinger) on the
  select pages, with a name, a costume, a head and a move profile.
- The Profile Move Editor changes five profiles that no real wrestler uses, by copying moves from other profiles into
  them.
- Extra Characters and the Profile Move Editor save to `td-extra-characters.json`. The Move Viewer keeps move names
  and notes in `td-move-info.json`.

## Contents

1. [Where the moves are](#where-the-moves-are)
2. [The Move Viewer](#the-move-viewer)
3. [Extra Characters](#extra-characters)
4. [The Profile Move Editor](#the-profile-move-editor)
5. [The game's functions on this page](#the-games-functions-on-this-page)

## Where the moves are

A wrestler's moves are not in the game's code. They are in the ROM's resources, the numbered pieces of data the game
loads.

- A profile is three resources in a row: the profile itself (64 bytes), a move table and an animation list. The 76
  profiles start at `0x12B`, `0x12E`, ... up to `0x20C`; the last animation list is `0x20E` (`src/res_convert.c`).
  [PROFILES.md](../PROFILES.md) lists them.
- Several characters can share one profile. [CHARACTERS.md](../CHARACTERS.md) says which character uses which.
- A move table has 279 entries. Each entry is 0x18 bytes: six 32-bit words.
- When a wrestler starts a move, the game unpacks one entry into the wrestler's `WrMove` record (`func_800A7C40` and
  `unpackMoveRecord`). The decompilation's `include/wrestler.h` names the fields. `src/dev/move_fields.h` lists them,
  with what each one does where the decompilation has shown it.

Only small tables that say which entry is which are in the game's code:

- `D_80030570` (ROM 0x31170): for each entry, where its animations start in a profile's animation list.
- `D_800E3C20` (ROM 0xD70C0): the entries of the twelve front grapples. `func_800D00FC` picks one by the grapple's
  strength, the button and the pad's direction.
- `D_80038A64`: the characters that fight with each profile. It has one list per bank of characters; entry *e* of bank
  *b* is character `(b << 8) | (e + 1)`. For example Chris Benoit, character `0x009`, fights with profile `0x137`.

Resource `0x126` is one more move table that belongs to no one wrestler: the moves every wrestler shares.

## The Move Viewer

- Open it with F1, then **Debug**, then **Move Viewer**. It works on any screen: the title, the menus, a match, or the
  game paused.
- You pick a *profile*, the set of moves that one or more characters fight with, and then a move from its list. Two
  stand-ins, AKI man and THQ man, play it.
- The viewer only shows moves. To change a profile's moves, use the [Profile Move Editor](moves-and-characters.md#the-profile-move-editor).
- You can give a move a name and notes. They are kept in `td-move-info.json` and show wherever that move appears.
- The game's own code builds, poses and draws the stand-ins, in a private copy of the game's memory. The game plays on
  exactly as it would with the window closed.

### How to use it

1. Press F1 to show the menu bar. Open **Debug** and choose **Move Viewer**. Choose it again to close the window.
2. Pick a profile in the **Profile** list at the top, or step through the 76 profiles with the two arrows beside it.
   Each profile shows its number and up to three characters that fight with it, those with a name first. A character
   the game has no name for shows its id: profile `0x1C7` shows `0x20A`, Giant-Stinger.
3. Pick a move in the list on the left. Its columns are **Entry** (the entry's number in the move table), **Kind** and
   **Move** (your name for the move, if any, then what the entry is). The stand-ins start playing it at once.
4. Tick **All moves** to see every entry, not only the profile's grapples, strikes, turnbuckle moves and dives. Type in
   **Filter** to find an entry by its number, its kind, what it is, or your name for it.
5. Pick another profile. The chosen entry stays, so you can watch one move profile after profile. When a profile has
   no animation for that entry, the window says so and shows no picture.
6. Use the controls under the picture:

   | Control | What it does |
   | :-- | :-- |
   | Pause / Play | Stops and goes on. |
   | Start | Goes back to the first frame of the first step. |
   | ◀ and ▶ | One frame back or on, and pauses. |
   | Stop | Forgets the chosen entry: the first stand-in stands in the profile's pose of the menus again. |
   | Speed | Normal, 1/2, 1/4 or 1/8. |
   | Each animation in turn | On (the default): plays the entry's steps one after another. Off: plays the shown step again and again. |
   | Keep in place | On (the default): keeps the first stand-in's hips in the middle of the picture. |
   | Frame | A slider that shows any frame of the step, and pauses. |

7. Open **View** to move the camera (see [The camera](#the-camera)). **As at first** puts it back.
8. For a move of two wrestlers, open **Second wrestler's place** to move the second stand-in (see
   [Where the second one stands](#where-the-second-one-stands)). **As the game places it** puts it back. This is not
   saved: the next step starts from the game's place again.
9. To name a move, type in the field beside "Move 0x...", under the text about the entry. Open **Move information**
   for a notes field, every entry of every profile that holds this move (click one to show it), and the move's values.

The [Profile Move Editor](moves-and-characters.md#the-profile-move-editor)'s **Show** button also opens this window on the entry it names.

The window saves its choices in the settings file, `turnbuckle-dive.cfg.json`, in the folder the program starts from.
A choice is saved when it is made; a View slider is saved when you let it go.

| Setting | What it keeps |
| :-- | :-- |
| `gMoveViewerShown` | Whether the window is open. |
| `gMoveViewer.Profile` | The profile (`0x12B` to `0x20C`). It starts at `0x1B2`, AKI man's. |
| `gMoveViewer.Entry` | The chosen entry, or -1 for none. |
| `gMoveViewer.AllMoves` | "All moves", 1 or 0. |
| `gMoveViewer.Speed` | 0 normal, 1 half, 2 a quarter, 3 an eighth. |
| `gMoveViewer.InTurn` | "Each animation in turn", 1 or 0. |
| `gMoveViewer.InPlace` | "Keep in place", 1 or 0. |
| `gMoveViewer.ViewTurn`, `ViewTilt`, `ViewDistance`, `ViewHeight`, `ViewFov` | The camera. |

### How it works

#### The list of entries

The table `kEntries` in `src/dev/move_entries.h` says what each of the 279 entries is: its kind (grapple, strike,
turnbuckle, dive, counter, taunt or other) and a short description.

- Each line comes from the game code that starts that entry. The comments name it: `D_800E3C20` and `func_800D00FC` for
  the front grapples, and so on.
- A description that ends in "?" is the likely meaning. Its code has not been followed step by step.
- The directions are the pad's bits that the game adds to a move: 0x800 up, 0x400 down, 0x200 left, 0x100 right.
- Nine profiles make a combo with their B grapples. Their profile has bit 0 set in the 64-bit value at +0x38. In their
  tables, entries 0x021, 0x026 and 0x02B are combo hits, and two entries after each is the last hit (`kComboEntries`).
- Thirteen profiles do not grapple at all: managers, valets and the like (bit 1 or bit 41 at +0x38). In their tables,
  entries 0 to 6 are strikes and 7 and 8 are counters (`kNoGrappleEntries`).
- An edited move profile from the Profile Move Editor is described as the wrestler's profile it starts from.

Without "All moves", the list leaves out an entry that the profile's move table leaves empty (six zero words), even
when the animation list has animations for it. With "All moves", such an entry is grey but can still be chosen, to see
its animations. An entry with no animation at all cannot be chosen.

The edited move profiles show as the Profile Move Editor made them, whether the edited profiles are switched on or off.
The viewer loads them again after each change. For an entry copied from another profile, the text about the entry says
which profile and entry it came from.

#### Names

The game has no names for its moves. But it gives each move a number of its own, its *move id*: the entry's `nameId`
field. The move id is the same in every profile that has the move.

- The same entry holds different moves in different profiles, and one move can sit in several entries.
- So a name goes with the move id, not the entry. Give a name once and it shows wherever the move is: in the list, above
  the controls and under "Move information".
- The Profile Move Editor has the same name field for each move it lists. A name given in either window shows in both.
- "Move information" shows the move's values in this profile's table, as the game unpacks them when the move starts
  (`src/dev/move_fields.h`). They are shown, not changed.

The names and notes are kept in `td-move-info.json`, beside the settings file (`src/dev/move_info.cpp`). A field is
saved when you leave it. The file looks like this:

```json
{
  "moves": {
    "0x2BB": { "name": "the name you give it", "notes": "anything you want to keep about it" }
  }
}
```

- Each key under `"moves"` is a move id in hexadecimal, written as `0x` and three digits.
- The viewer writes `name` and `notes`. It keeps any other key the file has. A move with neither is left out.
- The file is written whole to `td-move-info.json.new` first, which then takes the old file's place. A program that
  stops halfway leaves the old file.
- You can change the file by hand while the game runs. The viewer looks at it once a second and reads it again when it
  has changed.
- When the file cannot be read (a comma out of place, say), the window says so. It then shows no names and never writes
  the file, so nothing in it is lost.
- The file holds only your own text. Deleting it takes every name away.

The test `move_info` (`tests/move_info/main.cpp`) checks the reading and writing. [TESTING.md](../TESTING.md) says how
to run the tests.

#### What the two play

An entry's animations are its part of the profile's animation list.

1. `D_80030570` gives the entry's first place in the list. The next entry's first place is where it ends.
2. Each value there, plus 0x110B, is an animation id (as `func_800D5438` works it out in a match).
3. The stand-ins play these animations as *steps*.

How the steps are shared:

- A grapple, a counter, a hold (entries 0x0EF to 0x10F), a grapple of an opponent on the turnbuckle (0x078 and 0x079)
  and the four entries beside the specials (0x03B, 0x03C, 0x042 and 0x043) are moves of two wrestlers. Their animations
  come in pairs. The first stand-in plays the first, third, fifth ... animation, and the second stand-in plays the
  second, fourth, sixth .... A step is one pair.
- Every other entry (a strike, a taunt, a dive, a move from the top turnbuckle) is one wrestler's. Only the first
  stand-in is shown, and each of its animations is one step.
- Before an entry is chosen, and after Stop, the first stand-in stands in the profile's pose of the menus (entry 0x0BB).

#### Holds and double teams

Two kinds of entry play differently in the game than step after step.

A hold's steps after the first are its endings. In a match the game plays the hold, then only one ending:

1. The holder's code (`func_800CBE28`) plays the first pair's first animation.
2. When the hold ends, it picks an ending by the signals between the two wrestlers: the fourth step's animation for
   signal 0x10, the third step's for 0x200 or 0x008, else the second step's.
3. The held wrestler's code (`func_800CA758`) picks its side: the fourth step's for 0x10, the third step's for 0x008,
   else the second step's.

So the second step is the usual ending; the text about the entry says so.

A double team (entries 0x08A to 0x08C) has three animations, one for each of three wrestlers. The first two play
together: the two who team up, side by side. The third (it seems the one they team up on) plays alone as the next step.

#### Where the second one stands

In a move of two wrestlers the game puts the two in a set place against each other. The place belongs to the move: the
same move id puts the two in the same place, whichever profile has it, within a unit or two. The viewer puts the
stand-ins where the game does. It takes the place from a table measured in real matches, `src/dev/move_places.inc`,
which `tools/move_places.py` makes:

1. The tool plays 414 matches of up to 10 minutes each with the [developer match](the-match.md), without a
   window. The computer plays every wrestler profile that a character of banks 0 to 6 fights with, against others:
   alone, in battle royals of four, and in some matches against the random pad bot, which tries moves the computer
   seldom picks.
2. It measures each match's wrestler log and deletes it at once.
3. In each log it finds every step of a paired move: one wrestler starts the first, third ... animation of an entry, and
   another wrestler starts the animation after it within 3 frames.
4. For each such step it notes where the second wrestler's *root* is, seen from the first one's root. The root is the
   point the game poses a wrestler from: its position. It notes four numbers: how far ahead along the way the first one
   faces, how far aside, which way the second one faces, and how much higher it stands.
5. It takes them at the last of frames 0, 4, 8 and 14 of the step that both still play. The two keep their place
   through a step, except in a few moves where the game slides one of them into place during the first frames
   (catching a runner, the counters to strikes). The place they slide to is the one their animations are made for.
6. The table keeps, for each move id and step the matches played, the median of its measured steps (`kMovePlaces`).
   It also keeps, for each entry and step, the median of its moves' places (`kEntryPlaces`).

The table in the code comes from 414 matches and 12,663 measured steps. It has 620 rows by move and 159 rows by entry.

The viewer chooses the place in this order (`PlaceOf` in `src/dev/move_viewer.cpp`):

1. The place of the shown move in the shown step.
2. For a step the matches did not see: the latest earlier step of the move that they saw. The matches saw the second
   step of most holds and seldom the other endings. That is right for the endings too: neither wrestler's code moves
   its root when an ending starts (`func_800D427C` with mode 0 and 6). So every ending starts where the hold put the
   two.
3. For a move no match played: the median of the entry's moves.
4. Then the median of another entry of the same kind (the reversals of one grapple, say).
5. For an entry no match played at all (among them 0x078 and 0x079): older estimates from the hips (`EstimatedPlace`).

"Second wrestler's place" says which of these the place comes from. Its sliders move the second stand-in: Ahead,
Aside, Facing (in degrees), Higher, and "From the hips", which places its hips rather than its root.

#### Making the place table again

Make the table again after a change to the game's code that could move the wrestlers. The tool needs a build with the
developer match: the debug preset's. From the `turnbuckle-dive` folder:

```
cmake --preset debug
cmake --build --preset debug
python3 tools/move_places.py baserom.z64 build/debug/turnbuckle-dive
```

Put your ROM's path in place of `baserom.z64`. The tool writes `src/dev/move_places.inc`. Its other options:

| Option | What it does |
| :-- | :-- |
| `--jobs N` | Plays N matches at once (4 by default). Each job writes one log of about 70 MB at a time, in a temporary folder. |
| `--keep FILE` | Also writes the measured steps, one line each. |
| `--steps FILE` | Makes the table from such a file, without playing: `python3 tools/move_places.py ROM --steps FILE`. |
| `--out FILE` | Writes the table somewhere else. |

The table holds measurements only, no bytes of the ROM, so it is kept with the code.

#### Playing

The viewer counts the frames itself. It shows one frame of the animation for each frame of the game at normal speed,
30 a second. So it plays the same on every screen, with the game paused too.

- Each window frame, it moves on by the time since the last one, at most a quarter of a second at once.
- An animation is stored so that each frame is worked out from the one before it. To show frame 20, the game's
  `poseEntityAtAnimFrame` (which poses a wrestler at one frame of an animation) goes through frames 0 to 19 first.
  Going back starts again from frame 0.
- "Keep in place": many moves carry a wrestler across the ring and out of the picture. So both stand-ins are moved back
  by as much as the animation has carried the first one's hips. That keeps the two where they are to each other. Up
  and down stay as the animation has them.

#### The camera

The View sliders set the camera:

| Slider | What it sets | Range | As at first |
| :-- | :-- | :-- | :-- |
| Turn | Goes round the two. 0 looks from the side, square to the way the first one faces when the step starts. | -180 to 180 degrees | 0 |
| Tilt | How far above the floor the camera looks down from. | -10 to 89 degrees | 10 |
| Distance | How far away the camera is. | 150 to 1500 | 400 |
| Height | How high above the floor the point it looks at is. That point is between the two stand-ins' hips at the start of the step. | 0 to 250 | 95 |
| Field of view | How much the picture takes in, top to bottom. | 10 to 90 degrees | 45 |

#### How it stays apart from the game

The stand-ins are built, posed, lit and drawn by the game's own code: the same functions that build and pose the
wrestlers in the menus. That code keeps everything it uses in *main's variables*, the variables of the decompilation's
`src/main`: the wrestler slots, the pool of work blocks, the animation streams, the camera, the picture's lists and so
on. So the viewer keeps a whole copy of main's variables of its own, about 400 KB (the ranges that `game_var_sections`
gives for overlay 0; see [the game's variables](how-the-port-runs-the-game.md#4-the-games-variables)).

To make a picture:

1. The game is waiting: the viewer runs at the end of a game frame, when the window draws, on the game's own thread.
2. The viewer puts the game's variables aside and puts its own copy in their place.
3. It turns on the port's switches (below) and calls the game's functions.
4. It turns the switches off, puts its own copy away, and puts the game's variables back.

Some of what the game's code touches belongs to the port, not to main's variables. While the viewer's copy is in,
these switches are on:

- **Memory.** The game's heap (`allocateHeap`, the game's way to borrow memory) gives out memory the viewer owns
  (`port_heap_divert`, `src/game_heap.c`). The viewer never gives that memory back to the system, so no address it has
  used can later become the game's.
- **Handles.** On PC the game keeps 32-bit numbers where the N64 kept addresses. The port hands out a number, a
  *handle*, for each PC address that needs one (`src/slots.c`), counting up from 1. If the viewer's handles were
  counted the same way, the game's next handle would get another number than without the viewer. So the viewer's
  handles count down from the top of the table (`port_slots_from_top`), in an index that only the viewer's code looks
  in. The game's handles keep their numbers, and the game never gets one of the viewer's.
- **Graphics.** The game's code hands each finished list of drawing commands to the port as a graphics task. The
  viewer's go to the viewer's own list, not into the game's frame (`port_gfx_divert`, `src/game_sdk.c`).
- **Loads.** The viewer loads the profile's move table and animation list, the stand-ins' models and textures, and
  once, for "Move information", the move tables of all 76 profiles. It uses the game's loader, but these loads are not
  counted as the game's (`port_res_quiet`, `src/port.c`). So the developer match's resource log and load count stay as
  they would be without the viewer.
- **The game trace.** In the trace build the trace notes nothing meanwhile (`game_trace_pause`; see
  [TESTING.md](../TESTING.md), "The game trace"). The viewer's own file is compiled there without the trace's call at
  the start of each function (`CMakeLists.txt`). So a run's trace holds the same functions, calls and frames with the
  window open as without it.

#### How the copy is made

The first time the window needs its scene, the viewer makes its copy as the game makes its own when it starts
(`make_world` in `src/dev/move_viewer_game.c`):

1. It waits until the game has read its resource table and started drawing. Until then the window says why it cannot
   make its scene yet.
2. It sets main's variables as the game starts them (`game_vars_load(0)`).
3. It takes three values from the game's, which it only reads: the resource tables `D_800482E0` and `D_800482E4`
   (where each resource is in the ROM), and the segment-1 block `D_8007E228` (the screen set-up every frame starts
   with).
4. From its own memory it borrows what the game's start-up would: the three task buffers, the four render-list records
   (each holds one graphics task's commands) and the pool of work blocks.
5. It calls `func_80001260` for the counters, then `func_80008810` for the animations. Then it turns the animations'
   sounds off (`D_8006E440 = 0`).
6. It calls `func_8002B750` for the costume records, which the game builds the first time its menus need them. The
   viewer's hold the default costumes.
7. It calls `func_8000C91C` for slots 0 and 1, the two stand-ins, as the menus start their scene (with character
   0x001 at first), and hides both.
8. At the first picture, each stand-in gets its character as the character select gives one: the costume's record
   (`func_8002B7E0`), then `func_8000CFD4`, then the textures (`func_8000C1B8` with 1, then 0). The first stand-in is
   AKI man, character 0x601 in costume 0; the second is THQ man, the same character in costume 1.

#### A picture

`move_viewer_draw` in `src/dev/move_viewer_game.c` makes one picture:

1. Each stand-in is posed (`poseEntityAtAnimFrame`). The first stand-in stands with its hips over the middle, facing
   one way; the second stands where [the place](#where-the-second-one-stands) says.
2. Its shadow is laid on the floor (`func_8000CD18`).
3. Its vertices are lit (`func_800018C4`) by a light high above, on the camera's side.
4. The camera is set (`setCameraView`, which makes the camera's matrix) and the work blocks are sorted
   (`func_80001EA8`).
5. The port builds the picture's lists from the viewer's frame record, as it does for the game's frame
   (`port_render_frame`).

Fast3D, LibUltraShip's renderer, reads the matrices, vertices and textures a list names only when it draws the list.
That is after the viewer has put the game's variables back. So the viewer first goes through the picture's lists. It
points every address that names one of main's variables (the camera's matrix `D_80048288`, for one) at the same place
in its own copy, which keeps the viewer's values until the next picture. A list of the game's that holds such an
address is copied, and the copy is used. Odd addresses are segment addresses, which Fast3D works out itself, so they
are left alone.

#### Showing the picture in the window

Each window frame, after the GUI is drawn and before Fast3D runs the game's frame (`DrawWindowFrame` in
`src/dev/inspector.cpp`), the viewer gives Fast3D a short list to run in place of the game's frame:

1. the game's frame, as it is;
2. `G_SETFB`: draw into a framebuffer of the viewer's own, 480 by 240 like the game's picture;
3. the viewer's picture;
4. `G_RESETFB`: back to the window.

The window shows that framebuffer as an image, at 4:3 as the game's picture is shown. A new picture is made only when
something has changed: the frame, the entry, the profile, the place or the view. The monitors, the frame dumps and the
Gfx Debugger still see the game's frame alone.

#### The checks

A debug build checks, after every pass, that the viewer changed nothing of the game's. Main's variables must come back
byte for byte, and the overlays' variables (the menus' or the match's) must not change at all. Otherwise the program
stops and names the section and the offset that changed.

To check a whole run, play the same match twice: once with `gMoveViewerShown` set to 1 in the settings file, and once
with 0. From the `turnbuckle-dive` folder, the first time:

```
./build/debug/turnbuckle-dive --dev-match --seed 7 --time-limit 1 --wr-log on.txt
```

and the second time:

```
./build/debug/turnbuckle-dive --dev-match --seed 7 --time-limit 1 --wr-log off.txt
```

With no ROM path at the end, the program uses `$TD_ROM`, else `baserom.z64`. The two wrestler logs are the same byte
for byte, and so are two `--res-log` files made the same way.

The byte-order build (`TD_ORDER_CHECK`; [TESTING.md](../TESTING.md), "The byte-order check") has no Move Viewer, and
the window says so. That check follows the widths the game's code writes in memory. The viewer's copying is not game
code, so the check would take the viewer's values for the game's.

## Extra Characters

- Open it with F1, then **Enhancements**, then **Extra Characters**. Tick **Use the extra places**, then pick a
  character for each place you want.
- It offers 25 characters: Giant-Stinger (`0x20A`), the eight managers, the five valets, and eleven wrestlers with no
  name in the game, who fight with Sting's moves.
- For each character in a place you can set its Name, Height, Weight, Move Profile (whose moves it fights with) and
  Head Model (whose head it wears).
- The places are kept in the settings file. Each character's own data and costumes are kept in
  `td-extra-characters.json`.
- A change takes effect at the next frame while the menus run. During a match it waits until the match ends.

### How to use it

1. Press F1 to show the menu bar. Open **Enhancements** and choose **Extra Characters**.
2. Tick **Use the extra places**. Unticked, every select page is the original game's.
3. Under **nWo Red (page 2)**, **EWF (page 8)** and **DAW (page 9)**, each place has a list. Pick a character, or
   "(none)". The list shows the managers and valets first, then the wrestlers with no name, Giant-Stinger first. A
   character already in another place is greyed out: a character can have one place only.
4. While a change waits to be put in place, the window shows "(next frame)", or "(after this match)" during a match.
5. Under **The characters in the places**, click a character's heading to open its section. The heading shows its
   name, its id, its wrestler number and its page.
6. Change its fields (table below). A text field left empty means the default, which shows greyed in the field. A text
   that does not fit shows a red message beside the field, and the game keeps the last text that fit.
7. **Back to the defaults** gives the character its default name, size, moves, head and costumes again.
8. On the select screen, the characters appear under the page's own wrestlers, in the order of their places. An empty
   place leaves no gap.

| Field | What it sets |
| :-- | :-- |
| Name | The name, written as the game writes its names. The *long name* is the text without its marks. The *short name*, which the menus show where room is short, is the text between `<` and `>`. Text between `{` and `}` goes into the short name only. "Giant-<Stinger>" gives "Giant-Stinger" and "Stinger". A long name holds 1 to 24 characters and a short one 1 to 10, from space to `~` (the characters the game's font has). |
| Height, Weight | As the game writes them (`6'7"`, `300lbs.`): 1 to 8 characters, from space to `~`. |
| Move Profile | Whose profile, moves and animations it fights with. It keeps its own look, name and sounds. See [Move Profile](#move-profile). |
| Head Model | Whose head it wears: the face, the hair, the neck, and the skin tone the head gives the body. See [Head Model](#head-model). |

The window marks some names wherever it lists them:

- `*` marks a *stand-in*: a character whose name in the game's data names someone it does not show (list below). Its
  section has a note saying who it really is, and the lists show the note when the pointer rests on its name.
- `**` marks Giant-Stinger, whose name is the port's. A footnote under the places says so.

| Setting (in `turnbuckle-dive.cfg.json`) | What it keeps |
| :-- | :-- |
| `gExtraCharactersShown` | Whether the window is open. |
| `gExtraCharacters.Enabled` | "Use the extra places": 1 on, 0 off (the default). |
| `gExtraCharacters.Place1` to `Place10` | The character id in each place, 0 for none. Places 1 to 4 are on nWo Red, 5 to 7 on EWF, 8 to 10 on DAW. |

The settings file is in the folder the program starts from. The window saves a choice as soon as it is made.

### The characters

The window offers 25 characters ([CHARACTERS.md](../CHARACTERS.md) lists every character):

| Characters | Default name and size | Wrestler number |
| :-- | :-- | :-- |
| `0x20A`, a big wrestler with Sting's white-face head. The game has no name for him. | Giant-Stinger: "Giant-<Stinger>", 6'7", 300lbs. | 77 |
| The eight managers, `0x801` to `0x808` | The game's own name entry | 64 to 71 |
| The five valets, `0x901` to `0x905` | The game's own name entry | 72 to 76 |
| Eleven wrestlers with no name, who fight with Sting's profile, moves and animations: `0x006`, `0x102`, `0x103`, `0x104`, `0x109`, `0x10A`, `0x10C`, `0x20B`, `0x30A`, `0x402`, `0x906` | "Unnamed" and the id, until you name them ("<Unnamed> 006"), with Sting's size: 6'3", 252lbs. | 78 to 88 |

A *wrestler number* is the number the game files a wrestler's costumes under (see [Costumes](#costumes)).

Five managers and valets are stand-ins. Their name entries in the game's data name someone they do not show:

| Character | Who it really is |
| :-- | :-- |
| `0x806` Ted Debisas | Wears Vincent's head. |
| `0x807` James Bandenderg | Wears Vincent's head. |
| `0x903` Jackreen | The intro's Sting, in white face paint and a trench coat, with a bat. |
| `0x904` Sister Sherri | Sting: his heads, his profile, moves and animations. |
| `0x905` Woman | The intro's truck driver. The port's default name for it is "Trucker". |

The others keep the game's names (`extra_stand_in` in `src/extra_characters.c`).

### What they do in the game

- A character in a place is a wrestler like the others. A manager or valet fights in the ring wherever it is a player:
  picked, drawn as an opponent, or running in.
- A singles match also brings each wrestler's manager to ringside. A manager that comes that way stays a manager, as
  in the original game.
- The battle royal's line-up, which takes its wrestlers from the pages, can include them.
- The game's Costume Change menu works for them as for every wrestler: four costumes, each with its names and colours.
- They can win a title. When a title is held by a character that no page has any more (the setting turned off, or its
  place given to another), the title goes back to its original holder, as a new save has it. This is checked when the
  save loads and whenever the setting changes.
- With the Championship's **Extended pool** on (F1, Enhancements, Championship; `gChampionshipExtendedPool`), a U.S.,
  World or TV title run can draw them as contenders: see [Championship runs](#championship-runs).

### The file td-extra-characters.json

The file sits beside the settings file (`src/dev/extra_file.cpp`). It holds only your own text and choices, no data
from the ROM. Deleting it gives every character its defaults back.

It has two sections. `characters` is this window's. `profiles` is the [Profile Move Editor](moves-and-characters.md#the-profile-move-editor)'s.
Each window writes only its own section and keeps the other as it is.

```json
{
  "characters": {
    "0x20A": {
      "name": "Giant-<Stinger>",
      "height": "6'7\"",
      "weight": "300lbs.",
      "movesFrom": "0x000",
      "headFrom": "0x201"
    }
  }
}
```

- A character has an entry when you changed it, or when the game's Costume Change menu changed its costumes. The key
  is its id (`"0x20A"`).
- `name`, `height` and `weight` are left out when empty. Left out or empty means the default.
- `movesFrom` is a character id, `"0x000"` for its own moves. `headFrom` is a character id, `"0x000"` for its own head.
- `costumes` is there only when the game's menu changed them: a list of four costumes, each written like
  `{ "name": "Giant-Stinger", "short": "Stinger", "look": "00000F0F" }`. `name` is the long name, `short` the short
  name. `look` is the four values the save keeps of a costume, as 8 hexadecimal digits: the head ("Mask"), the look,
  colour 1 and colour 2 (record bytes +0x24, +0x25, +0x27 and +0x28).
- A name's byte past `~` (a symbol of the Costume Change menu's keyboard, such as ♂) is written `\xHH`, and a backslash
  `\x5C`.
- The file is written whole to `td-extra-characters.json.new` first, which then takes the old file's place.

When the file is read:

- If it is not JSON, every character keeps its defaults, and the program prints why. The next change writes a new
  file in its place, so whatever the broken file held is lost.
- If a character's costumes are not as the port writes them, it keeps the game's costumes.
- Every text is checked again before it reaches the game, because the file can be changed by hand. A text that does
  not fit, a Move Profile or Head Model the window would not offer, or a costume name with a byte the game cannot show,
  gives way to the default.
- An older file may hold the game's name `<Woman>` for `0x905`. The window then uses `<Trucker>` instead, and renames
  the costume names that came from the old name (`extra_saved_name`). A costume name you typed in the game stays.
- An older version called the file `td-alt-wrestler.json`. When only that file is there, the port renames it the
  first time it needs the file.

The test `extra_file` (`tests/extra_file/main.cpp`) checks the renaming, the sections and a broken file.
[TESTING.md](../TESTING.md) says how to run the tests.

### How it works

#### When a change takes effect

1. The window hands each change to `src/extra_characters.c`, which keeps it waiting.
2. Each frame, if a change waits and the menus' code (overlay 1) is loaded, the port puts it in place
   (`extra_characters_apply`), between two of the game's frames.
3. During a match (overlay 2) it waits, because a match looks the name entries up as it goes.
4. When the program starts, the saved choices are put in place before the game's first frame (`src/dev/dev_boot.c`).

#### Putting a character on a page

The game keeps its names in `lookupSubTables` (`D_8003A4F8`), 13 tables of name entries. Tables 0 to 8 are the select
screen's nine pages, table 9 the managers and table 10 the valets. A name entry holds the character id, the name,
height and weight texts, the entrance, the manager, and the wrestler number. A page shows nine wrestlers at most. nWo
Red (5 wrestlers), EWF (6) and DAW (6) have room, and none of their wrestlers has to be unlocked. So a character in a
place never takes the place of one the player unlocks.

`extra_characters_apply` does this:

1. Each character gets a name entry of the port's. A manager or valet gets a copy of its own entry, with its own
   number and entrance; tables 9 and 10 keep theirs. Giant-Stinger and the wrestlers with no name get a new entry,
   with a number from 77 up. The entry holds the window's name, height and weight, and no manager comes to ringside
   with it.
2. The page's table points at a list of the port's: the page's own entries, then the extra ones in place order. Its
   count grows by as many, also in `D_8003A4FC` (the same tables in the N64's layout, where four game functions read
   the counts).
3. Every game function that goes through the pages sees them: the select screen and the battle royal's line-up.
4. A search by character id goes through the tables in order. So it finds a manager's entry on its page before its own
   in table 9: the manager counts as a member of that page's group.
5. With the setting off, each page points at the game's own list again, with its own count.

The game has no name entry for Giant-Stinger or the wrestlers with no name, so they have no wrestler number of their
own. The port gives them 77 to 88. On PC the game's costume memory has room for 96 numbers instead of 80
(`PORT_WRESTLER_NUMBERS` in the decompilation's `include/port.h`), so these numbers fit.

#### Costumes

The *costume memory*, `D_8003A594`, holds four costume records for each wrestler number. A record is 0x2A bytes: the
long name, the short name (from +0x19), then five appearance bytes from +0x24. The game builds all the records from the
name tables (`func_8002BAB8`). The game's save keeps costumes for the first 64 wrestler numbers only, and these
characters have higher ones. So the port keeps their costumes in `td-extra-characters.json`:

1. When the game's Costume Change menu changes an extra character's costumes (Decision, or back to the defaults), the
   game calls `port_extra_costumes_changed`. The port copies the four records, and the window saves the file.
2. Each time the game builds its costume records afresh, `func_8002BAB8` calls `port_costume_memory_built`, and the
   port puts back the costumes it keeps. That happens the first time the menus need the records, and when a new save
   gives every wrestler the default costumes.
3. Each `extra_characters_apply` builds the four records of all 25 characters again, and puts back the kept costumes of
   those in a place. So a character taken off a page has the game's costumes again.
4. A new name typed in the window renames all four kept costumes.

#### Move Profile

A manager's or valet's own profile marks it as a ringside companion: it starts on the floor, and it cannot grapple or
block ([CHARACTERS.md](../CHARACTERS.md)). So in a place it fights with the profile, moves and animations of a wrestler
it borrows them from.

- By default a manager or valet borrows from the first wrestler on the pages that it comes to ringside with in the game
  (that wrestler's name entry names it as manager). With no such wrestler, it borrows Sting's (`0x001`).
- Sister Sherri (`0x904`) already has Sting's profile, so she keeps her own. Giant-Stinger and the wrestlers with no
  name keep their own too.
- You can pick "its own", or any wrestler on the game's pages.
- While the edited move profiles are on, the list starts with each one you changed (a move given, a name, or another
  profile to start from), by the name given to it. One that is turned off, or left unchanged, is not listed. A
  character given such a profile goes back to its default moves, and the field says "(not used: its default moves)".
- A manager or valet that owns an edited move profile (`0x806`, `0x807`, `0x903` and `0x905`) plays that profile
  while it is in use, even with "its own" chosen. See the [Profile Move Editor](moves-and-characters.md#the-profile-move-editor).

The match asks the port for each wrestler it loads, and for a wrestler who runs in (`port_moves_from`). It does not
ask for a manager that a singles match brings to ringside with its wrestler, so that one stays a manager.

#### Head Model

Head Model takes no question from the game's code. The game keeps a list of heads for each character, `D_80032B44`:
for each bank of characters, the address of each character's list of head records, ending with an empty entry
([CHARACTERS.md](../CHARACTERS.md), "The heads"). A costume picks a head by its place in that list.

1. For a character in a place with a Head Model, the port writes the other character's own list into the character's
   entry of `D_80032B44`. It never chains: it uses the other character's own list, not one that character borrows.
2. Every game function that looks the character's heads up then finds that list:
   - `buildPlayerBodyParts` (which builds a player's 3D body) takes the shapes from it;
   - `func_8000C1B8` takes the pictures and palettes;
   - the functions that set up a player slot, such as `func_8000C91C`, take the skin tone from it, which the game then
     gives the body's bare skin;
   - `func_8000B41C` counts the heads the Costume Change menu offers.
3. The lists themselves stay as they are. Characters share them: Sting's serves `0x006`, Jackreen and Sister Sherri
   too.
4. After a change, a player slot (0 to 3) that wears the character, and whose head number its new list lacks, takes
   the first head (`D_8007DFB0[slot] = 0`). The game does the same when it sets a slot up.
5. With the setting off, or the character out of its place, its entry holds its own list again.

What this means for you:

- It wears that head wherever the game builds its 3D model while it has a place: the select screen, the Costume Change
  menu, a match, ringside and the intro.
- The Costume Change menu then offers that character's heads (its "Mask"), so each costume can wear any of them.
- Only the 3D model changes. The select screen's picture stays the character's own.
- A model already on screen keeps its old head until the game builds it again.

Any head fits any body. Every look of every body type has an entry for each of the three skin tones (`D_800360F0`,
which `func_8000C1B8` reads). A player slot has room for 700 vertices (`func_8000C91C`). Measured from the ROM's
tables, the largest head on the largest body takes 641 of them, against 627 for the game's own largest pair.

#### Championship runs

With **Extended pool** on, a U.S., World or TV title run can also draw the characters in the places that fight in the
ring (`extra_ring_number` in `src/extra_characters.c`):

- Giant-Stinger and the eleven with Sting's profile, always.
- A manager or valet whose Move Profile is another's, or whose own profile is a wrestler's: Sister Sherri, and the four
  that own an edited move profile while it is in use.
- Not a manager or valet that plays its own profile: it stays outside the ring.

They join the other added contenders: the EWF and DAW wrestlers, and the seven unlockable wrestlers, once unlocked,
where a title leaves them out.
Together the added get the chances of one group: each run, the port picks as many of them as an average group of the
title's own contenders has, and only those can be drawn (`src/championship_draw.c`). The game's draw asks for the
picked characters after the wrestler numbers 1 to 63 (`port_extra_number`). A picked character that is no longer in a
place, or no longer fights in the ring, is not given.

The Extended pool also turns on **Fix opponent shuffle** (`gChampionshipShuffleFix`), which shuffles every run's
opponents fairly. Both take effect from the next run. [The Match Inspector page](f1-menu-and-windows.md#3-the-match-inspector) describes the
Championship menu in full.

#### Titles

The save keeps the holders and challengers of the five titles at `D_8007EF30` + 0x14E and + 0x15A; the Tag Team title
also keeps a partner for each, at + 0x158 and + 0x164. When the save's titles are read (`port_titles_loaded`), and
after every `extra_characters_apply` from then on, the port checks each one:

1. Is the holder (or challenger) on one of the nine pages now, the port's places included?
2. If not, it gets the title's original holder (or challenger) back, from the game's table of cups, as a new save has
   it.
3. A Tag Team pair goes back as a pair.

## The Profile Move Editor

- Open it with F1, then **Enhancements**, then **Profile Move Editor**.
- It edits five profiles. Only characters the original game never puts in a match play them.
- Nothing reaches the game until you tick **Use the edited move profiles** (setting `gProfileMoveEditor.Enabled`).
- A change shows from the next match: the game loads a wrestler's moves only when a match starts.
- Every change is saved at once in `td-extra-characters.json`, in its `profiles` section.
- Moves can be given only while the game runs from its archive (`revenge.o2r`), as it does when started normally.

### How to use it

1. Start the game normally. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive
   ```

   The developer modes (`--dev-boot`, `--dev-match`) read the ROM, not the archive, so the editor cannot give moves
   there. Add `--archive FILE` to one of them, with the path of `revenge.o2r`, to edit there too.
2. Press F1 to show the menu bar. Open **Enhancements**, then **Profile Move Editor**.
3. Tick **Use the edited move profiles**. While it is off, the game plays the five profiles as it has them.
4. Pick the profile to edit in **Profile**. The five are listed [below](#the-five-profiles).
5. Optional: type a **Name**, up to 24 characters. It is kept when you leave the field. Extra Characters shows it.
6. Optional: pick what it **Starts from**, its *base*. This is the wrestler's profile whose values, moves and
   animations it begins with. All five start from Giant-Stinger's, 0x1C7. Changing the base keeps the moves you gave.
7. Find the row of the move to change. Each row is one *entry* of the move table (one slot for one move).
   - **Filter** keeps the rows whose number, kind, description, move or source has what you type.
   - **All moves** lists counters, taunts and poses too. Without it, the list shows grapples, strikes, turnbuckle
     moves and dives, plus every entry you have already changed.
8. Open the row's **From** list and pick a move. The field at the top of the list finds a profile, a move or an entry
   by what you type. The first choice, **Its own**, puts back the base's move.
9. If the move cannot be given, a red line says why, and the entry keeps its move.
10. Press **Show** to play the entry in the Move Viewer. The viewer only shows moves; it never changes them.
11. Start a new match to play the change.
12. To let another character use an edited profile, open Extra Characters and pick it in that character's **Move
    Profile** list (see [Extra Characters](moves-and-characters.md#extra-characters)).

**Put every move back** gives every entry the base's move again. It asks first ("Put them back" or "Keep them"). The
name and the base stay.

#### The five profiles

Each is played only by a character the original game never puts in a match: one with no name, or one with the name of
someone it does not show (see [Extra Characters](moves-and-characters.md#extra-characters)). So no wrestler of the game changes.

| Profile | Played by |
| :-- | :-- |
| 0x1C7 | 0x20A, Giant-Stinger (no name in the game) |
| 0x152 | 0x806, "Ted Debisas", a manager who wears Vincent's head |
| 0x131 | 0x807, "James Bandenderg", a manager who wears Vincent's head |
| 0x182 | 0x903, "Jackreen", the intro's Sting |
| 0x206 | 0x905, Trucker, the intro's truck driver |

Why these five:

- The intro shows 0x903 and 0x905. It loads their profiles and animation lists ([func_800C33F4][f-33f4]) but never
  their move tables. It does not take their animations from them either: with all five profiles replaced by
  another wrestler's, the intro looks the same, pixel for pixel.
- The original game never loads the other three.
- The eleven characters with no name, and "Sister Sherri", use Sting's profile. They have none of their own to give.

Four of the five are managers' and valets' profiles. Their own values keep a character outside the ring with no
grapples. A base's values replace them, so a character that plays one of these wrestles in the ring like any wrestler.

#### The window's table

| Column | What it shows |
| :-- | :-- |
| Entry | The entry's number in the move table, such as `0x012`. |
| Kind | Grapple, Strike, Turnbuckle, Dive, Counter, Taunt or Other (`src/dev/move_entries.h`). |
| What it is | Where and how the game starts the entry, from the Move Viewer's table. |
| Move | The move it holds now: a field for the move's name, and its *move id* (the game's number for the move). |
| From | "Its own" (the base's move), or the profile the move comes from, with its entry when that is another one. |
| (button) | **Show**: plays the entry in the Move Viewer. |

Move names are the Move Viewer's (see [Names](moves-and-characters.md#names)). They are kept by move id in `td-move-info.json`.
A name typed in either window shows in both, in every entry that holds the move.

#### The settings and files

All of these live in the folder the program keeps its files in: the folder that holds the program, or `$SHIP_HOME` on
Linux when it is set.

| Name | File | What it keeps |
| :-- | :-- | :-- |
| `gProfileMoveEditor.Enabled` | `turnbuckle-dive.cfg.json` (the settings file) | The on/off: 1 on, 0 off. Off at first. |
| `gProfileMoveEditor.Profile` | `turnbuckle-dive.cfg.json` | Which of the five the window shows, 0 to 4. |
| `gProfileMoveEditor.AllMoves` | `turnbuckle-dive.cfg.json` | The **All moves** tick. |
| `gProfileMoveEditorShown` | `turnbuckle-dive.cfg.json` | Whether the window is open. |
| `profiles` section | `td-extra-characters.json` | Each profile's name, base and moves. |
| (move names) | `td-move-info.json` | The names given to moves, by move id. |

`td-extra-characters.json` also holds Extra Characters' own `characters` section. Each window reads and writes only its
own section. The `profiles` section looks like this:

```json
{
  "profiles": {
    "0x1C7": { "moves": { "0x012": { "from": "0x137" }, "0x003": { "from": "0x137", "entry": "0x017" } } },
    "0x182": { "name": "Crow", "base": "0x1EE", "moves": { "0x012": { "from": "0x1B2" } } }
  }
}
```

- Each key is one of the five profiles. It is written only when it has a name, a base other than 0x1C7, or a move.
- `name`: its name. `base`: the profile it starts from, left out for 0x1C7.
- Each key under `moves` is an entry. `from` is the profile its move comes from. `entry` is that profile's entry,
  written only when it is not the key's own number; left out, it means the same entry.
- A key that is none of the five is kept in the file but not used.
- The port reads the file as it starts. A change it cannot make is left out: the program prints why on the terminal,
  the window shows it in red, and that entry keeps the base's move.
- Deleting the section puts every profile back to Giant-Stinger's, with no name and no move given.

### How it works

#### Entries and moves

- A profile is three resources in a row: the profile P (0x40 bytes of values), its move table P + 1 and its animation
  list P + 2. (A *resource* is one numbered piece of the game's data in the ROM.)
- The move table has 279 entries, each six 32-bit words. The animation list has 763 16-bit values.
- `D_80030570`, a table in the game, says where each entry's animations start in an animation list. It is the same for
  every profile.
- A *move* is a group of entries. After a front grapple come the four entries the receiver reverses it with (the
  receiver's profile picks one, [func_800A8D14][f-8d14]). Before a catch comes its reach. After a strong
  strike comes the counter done to it. And so on (`kMoves` in `src/move_set.c`).
- The window lists one entry for each move, the move's *own entry* (`move_set_lead`). The rest of the group comes
  with it.

#### Which entry takes which move

Entries started in the same place and the same way, told apart only by strength, button or direction, take each
other's moves, from any profile (`kGroups` in `src/move_set.c`). The game's own profiles already have the same moves
in different entries of most of these groups.

- Front grapples with reversals: weak B, strong A and strong B, each with or without up or down (0x003, 0x008, 0x00D,
  0x012, 0x017, 0x01C, 0x021, 0x026, 0x02B). The move's four reversals come with it.
- Front grapples, weak A (0x000, 0x001, 0x002). They have no reversal entries, so they take only each other's moves.
- Grapples from behind (0x03D to 0x040). Catches of a running opponent (0x047, 0x04B, 0x04F, 0x053). Grapples off the
  ropes (0x05A, 0x05F, 0x064, 0x069). Across the ropes with the opponent on the apron (0x07C, 0x07D), and from the apron
  (0x080, 0x081).
- Strikes close (0x093, 0x094), far (0x095, 0x096) and at an opponent off the ropes (0x097, 0x098). Strong strikes
  (0x09D, 0x09F) and running strikes (0x0A1, 0x0A3, 0x0A5), each with the counter done to it. Strikes on a downed
  opponent, lying either way (0x0AF, 0x0B0).
- From the top rope onto a standing opponent, in the ring or to the floor (0x0D1, 0x0D8), and onto a downed one (0x0D5,
  0x0D9). Running dives to the floor (0x0DA, 0x0DB). From the top rope onto an opponent a partner holds (0x0E8, 0x0E9).
- Shown only with **All moves**: the reversals of grapples from behind (0x044, 0x045), catching a kick and following
  up (0x09B, 0x09C), and the taunts, poses and victory (0x0BC, 0x0BD, 0x0BE, 0x0C3).
- Every other entry takes only the move of the same entry in another profile. This includes the specials (in front,
  from behind, catching a runner, off the ropes, off the top rope, from the apron). No move of the game is in two
  specials. It also includes the grapples of a downed opponent, the turnbuckle grapples, and entries no other shares.
- Two entries trade only when they have the same *shape*: as many entries in the move, each with as many animations
  (`move_set_fits`, which measures them with `D_80030570`).

#### What comes with a move

1. The whole group of entries is copied, each entry with its animations from the source's animation list. The
   source's first entry goes into the first entry of the target's group, and so on.
2. A move that leads into a *hold* names it (`unk3A7`, one of the hold entries 0x0EF to 0x10F). The hold comes too.
3. The base keeps every hold that one of its own remaining moves leads into, and every hold that no move names.
4. The copied hold goes into the same hold entry when the base does not keep it. Otherwise it goes into the first free
   hold entry with as many animations. The move's link is changed to name that entry.
5. Two given moves from one profile that lead into the same hold share one copy.
6. Nothing else changes. The move's power, damage and the rest are the source profile's.
7. A move that goes on into another move when it ends (`moveCode`) names an entry, not a move. So it goes on into the
   base's move in that entry.

#### What is refused

The window shows the reason in red, and the entry keeps its move:

- the move's hold finds no free hold entry, or its hold is missing from its own profile's table;
- any move of a manager's or valet's profile, whose entries hold other moves;
- a strong B grapple (0x021, 0x026, 0x02B) of a profile whose B grapples make a *combo*, into any entry;
- any move into a strong B grapple when the base's B grapples make a combo (the game plays those as a combo);
- an entry the other profile leaves empty;
- the base's own move in the same entry, which is the move it already has;
- a move of an entry this entry does not take (only a file changed by hand can ask for one);
- any move while the profiles' tables cannot be read (the game is not running from its archive).

A profile's ability bits sit at its +0x38. Bit 0 (0x1) means its B grapples make a combo. Bit 1 (0x2) or bit 41
(0x20000000000) means it has no grapples: a manager or a valet. Such profiles are never offered as a base.

#### How an edited profile reaches the game

1. When the window starts, it gives the editor `D_80030570`, reads the file and reads the on/off setting
   (`AddProfileMoveEditorWindow`). Runs without the window (`--headless`) therefore play the game's own profiles.
2. When a match starts, the game loads each wrestler's three resources ([loadPlayerResourceSet][f-lprs]).
3. The game's resource loader ([func_80003684][f-3684]) calls `port_res_loaded` (`src/port.c`) after each one.
4. `port_res_loaded` puts the resource into the PC's byte order (`res_convert`), then calls `move_set_loaded`.
5. `move_set_loaded` acts only on the three resources of the five profiles. It does nothing when the edited profiles
   are off, unless the Move Viewer is doing the load: the viewer always gets them.
6. It also leaves 0x1C7 alone while it has no move given and starts from itself.
7. If the profile changed since it was last built, it builds it (below).
8. It copies the built bytes over what the game loaded: the base's values over P, the new table over P + 1 and the new
   list over P + 2.

Building a profile (`build` in `src/move_set.c`) runs none of the game's code:

1. Read the base's tables and each source profile's tables from the game's archive, in the PC's byte order.
2. Check each change, and leave out the ones that are refused (above).
3. Give out the holds. If a change finds no free hold entry, leave it out and give out the holds again.
4. Copy each given move's entries and animations, then each hold, then fix each move's link to its hold.

If the tables cannot be read, the program prints once that the edited profiles keep the game's, and the game gets its
own tables.

#### Who plays an edited profile

- While the edited profiles are on, the profile's owner plays it, wherever the game puts the owner: in an Extra
  Characters place, or in the developer match with `--wrestlers`. An owner whose profile you have not changed plays
  Giant-Stinger's profile.
- A character in an Extra Characters place whose **Move Profile** names the profile plays it too.
- The **Move Profile** list starts with each edited profile you changed, by its name (`move_set_offered`). It offers
  them only while the edited profiles are on.
- If the edited profiles are off, or the chosen one is unchanged or cannot be used, that character wrestles with its
  default moves instead (`port_moves_from` in `src/extra_characters.c`).

## The game's functions on this page

Some functions these windows use are explained on other pages: the resource loader `func_80003684` on
[How the port runs the game](how-the-port-runs-the-game.md); the scene and model functions (`func_80001260`,
`func_80008810`, `func_8000C91C`, `func_8000CFD4`, `func_8000C1B8`, `func_8000CD18`, `func_800018C4`, `func_80001EA8`)
on [Drawing](drawing.md); `func_800D427C`, which starts an animation, on
[The F1 menu and its windows](f1-menu-and-windows.md).

### func_800A7C40: starts a move (address 0x800A7C40)

Sets a wrestler's current move to one entry of a move table, and unpacks that entry into the wrestler's record.

```
func_800A7C40(w, owner, entry):
    w->moveOwnerId = owner      (whose move table the move comes from)
    w->moveId = entry           (which entry of it)
    find that owner's move table in D_80075468
        (each wrestler's copy of its table, 0x1A30 bytes apart; the entries start at +0x10)
    unpack the 0x18 bytes of the entry into w->move (unpackMoveRecord)
    if entry is below 0xEF (not a hold):
        set or clear the wrestler's flag 0x4000000000000000, as bit 0x8000 of the move's flags says
```

File: `source/src/code_8009D7A0/func_800A7C40.c`. `unpackMoveRecord`, beside it, takes the six words apart into fields
of 3 to 12 bits.

### func_800D00FC: picks the move of a grapple (address 0x800D00FC)

Runs during a grapple, with the grappler's pad. It picks the entry to play, or starts a paired action.

```
func_800D00FC(self, opponent, pad):
    (self: the wrestler who grabbed; self->grappleCtx: what kind of grapple it is;
     pad: the buttons and directions, A = 0x8000, B = 0x4000, up = 0x800, down = 0x400)
    a few kinds of grapple are handled first, each with entries of its own:
        across the ropes (grappleCtx 0x300) and off the ropes (grappleCtx 0x80): entries 0x5A to 0x82
    in an ordinary grapple (grappleCtx bit 0x400):
        if grappleCtx has all of 0x200003 (a special is ready): entry 0x3A in front, 0x41 from behind
        if a special is available (grappleCtx 0x1) and A and B are pressed together:
            entry 0x3C (0x43 from behind) of the opponent's table: the opponent's own special, stolen
        if the profile makes combos (bit 0 at profile + 0x38), in a strong grapple in front, with B:
            start the combo (paired actions 0x4B and 0x4C)
        if neither A nor B is pressed: return 2 (nothing yet)
        from behind (grappleCtx 0x40): entry = D_800E3C38[strong][button][1 if any direction, else 0]
        in front: entry = D_800E3C20[strong][button][direction]
            strong: bit 0x2 of grappleCtx (the button was held 8 ticks or more)
            button: 0 for A, 1 for B
            direction: 1 for up, 2 for down, else 0
        start that entry (func_800A7C40)
        a few more cases for moves at the ropes or on the apron are not described here
        ask whether the opponent reverses it (not traced here): return 3 if so, else 0
```

File: `source/src/code_800BBA00/func_800D00FC.c`.

### func_800D5438: finds the animation of the current move (address 0x800D5438)

Gives the animation id of step `n` of a wrestler's current move.

```
func_800D5438(w, n):
    first = D_80030570[w->moveId]       (where this entry's animations start in an animation list)
    list = the animation list of the wrestler whose table the move is from (w->moveOwnerId)
        (on PC D_8007C5B8[owner]; on the N64 D_8007C438 + 0x180 + owner * 0x600)
    return list[first + n] + 0x110B
```

File: `source/src/code_800BBA00/func_800D5438.c`.

### func_800CBE28: the holder's side of a hold (address 0x800CBE28)

Runs once a frame for a wrestler holding another. `D_800FAF5C` is the wrestler being updated (here the holder) and
`D_800F9B00` its opponent.

```
func_800CBE28():
    step 0:
        start the hold's own entry: 0xEF + move.unk3A7 (the move's link to its hold) (func_800A7C40)
        play its animation 0 (func_800D5438 with 0) with mode 1 (func_800D427C)
        go to step 1
    step 1:
        unless the move's flag 0x400000 is set: keep the two in place against each other (not traced further)
        note signals in pairSignals (some come from the held wrestler's code)
        when the animation has run out, or signal 0x10 is set without 0x08:
            if any of the signals 0x21F is set:
                ending = 6 for signal 0x10, 4 for 0x200 or 0x008, else 2
                play that animation of the entry with mode 0
                    (in state 0x38: the current animation plus "ending" instead)
                go to step 2
    step 2:
        when the animation has run out: end the hold, and go on to the next action
```

File: `source/src/code_800BBA00/func_800CBE28.c`.

### func_800CA758: the held wrestler's side of a hold (address 0x800CA758)

Runs once a frame for a wrestler being held. `D_800FAF5C` is the held wrestler and `D_800F9B00` the holder.

```
func_800CA758():
    step 0:
        play animation 1 of the holder's entry (func_800D5438 on the holder) with mode 1
        set the escape timer (escapeTimer) from the match's rules and the two wrestlers
        go to step 1
    step 1:
        count the escape timer down (another check, not traced here, can count it faster)
        when it runs out: give the holder signal 2 (an escape)
        when the holder has picked its ending (its signal 0x20):
            ending = 7 for the holder's signal 0x10, 5 for 0x008, else 3
            play that animation of the holder's entry with mode 6
                (in state 0x39: the holder's current animation plus 1 instead)
            go to step 2
    step 2:
        when the animation has run out: go on to the next action
    steps 3 and 4: another way out of the hold, not traced here
```

For signal 0x200 alone, the holder takes animation 4 and the held wrestler animation 3. Why is not traced yet.

File: `source/src/code_800BBA00/func_800CA758.c`.

### func_8002B750: makes the costume memory (address 0x8002B750)

Makes the costume records the first time something needs them.

```
func_8002B750():
    if the costume memory D_8003A594 does not exist yet:
        borrow it: 4 records of 0x2A bytes for each wrestler number
            (80 numbers on the N64; 96 on PC)
        build every record from the name tables
        return 1
    return 0
```

File: `source/src/main/func_8002B750.c`.

### func_8002B7E0: finds a character's costume record (address 0x8002B7E0)

Gives the record of one costume of one character: its names and its look.

```
func_8002B7E0(character, costume):
    look for the character's name entry in the 11 name tables (lookupSubTables; counts in D_8003A4FC)
    if no table has it: use the blank entry D_8003A59C
    number = the entry's wrestler number
    if number is 1 to 79 (on PC: 1 to 95) and costume is 0 to 3:
        return record (number * 4 + costume) of the costume memory D_8003A594
    else:
        return the first record (the fallback)
```

File: `source/src/main/func_8002B7E0.c`.

### func_8002BAB8: builds every costume record (address 0x8002BAB8)

Fills the costume memory with the default costumes of every wrestler number, from the name tables.

```
func_8002BAB8():
    out = the costume memory D_8003A594
    for each wrestler number 0 to 79 (on PC: 0 to 95):
        find the name entry with that number in name tables 0 to 10 (lookupSubTables)
        if no entry has it: use the blank entry D_8003A59C
        for each of the 4 costumes:
            write the costume's 0x2A-byte record from the entry (buildWrestlerNameRecord)
    on PC: tell the port the records were built afresh (port_costume_memory_built)
```

It runs the first time something needs the records, and when the menus make a new save.

File: `source/src/main/func_8002BAB8.c`.

### func_8000B41C: counts a character's heads (address 0x8000B41C)

Says how many heads a character has, which is how many the Costume Change menu offers.

```
func_8000B41C(character):
    list = D_80032B44[bank][index]     (bank: bits 8 to 12 of the id; index: its low 5 bits, less 1)
    count the entries of the list up to the first empty one
    return the count
```

File: `source/src/main/func_8000B41C.c`.

### loadPlayerResourceSet: loads the wrestlers' moves for a match (overlay 2, address 0x800B7BC4)

Loads each wrestler's profile, move table and animation list when a match starts. Overlay 2 is the match's code. (An
*overlay* is code the game loads into one shared memory area only when it needs it.)

```
loadPlayerResourceSet():
    for each of the four player slots:
        charId = D_800FACEA[slot] (the character in that slot; -1 for none)
        if there is one:
            P = its profile's resource, from D_80038A64 (for each bank of characters, each one's profile resource)
            on PC: if Extra Characters gives it another character's moves (port_moves_from), P = that character's
                profile, unless it is a manager that a singles match brings to ringside
            load P, P + 1 and P + 2 into the slot's places (func_80003684 each time, so port_res_loaded sees all three)
```

File: `source/src/code_8009D7A0/loadPlayerResourceSet.c`.

### func_800A8D14: picks a grapple's reversal (overlay 2, address 0x800A8D14)

Picks which of a grapple's four reversals the receiver uses.

```
func_800A8D14(w, other):
    (w: the wrestler doing the grapple; other: the wrestler receiving it)
    pick a 400-byte block of the table at D_80064AD8 + 8, by byte 0x20 of other's profile
    read value number w->move.unk38C from that block (2 bits each, so 0 to 3; what unk38C counts is not traced yet)
    return w->moveId (the grapple's entry) + that value + 1: one of the four entries after the grapple
```

File: `source/src/code_8009D7A0/func_800A8D14.c`.

### func_800C33F4: loads a character shown by the menus (overlay 1, address 0x800C33F4)

Loads a character that the menus' code (overlay 1) shows on screen, such as in the intro. It does one step a frame.

```
func_800C33F4(a):
    w = the record of shown character "a" (D_800E79B8 + a x 0x6D0)
    if a shown character has already done a load step this frame (D_800D5E84): stop
    if a load is under way (w + 0x6BA counts its steps left, from 4):
        step 3: load the character's profile P (found in D_80038A64) into the start of w
        step 2: load its animation list P + 2 into w + 0x40
        steps 1 and 0: finish the load (not traced yet)
        (the move table P + 1 is never loaded here)
    else if the wanted character (w + 0x690) or w + 0x696 (not traced yet) changed:
        set up the new character (other calls, not traced yet) and start a load of 4 steps
```

File: `source/src/code_80090000/func_800C33F4.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `src/dev/move_viewer.cpp`, `.h` | The window: the lists, the controls, the settings, the place of the second stand-in (`PlaceOf`). |
| `src/dev/move_viewer_game.c`, `.h` | The scene: the copy of main's variables, the switches, the stand-ins, posing, the camera and the picture. |
| `src/dev/move_entries.h` | What each of the 279 entries is (`kEntries`, `kComboEntries`, `kNoGrappleEntries`). |
| `src/dev/move_fields.h` | The fields of a move-table entry, and what each one does where it is known. |
| `src/dev/move_info.cpp`, `.h` | `td-move-info.json`: the names and notes of the moves. |
| `src/dev/move_places.inc` | Where the second wrestler stands, by move and by entry. Made by the tool below; do not change it by hand. |
| `tools/move_places.py` | Plays matches and measures the places. |
| `src/move_set.c`, `.h` | The edited move profiles, which the viewer shows even while they are off. |
| `src/port.c` | `port_res_loaded` and `port_res_quiet`: the viewer's loads are not counted as the game's. |
| `src/game_heap.c`, `src/slots.c`, `src/game_sdk.c` | The memory, handle and graphics switches. |
| `src/dev/inspector.cpp` | `DrawWindowFrame`: runs the viewer's picture after the game's frame. |
| `tests/move_info/main.cpp` | The test of `td-move-info.json`. |
| `src/dev/extra_characters_window.cpp`, `.h` | The window, the settings, and the file's `characters` section. |
| `src/extra_characters.c`, `.h` | The work in the game's tables: name entries, pages, costumes, heads, titles; and the answers to the game's questions (`port_moves_from`, `port_extra_costumes_changed`, `port_costume_memory_built`, `port_titles_loaded`). |
| `src/dev/extra_file.cpp`, `.h` | Reads and writes `td-extra-characters.json`, one section at a time. |
| `src/championship_draw.c`, `.h` | The Extended pool and the shuffle fix (`port_extra_number`). |
| `src/dev/dev_boot.c` | Puts the saved choices in place before the game's first frame. |
| `tests/extra_file/main.cpp` | The test of `td-extra-characters.json`. |
| `source/include/port.h` | The questions the game's code asks the port ("Extra Characters"). The decompilation's `docs/port.md` ("What port.h provides") names the game functions that ask. |
| `src/dev/profile_move_editor.cpp`, `.h` | The window, and reading and writing the `profiles` section. |
| `src/extra_characters.c` | `port_moves_from`: which character wrestles with which profile. |
| `src/dev/extra_characters_window.cpp` | Extra Characters' **Move Profile** list. |
| `tests/test_move_set.c` | Test `move_set`: copies, holds, refusals, the on/off, and a manager's profile with a wrestler's base, all with made-up profiles. |

[f-33f4]: #func_800c33f4-loads-a-character-shown-by-the-menus-overlay-1-address-0x800c33f4
[f-3684]: how-the-port-runs-the-game.md#func_80003684-loads-one-resource-address-0x80003684
[f-8d14]: #func_800a8d14-picks-a-grapples-reversal-overlay-2-address-0x800a8d14
[f-lprs]: #loadplayerresourceset-loads-the-wrestlers-moves-for-a-match-overlay-2-address-0x800b7bc4
