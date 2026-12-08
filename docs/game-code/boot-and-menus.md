# The boot and the menus

This page explains how the game starts, how its menus work and turn a choice into a match, how it draws a title run's
opponents, and the save file and the splash screen.

## In short

- The game's boot loop (`func_80013108`) runs for the whole game. It loads the menus' code (overlay 1) or the match's
  code (overlay 2) into memory and runs it; when that code finishes, the loop loads the next one.
- `--dev-boot N` runs the boot for N frames, with a window or without one (`--headless`), and stops: the way to test
  the boot and the menus.
- The menus fill in the match's settings (the mode, the players, the wrestlers, the arena), then hand over to the
  match. After the match, the boot loop brings the menus back.
- A title run's opponents are drawn at random from the title's contenders when the run starts.
- The game's saves are kept in `turnbuckle-dive.sram`, 32 KiB, as on a cartridge.
- F1, Enhancements, Boot picks the game's legal screen or the port's splash screen.

## Contents

1. [The developer boot](#1-the-developer-boot)
2. [How the menus work](#2-how-the-menus-work)
3. [A title run's opponents](#3-a-title-runs-opponents)
4. [The save file](#4-the-save-file)
5. [The splash screen](#5-the-splash-screen)
6. [The game's functions on this page](#the-games-functions-on-this-page)

## 1. The developer boot

- The game makes 30 *frames* a second; a frame is one finished picture the game hands over. `--dev-boot 600` runs 600.
- The player's game is the same boot ([the player's launch](how-the-port-runs-the-game.md#the-players-launch)). It has no
  frame limit and prints no progress lines.
- The program ends with exit code 0 at the last frame. The game's boot loop never returns, so the program stops there.
- Controller 1 is plugged in. Its buttons come from a pad file, else a pad script, else the window's controllers.
- `--headless` runs with no window: no picture, no sound, no save file and no splash screen.
- The developer boot reads the ROM itself, unless you give `--archive FILE` ([the archive](how-the-port-runs-the-game.md#5-the-games-data-and-the-archive)).
  Pictures it saves come from your ROM: keep them out of the repository.

1. Build the program with game code ([../../README.md](../../README.md), "Building").
2. From the `turnbuckle-dive` folder, run 600 frames with no window:

   ```
   ./build/debug/turnbuckle-dive --dev-boot 600 --headless
   ```

   It prints `dev-boot: frame 60`, `dev-boot: frame 120` and so on, then `dev-boot: passed after 600 frames`.
3. Run 360 frames in the window and save a picture every 60 frames:

   ```
   ./build/debug/turnbuckle-dive --dev-boot 360 --screenshot build/debug/boot --screenshot-every 60
   ```

   The pictures are `build/debug/boot-00060.png`, `build/debug/boot-00120.png` and so on, numbered by the boot's frame.
4. Go from the boot to the main menu with buttons pressed by a script. This is what the test `dev_boot_menu` runs:

   ```
   ./build/debug/turnbuckle-dive --dev-boot 1100 --headless --pad-script tests/pads/boot_menu.txt
   ```

   Leave out `--headless` to watch it. The script `tests/pads/boot_menu.txt` presses Start at frames 300, 600 and 900,
   for 2 frames each: on the title screen, at the Rumble Pak notice, and at the main menu.

### Options

| Option | What it does |
| :-- | :-- |
| `--dev-boot FRAMES` | Runs the game from its boot for FRAMES frames. |
| `--headless` | No window. Nothing is drawn, and there is no sound, save file or splash screen. |
| `--screenshot FILE` | Saves one picture at frame 300, or at the frame given by `--screenshot-frame N`. |
| `--screenshot PREFIX --screenshot-every N` | Saves a picture every N frames, as `PREFIX-00060.png` and so on. |
| `--dump-frame N FILE` | Writes frame N's *display list* (the list of drawing commands the game made) to FILE as text. |
| `--pad-script FILE` | Presses buttons on controller 1 at set frames. Frames count from the boot's first frame. |
| `--replay-pads FILE` | Plays back a pad file, one entry per time the game reads a controller. |
| `--record-pads FILE` | Saves every controller read to a pad file. |
| `--no-idle-randoms` | Draws no extra random numbers in place of the N64's idle thread (below). |
| `--no-splash` | Starts with the game's own legal screen instead of the port's splash screen. |
| `--wr-log FILE` | Writes the wrestler log while a match is loaded ([the developer match](the-match.md)). |
| `--sound-lockstep DIR` | Plays the sound in step with a recording of the original's ([sound](sound.md)). |
| `--archive FILE` | Reads the game's data from the archive instead of the ROM. |

The pad script's lines are `FRAME BUTTONS [FRAMES]`: press BUTTONS from frame FRAME for FRAMES frames (1 if left out).
Button names are `A`, `B`, `Z`, `START`, `L`, `R`, `DUP`, `DDOWN`, `DLEFT`, `DRIGHT`, `CUP`, `CDOWN`, `CLEFT` and
`CRIGHT`, joined with `+`. A `#` starts a comment.

### Exit codes

| Code | Meaning |
| :-- | :-- |
| 0 | The boot reached its last frame. |
| 1 | Something went wrong, or the boot loop returned (the N64's never does). |
| 2 | The ROM is not the supported one. |
| 77 | No ROM was found. CTest counts the test as skipped. |

### How it works

#### Getting ready (`src/main.c`)

1. The program reads its options, then finds and checks the ROM.
2. It opens the window, unless `--headless` is given. If no window can open, the developer boot runs without one.
3. With a window, it also:
   - starts the sound, unless a pad script, a pad file or `--sound-lockstep` is given;
   - uses the save file, unless a pad script or a pad file is given ([saves and settings](boot-and-menus.md));
   - shows the splash screen first, if the settings ask for it ([saves and settings](boot-and-menus.md)).
4. It tells the boot where controller 1's buttons come from, and whether to draw idle random numbers.

#### Starting the game (`src/dev/dev_boot.c`)

`dev_boot_run` does the rest, in this order:

1. It makes the checked ROM the one the game's code reads (`rom_attach`).
2. It opens the pad files and plugs in controller 1.
3. It hands the game its tables of functions, then fills the variables of the game's main code from the ROM
   (`game_vars_load(0)`; see [the game's variables](how-the-port-runs-the-game.md#4-the-games-variables)).
4. It puts the extra characters in place, if the setting is on ([extra characters](moves-and-characters.md#extra-characters)). With no
   window the setting is off.
5. It calls the game's boot loop, `func_80013108`. That call never comes back.

#### The boot loop

1. `func_80013108` starts the graphics, the sound and the controllers, and builds the table of resource sizes.
2. Then it loops for ever. It loads *overlay 1*, the menus, and runs it. When the menus start a match, it loads
   *overlay 2*, the match, and runs it. Then it goes back to the menus.
3. An *overlay* is a piece of code the N64 copies into the same memory area only when it needs it. On the PC, both
   overlays are compiled into the program. So "loading" an overlay means setting its variables back to their starting
   values (`func_80000700`). "Running" it means calling the right overlay's first function (`func_8000082C`).

#### Each frame

Every time the game hands over a frame, `on_present` in `src/dev/dev_boot.c` runs:

1. It counts the frame.
2. With `--wr-log`, while overlay 2 (the match) is loaded, it writes the wrestlers to the log.
3. With a pad script, it works out which buttons are down for this frame.
4. With a window, the window draws the frame and takes any pictures due.
5. Every 60 frames it prints `dev-boot: frame N` (not in the player's game).
6. At the last frame it prints `dev-boot: passed after N frames`, closes the pad files and the log, finishes the
   sound comparison's files (`--sound-lockstep`), and ends the program with `_Exit(0)`. `_Exit` skips the usual
   clean-up at exit, because the game's memory is still in use.

#### Matching the original's random numbers

The N64's *idle thread*, the code that runs when nothing else needs the processor, keeps asking for random numbers.
In its place, the port draws one random number at each frame hand-off and each wait for the screen
(`game_sdk_set_idle_randoms` in `src/game_sdk.h`). The menus' stage lights use random numbers too.
To compare with the original game in Project64 (an emulator used only as a measuring tool, never part of the port), turn
those idle calls off on both sides: `--no-idle-randoms` here. With the same button presses, the title screen, the Rumble
Pak notice and the main menu then build the original's display lists, command for command
([comparing with the original](testing-and-debugging.md#1-comparing-with-the-original-game)).

How controller 1 gets its buttons during the boot is on [Controllers](controllers.md).

## 2. How the menus work

- Overlay 1 runs one loop (`func_8009001C`) until a frame asks for the match; then the boot loop loads overlay 2.
- Two modes, in `D_80038A98`: 0 the *show* (the intro and the walk-outs, four wrestlers in 3D), 1 the *menus* (24
  menus over a 3D scene with two wrestler spots).
- The menu on screen is `D_80038A90`. A menu is a list of *elements* (texts, pictures, places); each one's
  description gives the cursor's links and what A does. `D_800EA0C2` holds the buttons pressed this frame.

### How the menus run

The boot loop (`func_80013108`) calls overlay 1's first function, `func_80090000`, which calls `func_8009001C`.
That loop sets overlay 1 up for the mode in `D_80038A98`, then runs frames (`func_800C594C`). A frame returns 0 to go
on, a negative number to restart overlay 1 (to switch modes), a positive number to leave for the match.

Loading an overlay clears its variables, so what must outlive a match is in main's memory: `D_80038A8C` to
`D_80038AA8`, and the menus' record of choices `D_8007EF30`.

| Variable | What it holds |
| :-- | :-- |
| `D_80038A98` | The mode: 0 the show, 1 the menus, -1 "restart from the intro" |
| `D_80038A90` | The menu on screen, an index into the 24 menus `D_800E8230` (each has `cur`, its cursor) |
| `D_80038A92` | Where overlay 1 starts: 0 the title, 1 the main menu, 0x15 the next walk-out, 0x17 back from a match |
| `D_80038A8C` | Leaving: 0 stay; above 0 a fade-out runs; -1 restart overlay 1; -2 go to the match |
| `D_800E7C90` | The scene around a match (0 for none): walk-outs, a title win, the credits |

#### The screens

| Menu | Screen | Leads to |
| :-- | :-- | :-- |
| 0 | Title: "press start" blinks; left alone for 0x384 (900) frames, back to the intro | A or Start: the Rumble Pak notice, menu 1 |
| 1 | Main menu | Championship 4, Exhibition 5, Special 6, Costume Change 13, Option 9 |
| 2 | Arena (six) | 3, or 13 |
| 3 | Who plays each wrestler: a controller or the computer | 8 (battle royal) or 13 |
| 4 | Championship: the five titles | 2 |
| 5 | Exhibition: singles or tag team | 2 |
| 6 | Special: battle royal, or a match of three | 2 |
| 7, 8 | Battle royal: its kind (7); a number (8, not traced yet) | 13 |
| 9, 10 | Option; button setup (`updateButtonSetupScreen`) | Back |
| 11 | Match rules, then "start" | 23 |
| 12 | VS screen: names, "1P" markers, handicap meters | 23 |
| 13, 14 | Character select pages | 11, 12 or 19 |
| 15, 16, 17 | After a match (16 and 17 not traced yet) | See `func_800A9780` |
| 18, 19 | Costume Change: the name keyboard; editing a wrestler | Back |
| 20 | The strip over the select pages: "P1", "P2"... | |
| 21 | One element (not traced yet) | 0 |
| 22 | Starts the scene in the menu's `fA` | A title win |
| 23 | The last menu: starts the scenes before the match | Scene 1 |

### How a menu screen is drawn

Each frame `func_800A171C` draws every menu that is on screen or still sliding away.

- **Elements** slide, tilt and fade. An element's `f20` says what it draws: its high byte the kind (a text, a
  picture, a name, a meter), its low byte which.
- **Single pictures.** Code can ask for a picture at a place for one frame (`findOrAddCacheEntryRaw`). These
  requests (`D_800E7518`) are drawn last, faded by `D_800E74C8` (0 clear, 0xFF black).
- **The 3D scene behind** is built by `func_800936DC`. `func_800C594C` moves its parts and steps the camera, then
  `func_800C5214` draws the scene, the wrestlers, and the 2D commands on top.

### How the menus read the controller

`func_800C5718` runs first in every frame and fills four words:

| Variable | What it holds |
| :-- | :-- |
| `D_800EA0C0` | Buttons held down |
| `D_800EA0C2` | Buttons pressed this frame (down now, up last frame) |
| `D_800EA0C4` | Pressed this frame, or held long enough to repeat |
| `D_800EA0C6`, `D_800EA0C7` | The stick, x and y |

The bits are the N64's: A 0x8000, B 0x4000, Z 0x2000, Start 0x1000, D-pad up 0x800, down 0x400, left 0x200, right
0x100, L 0x20, R 0x10, C buttons 0x8 (up), 0x4, 0x2, 0x1 (right).

### The character select

Menus 13 and 14 share one list of 11 element descriptions (at 0x800CC228) and take turns: one slides out as the other
slides in.

- **Layout.** Element 0 is the group's logo, elements 1 to 9 the nine places (top to bottom, wrapping), element 10 the
  picture of the wrestler under the cursor.
- **The group shown** is `D_8007EF30` + 0x10: 0 to 8 for the nine pages, 0xB and 0xC for the Cruiserweight pages.
  `D_8007EF30` + 0x2C points at its name table in `lookupSubTables`. D-pad left or L, right or R turn the page.
- **Filling a page.** `fillSelectPagePlaces` fills the places from the name table, skips locked wrestlers, and hides
  the rest. `setUpSelectPage` sets the cursor and copies its wrestler into element 10.
- **A place:** `f22` is the character id; `f20` is 0x50nn, its low 2 bits the costume shown.
- **The cursor.** `D_8007EF30` + 0xE is the place (from 0), + 0x12 the costume (0 to 3). The C buttons change the
  costume, skipping one already taken with this wrestler.
- **The wrestler in 3D.** After the cursor rests 6 frames on a place, its character id goes into `D_800E8200[spot]`
  and its costume into `D_800EA2D0[spot]` (`D_800E6B7C` is the spot). The menus' frame then loads him
  (`func_800C33F4`).

A on a place (code 0x417) stores the pick:

| Where | What it holds |
| :-- | :-- |
| `D_8007FC30` (`D_8007EF30` + 0xD00) | The slot choosing now, from 0; one more after each pick |
| `D_8007EF30` + 0x4C + 0x10 × slot | The group the wrestler came from |
| ... + 0x4E | The character id (-1: none) |
| ... + 0x50 | The costume, 0 to 3 |
| ... + 0x51 | Who plays: 0 the computer, 1 to 4 a controller (menu 3 sets it) |
| ... + 0x52 | The handicap; 5 is normal |

In a championship a wrestler can be picked only once. B (`goBackToPreviousMenu`) lets the previous slot choose again.

### From a menu choice to a match, and back

| Variable | What the menus put there |
| :-- | :-- |
| `D_8007EF30` + 8 | The mode: 0x11 singles, 0x21 tag team, 0x43 a match of three, 0x83 battle royal (0x183, 0x283 its kinds), 7 Option, 8 Costume Change. Bit 0x8000 a championship (`func_800B0DD4` sets it), 0x800 a title won |
| `D_8007EF30` + 0xC | How many wrestlers the match has |
| `D_8007EF30` + 4 | The arena: 0 Monday Nitro, 1 Souled Out, 2 SuperBrawl, 3 Bash at the Beach, 4 Halloween Havoc, 5 Starrcade |
| `D_80038AA8` | A championship's round, from 0; round 8 is the title match |

The wrestlers are in the pick table. The rules and Option rows are not traced yet.

1. "Start" on the rules screen (code 0x41D) or the VS screen (0x428) runs `func_800AF978`, which turns the choices into
   the match's settings (`D_8007E228`, `D_8007E8C0`). The menu becomes 23.
2. Menu 23 starts scene 1 (0x16, the title's picture, before a title match), which flies the camera into the ring.
3. Scenes 2 to 9 are the walk-outs; A, B or Start skips one.
4. After the first walk-out, overlay 1 restarts in the show mode, with four wrestler spots (`D_80038A98` = 0,
   `D_80038A92` = 0x15, `D_80038A8C` = -1).
5. Scene 0xA sets `D_80038A8C` = -2 and `D_80038A92` = 0x17. Overlay 1 frees its memory and returns; the boot loop
   loads overlay 2 (`func_80090000_ovl2`).
6. After the match the boot loop loads overlay 1 again. `func_800A98B4` sees 0x17 and opens menu 15 when the match
   left a result in `D_8007E228` + 0x620 (bits not traced yet), else the main menu.
7. "Continue" on menu 15 (code 0x435) runs `func_800A9780`, which picks the next screen.

### Where to look to change a menu

- **Entries:** `D_800CC8EC` lists each menu's element descriptions (common.h's `Nw2MenuDef`): place, cursor links,
  `fA` (what it draws), `f12` (what A does: a menu below 0x18, else a code).
- **Codes:** `func_800AB3AC`. **Buttons, cursor, opening a menu:** `func_800AC144`. **First menu:** `func_800A98B4`.
- **Scenes and leaving:** `func_800BCDF4`. **Select pages:** `setUpSelectPage`, `fillSelectPagePlaces`,
  `func_800A946C`, `func_800AAC2C`.

## 3. A title run's opponents

A championship run is a series of matches for one of five titles: U.S., Cruiserweight, Tag Team, World and TV. The
game keeps one record per title, its *cup* (`D_8003A484`), with a list of wrestler numbers.

1. The player chooses a title and a wrestler (or two, for Tag Team).
2. When the run starts, `func_800B0774` gathers who can be drawn:
   - U.S., World and TV: the wrestler numbers 1 to 63, less those on the cup's list. Every one of these lists leaves
     out the EWF and DAW wrestlers (the game's made-up promotions), and each leaves out a few more.
   - Cruiserweight: the 14 cruiserweights on its list.
   - Tag Team: the 18 teams on its list.
   - In every case it also leaves out the player, the title holder, and anyone not unlocked yet (`func_800B0524`).
3. It shuffles them with the game's random numbers (`guRandom`) and keeps the first 8 (8 teams for Tag Team).
4. The title holder is the ninth and last match.

F1, Enhancements, Championship changes how many matches a run has and who can be drawn: see
[The F1 menu and its windows](f1-menu-and-windows.md#2-championship-settings).

## 4. The save file

The cartridge keeps the game's saves in 32 KiB (0x8000 bytes) of *SRAM*, memory that a battery keeps alive. The saves
are the records, the score rankings, the title holders and the costume choices.

1. The game reaches the SRAM through a handle of its own. On the PC, the SRAM is a block of memory in `src/game_sdk.c`.
   It is all zeros until something fills it.
2. When the window opens, the program reads `turnbuckle-dive.sram` into that memory, if the file exists
   (`dev_inspector_use_save_file`, then `game_sdk_sram_file`). The game finds its saves there, as on a cartridge.
3. With no file, the game starts with empty save memory. It then writes a fresh save, as a new cartridge does.
4. A file of any size other than 32 KiB is left alone. The program prints a message, starts with no save, and never
   writes that file.
5. Each time the game writes to the save memory, a counter goes up.
6. At the next frame hand-off, if the counter has changed, the program writes the whole save memory to the file. A save
   that takes several writes reaches the file once.
7. It writes to `turnbuckle-dive.sram.new` first, then renames that over the save file. A program stopped while writing
   never leaves half a save.

The file holds the save memory as the PC's game writes it. The game's save buffer (`D_800DCFB8`, a pointer to the
block the game builds its save in) holds its numbers in the PC's byte order. So the file is not an emulator's `.sra`
file, and the two cannot be swapped.

A run with `--headless`, a pad script or a pad file to replay uses no save file. It starts with empty save memory, so
it goes the same on every run. The developer match uses no save file either.

To start from no save, close the program and delete `turnbuckle-dive.sram`.

### Where the files are

The program keeps its files in LibUltraShip's *app folder*. That is the folder that holds the program, or on Linux
`$SHIP_HOME` when it is set. An AppImage's launcher sets `$SHIP_HOME`, because the AppImage's own folder is read-only.
For a build from source it is `build/debug`.

| File | What it holds |
| :-- | :-- |
| `turnbuckle-dive.sram` | The game's saves. |
| `turnbuckle-dive.cfg.json` | The settings, including every setting on this page. |

## 5. The splash screen

F1, Enhancements, Boot chooses how the game starts. The settings file keeps the choice as `gBootScreen`. It applies
from the next start or Reset.

| Choice | Value | What happens |
| :-- | :-- | :-- |
| Original: the legal screen | 0 | As on the N64: the game's legal screen first. |
| Turnbuckle Dive: the spinning cube | 1 (the default) | The port's splash screen in place of the legal screen and the THQ logo. |

### What the splash screen shows

1. It fades in from black, shows a cube turning above the words "TURNBUCKLE DIVE" and "A NATIVE PORT", with
   "PRESS START" blinking, then fades out to black.
2. It lasts 240 window frames at 60 a second (four seconds), plus a fade-out of 20 frames.
3. Pressing any button on any controller starts the fade-out early. A button already held when the splash starts
   counts only once it has been let go.
4. Closing the window during the splash ends the program.

The splash is not part of the game. It is the port's own drawing.

### What happens after it

The boot's frames start after the splash. The window leaves out the game's first 220 frames
(`dev_inspector_skip_frames`), which are the same on every run:

| Frames | What the game shows |
| :-- | :-- |
| 1 to 92 | the legal screen |
| 93 to 124 | its cross-fade into the THQ logo |
| 125 to 188 | the THQ logo |
| 189 to 220 | its cross-fade into the Asmik Ace logo |

The game runs these frames at once, unseen, so the Asmik Ace logo follows the splash.

### Where the cube's pictures come from

The cube's six sides carry Sting's three painted faces, two sides each. The program makes them from your ROM when it
starts (`src/splash_faces.c`):

1. Sting is character 1. His costumes use three head records, at 0x800319C0, 0x800319D8 and 0x800319F0 in the game's
   data ([../VIEWER.md](../VIEWER.md), "Where a model's texture comes from").
2. Each record names a texture and a palette for the face (body part 5) and for the hair (body part 20).
3. The game's loader reads those textures and palettes from the ROM.
4. A face texture is 32 texels wide and 64 high: it wraps around the front of the head. Each face goes in the middle of
   a 64x64 picture, with 16 columns of the same head's hair on each side.

If a texture is not what the splash expects, the program prints why, and the boot is the original.

### How it is drawn

`src/splash.cpp` builds one display list for each window frame. LibUltraShip's renderer runs it, as it runs the game's.
It draws in the game's 480x240 picture:

1. a background in bands;
2. the cube in perspective, with a *depth buffer* (which keeps the nearest side at each pixel). Each side is shaded by
   how much it faces a light in front, above and to the left;
3. the text in a 5x7 dot font of the port's own, one filled rectangle per dot.

Every colour is scaled by the fade, so the whole picture fades together.

### When the boot is the original anyway

The splash is left out when the run cannot be watched or must go the same every time: with `--headless`, a pad
script, a pad file to replay, `--screenshot` or `--dump-frame`. `--no-splash` leaves it out in any run.

## The game's functions on this page

The functions that start the graphics (`func_80001260`) are on [Drawing](drawing.md), the sound (`func_80003120`) on
[Sound](sound.md), and the controllers (`func_80003D20`) on [Controllers](controllers.md).

### func_80013108: the game's boot loop (address 0x80013108)

Starts the graphics, the sound and the controllers, then runs the menus and the match in turn, for ever.

```
func_80013108():
    start the graphics (func_80001260)
    start the sound (func_80003120)
    start the controllers (func_80003D20)
    build the table of resource sizes (initializeAssetSizeTable)
    repeat for ever:
        load overlay 1, the menus (func_80000700 with its record D_80036E30 / D_80036E40)
        run it (func_8000082C with the same record)
        load overlay 2, the match (func_80000700 with its record D_80036E54 / D_80036E64)
        run it (func_8000082C with the same record)
```

`D_80036E30` and `D_80036E40` are the two halves of overlay 1's record: where its code lies in the ROM, where it goes
in memory, and which memory to clear. `D_80036E54` and `D_80036E64` are overlay 2's. The N64 code reaches each first
half as the 16 bytes before the second; on PC they are named directly.

File: `source/src/main/func_80013108.c`.

### func_80000700: loads an overlay (address 0x80000700)

Copies an overlay from the ROM into memory on the N64. On the PC it only resets the overlay's variables.

```
func_80000700(rect, regions):
    on N64:
        size = rect.srcEnd - rect.srcStart       (the overlay's length in the ROM)
        mark the processor's caches over the overlay's memory as out of date
        copy the overlay from ROM address rect.srcStart to memory at rect.dstStart, 0x200 bytes at a time
        fill the overlay's zeroed variables with zeros (bzero)
    on PC:
        find which overlay this ROM range is (port_overlay_of: 1 or 2)
        set that overlay's variables back to their starting values from the ROM (port_overlay_load)
```

On PC the record arrives as two halves (`Nw2InitRect` and `Nw2InitBig` in `source/include/common.h`), because the PC
passes one 36-byte record differently from the N64.

File: `source/src/main/func_80000700.c`.

### func_8000082C: runs the loaded overlay (address 0x8000082C)

Calls the first function of the overlay that was just loaded.

```
func_8000082C(rect, regions):
    on N64: call func_80090000 (whatever overlay sits at 0x80090000 now)
    on PC:
        if port_overlay_of(rect.srcStart, rect.srcEnd) is 1: call func_80090000 (overlay 1's first function)
        else: call func_80090000_ovl2 (overlay 2's first function)
```

Both overlays start at the same N64 address, 0x80090000. On the PC both exist at once, so overlay 2's copy has the
name `func_80090000_ovl2`.

File: `source/src/main/func_8000082C.c`.

### func_80090000: overlay 1's first function (address 0x80090000)

The boot loop runs it after loading overlay 1.

```
func_80090000():
    run the main loop (func_8009001C)
```

File: `source/src/code_80090000/func_80090000.c`.

### func_80090000_ovl2: the match's first function (address 0x80090000, overlay 2)

Runs one match, and runs it again while the match asks to start over.

```
func_80090000_ovl2():
    repeat:
        D_800F99B0 = 0           (a "play this match again" flag)
        run one match (one call into the rest of overlay 2)
    while D_800F99B0 is not 0
```

The match sets `D_800F99B0` to 1 when it must start over. Which choice in the match does that is not traced yet.

File: `source/src/ovl2_80090000/func_80090000_ovl2.c`.

### func_8009001C: overlay 1's main loop (address 0x8009001C)

Runs frames until one asks for the match.

```
func_8009001C():
    ask for no song; hand over a frame
    repeat:
        set up for the mode D_80038A98: scene, camera, pictures, buffers, the first menu (func_800A98B4)
        prepare the wrestler spots: 4 in the show, 2 in the menus (D_800DF3C0)
        D_800D6D30 (the result) = 0; while it is 0: D_800D6D30 = one frame (func_800C594C)
        free the wrestler spots
    until D_800D6D30 is above 0, then return (the boot loop loads the match)
```

File: `source/src/code_80090000/func_8009001C.c`.

### func_800C594C: one frame of overlay 1 (address 0x800C594C)

Runs one frame of the show or the menus and draws it.

```
func_800C594C():
    read the controllers (func_800C5718)
    r = the menus' frame (func_800A171C) if D_80038A98 is 1, else the show's frame
    if D_80038A98 went below 0: r = -1, D_80038A98 = 0 (restart from the intro)
    if r is not 0: free the frame's buffers and pictures
        if r is above 0: the music switch D_8007E228 + 0x608 = on unless D_8007EF30 + 1 is set
    else: move the background, step the camera, draw everything (func_800C5214)
    return r
```

File: `source/src/code_80090000/func_800C594C.c`.

### func_800C5718: reads the controllers for the menus (address 0x800C5718)

Fills the menus' button words.

```
func_800C5718():
    n = the controller in charge: the slot's own on a select page, all after a match and on menu 23, else 1
    each controller (D_8006E178): D_800EA0C8[i] = pressed now, plus held ones whose repeat count ran out
    D_800EA0C0, D_800EA0C2, D_800EA0C4 = controller n's held, pressed, D_800EA0C8[n]; add controller 1's
```

File: `source/src/code_80090000/func_800C5718.c`.

### func_800A171C: the menus' frame (address 0x800A171C)

Runs the menus' logic and builds their 2D drawing commands.

```
func_800A171C():
    take the other half of D_800DC734 (the 2D commands); run the menus' logic (func_800AC144)
    for each of the 24 menus D_800E8230: slide it in if it is D_80038A90, else out;
        while it shows, move each element and build its commands
    draw the picture requests, faded by D_800E74C8
    the title left alone faded out: D_80038A98 = -1 (back to the intro), return 1
    D_80038A8C below 0: return -1 (restart) or 1 (-2: the match); else return 0
```

File: `source/src/code_80090000/func_800A171C.c`.

### func_800936DC: sets up one of the menus' scenes (address 0x800936DC, overlay 1)

Loads a scene's picture pack and mesh pack, copies the meshes' vertices out of the pack, and sets up its objects.

```
func_800936DC(arg0):    arg0 is a scene number, 0 to 9
    D_800DB680 = rec = D_800C8E84[arg0]    (the menus' scene records, Nw2EncScene in common.h)
    D_800DB684 = the scene's spots (rec.spots)
    if arg0 < 9:
        let the render step run once with nothing to draw
        load the scene's picture pack (rec.picRes) into a new heap block, D_800DB69C
        load the scene's mesh pack (rec.meshRes) into a new heap block, D_800DB6A0
        for each of the scene's parts:
            find the part's vertex records in the mesh pack (func_800B64EC)
            copy them, one by one, into the vertex area D_800DB694
                on PC: read each 16-bit field big-endian (READ_BE16): the pack stays in the N64's order,
                       and LibUltraShip reads vertices in the PC's
                the four colour bytes are copied as they are
            build the part's display list (not traced here)
        set up an object for each of the scene's spots (not traced here)
        free the mesh pack (releaseHeapBlock)
        wait for the next retrace
```

File: `source/src/code_80090000/func_800936DC.c`.

### func_800AC144: the menus' logic (address 0x800AC144)

Moves the cursor, follows A and B, and opens menus.

```
func_800AC144():
    ask for the screen's song (func_800ABE60)
    if a scene runs (D_800E7C90): run it (func_800BCDF4) and stop
    m = D_800E8230[D_80038A90]; e = its element under the cursor (m.cur)
    the menu's own work: values on the D-pad; costume and page on the select pages
    A or Start (D_800EA0C2 & 0x9000) on an element with f12:
        A puts (menu, cursor) on the back list D_800E7B68; r = f12
        a code 0x4nn: r = func_800AB3AC(m, code)
    else B (0x4000): r = back (on some menus the cursor first jumps to Exit)
    else move m.cur along e's links by D_800EA0C4, skipping hidden elements
    back: r = goBackToPreviousMenu(m)
    r is another menu: run its opening work, D_80038A90 = r
    on menu 23: start scene 1 (0x16 before a title match)
    play the sound D_800EA318, if any (func_8000DEE4)
```

File: `source/src/code_80090000/func_800AC144.c`.

### func_800AB3AC: does what a menu code says (address 0x800AB3AC)

One `case` per code; returns the next menu.

```
func_800AB3AC(m, code):
    0x401: mode (D_8007EF30 + 8) = 0, clear the run; 4.   0x402: mode 1; 5.   0x404: mode 0x83; 6
    0x408: mode 8, one wrestler; 13.   0x409: mode 7; 9
    0x40A, 0x411: mode and D_8007EF30 + 0xC by the cursor; 2
    0x40D: draw the run for the title under the cursor (func_800B0DD4); 2
    0x416: D_8007EF30 + 4 = the cursor (the arena); 3, or 13 when the players are fixed
    0x417: the pick; then func_800AAC2C
    0x41D, 0x428: func_800AF978; 23 (0x41D may first show scene 0x3F: not traced yet)
    0x400 (title): the Rumble Pak check (func_800BB360), then the main menu
```

File: `source/src/code_80090000/func_800AB3AC.c`.

### func_800AAC2C: after a pick (address 0x800AAC2C)

Moves to the next slot, or on when all are picked.

```
func_800AAC2C(a):
    D_8007FC30 (the slot choosing now) + 1
    championship, all picked: draw the opponents (func_800B0774); 11
    battle royal, D_8007EF30 + 0xC picked: 11.   Costume Change: 19
    D_8007EF30 + 0xC picked: 12.   else stay on the pages; menu 20 shows the next "P"
```

File: `source/src/code_80090000/func_800AAC2C.c`.

### func_800A946C: turns a select page (address 0x800A946C)

Shows the previous or next group.

```
func_800A946C(direction):
    slide the page out; fill the other of menus 13 and 14 (setUpSelectPage)
    D_8007EF30 + 0x10 (the group) - 1 or + 1, wrapping 0..8 (0xB and 0xC swap)
    D_8007EF30 + 0x2C = that group's names
```

File: `source/src/code_80090000/func_800A946C.c`.

### func_800A98B4: picks the first menu (address 0x800A98B4)

Chooses the first menu when overlay 1 loads.

```
func_800A98B4():
    D_80038A92 0 or 1: clear the choices (D_8007EF30); menu 0 or 1
    0x15: go on with the walk-outs.   0x17: menu 15 if D_8007E228 + 0x620 is set, else 1
    empty the back list (D_800E7CB8 = 0)
```

File: `source/src/code_80090000/func_800A98B4.c`.

### func_800A9780: the screen after "continue" (address 0x800A9780)

Picks the screen after a match's results.

```
func_800A9780():
    a title was won (mode bit 0x800): menu 22, scene 0x23 or 0x35 (not traced yet)
    championship won (D_8007E228 + 0x620 & 0x201): D_80038AA8 + 1;
        below 9: menu 23 (the next match); else menu 22, scene 0x1C (the title won)
    else: the main menu
```

File: `source/src/code_80090000/func_800A9780.c`.

### func_800BCDF4: runs the scenes around a match (address 0x800BCDF4)

One `case` per scene `D_800E7C90`; `D_800E74E0` counts its frames.

```
func_800BCDF4():
    1: camera into the ring (16 frames); then walk-out 2 (4 or 6 later in a run)
    2 to 9: walk-outs; after the first in the menus, restart in the show mode (0xD to 0x14 reload)
    0xA: D_80038A8C = -2, D_80038A92 = 0x17: the match
    0x16 to 0x1B: the title before a title match.   0x1C to 0x21: a title won
    0x38 to 0x3B: the credits, then the intro.   0x3C, 0x3D: controller 1 missing at power-on
    0x2F to 0x31 (Z + Start on the title), 0x32 to 0x34 (from Costume Change): not traced yet
```

File: `source/src/code_80090000/func_800BCDF4.c`.

### func_800AF978: turns the menus' choices into the match's settings (overlay 1, address 0x800AF978)

Turns the choices made in the menus into the match's settings, the match's song among them.

```
func_800AF978():
    copy the menus' choices (D_8007EF30, the menus' record) into the match's settings (D_8007E228, D_8007E8C0):
        the time limit (D_8007E228 + 0x92), the rules and the rest (not traced in detail here)
    D_8007EF30 + 0xCE0 (the arena) = D_8007EF30 + 4 (the arena the menus chose)
    pick the match's song, D_8007E228 + 0x624:
        in Championship (bit 0x8000 of the match mode D_8007EF30 + 8): D_80038AA8 + 1
            (D_80038AA8: the round of the run, counted from 0)
        else, by the arena: arenas 0 to 4 give songs 1 to 5, any other arena song 6
```

File: `source/src/code_80090000/func_800AF978.c`.

### func_800B0774: draws a championship run's opponents (address 0x800B0774, overlay 1)

Gathers who can be drawn for the run's title, shuffles them, and keeps 8; then sets the run's first round.

```
func_800B0774():
    the cup = the title being set up (D_8007EF30 +0x30; on PC a handle); list = the cup's list
    if the Tag Team title (the cup's flags have 0x20):
        put the title-holding team in the last place (D_8007EF30 +0xCB0, +0xCB2)
            (when the player's wrestlers hold the title, another team takes it; not traced in detail)
        gather each team of the list whose two wrestlers can be drawn (func_800B0524)
        n = how many teams; n times: swap two teams chosen with guRandom() % n
        copy the first 8 teams (16 character ids) to the opponents, D_8007EF30 +0xC90
    else:
        put the title holder in the last place (D_8007EF30 +0xCA0)
            (when the player holds the title, another wrestler takes it)
        if the Cruiserweight title (the cup's flags have 0x2000):
            gather each wrestler of the list that can be drawn
        else:
            gather each wrestler number 1 to 63 whose character can be drawn
            on PC: then each character the port put on the select pages (port_extra_number)
        n = how many; n times: swap two places chosen with guRandom() % n
        copy the first 8 to the opponents, D_8007EF30 +0xC90
    on PC: D_80038AA8 (the run's current round) = 9 - port_championship_matches()
    on the N64: D_80038AA8 = 0
```

File: `source/src/code_80090000/func_800B0774.c`.

### func_800B0524: can this character be drawn? (address 0x800B0524, overlay 1)

Answers whether the run being set up may draw a character as an opponent: -1 for yes, 0 for no.

```
func_800B0524(id):
    no if the character has no wrestler number
    no if it is the player's wrestler (D_8007EF30 +0x4E)
    no if it holds this title (D_8007EF30 +0x14E + 2 × the cup's number)
    no if it is still locked
    if the Tag Team title:
        no if it is the player's partner (+0x5E)
        no if it is in the title-holding team (+0xCB0, +0xCB2, +0x158)
        yes
    no if it is already the last opponent (+0xCA0)
    if not the Cruiserweight title: no if it is on the cup's list (the list of who is left out)
    yes
```

File: `source/src/code_80090000/func_800B0524.c`.

### func_800B0DD4: sets up a championship's character select (address 0x800B0DD4, overlay 1)

Notes the chosen title and opens the character select on the right page.

```
func_800B0DD4(i):
    the title being set up (D_8007EF30 +0x30) = cup i of D_8003A484 (on PC a handle)
    the mode (D_8007EF30 +0x8) = the cup's flags with 0x8000 added (a championship)
    players to choose (+0xC) = 2 for Tag Team, else 1
    the first page (+0x10):
        the Cruiserweight title: 0x0B, its own pages
            on PC: only when port_cruiserweight_all_groups() is 0
        otherwise: 0, the first of the 9 pages
    clear the 10 values of D_8007F0A0 (not traced) and open the select (not traced)
```

File: `source/src/code_80090000/func_800B0DD4.c`.

`goBackToPreviousMenu` is what the B button does in the menus: it goes back to the last menu in the history and puts
its cursor where it was. File: `source/src/code_80090000/goBackToPreviousMenu.c`. `guRandom` is the game's random
number function (`source/src/main/guRandom.c`).

## Where the code is

| File | What it does |
| :-- | :-- |
| `src/main.c` | Reads the options, checks the ROM, opens the window and starts the boot. |
| `src/dev/dev_boot.c` | Starts the game from its boot loop, counts frames, stops at the last one, feeds controller 1. |
| `src/dev/dev_pads.c` | The controller sources: pad files, pad scripts and the window's controllers. |
| `src/game_vars.c` | Fills the game's variables from the ROM; `port_overlay_of` and `port_overlay_load`. |
| `src/dev/inspector.cpp` | The window that draws the frames and saves the pictures. |
| `tests/pads/boot_menu.txt` | The pad script that the test `dev_boot_menu` uses. |
| `source/src/main/func_80013108.c` | The game's boot loop. |
| `source/src/main/func_80000700.c`, `func_8000082C.c` | Loading and running an overlay. |
| `src/game_sdk.c` | The save memory, and writing it to the save file (`game_sdk_sram_file`). |
| `src/graphics_settings.cpp` | The graphics settings' menu items and their checks. |
| `src/context.cpp` | Starts LibUltraShip: the settings file, the renderer choice, the 4:3 picture. |
| `src/frame_scene.c` | Reads where every 3D thing is in the game's last frame. |
| `src/frame_blend.cpp` | Works out the halfway matrices (`FrameBlender`) and when 60 is allowed (`FrameRate`). |
| `src/splash.cpp` | Draws the splash screen. |
| `src/splash_faces.c` | Makes the cube's faces from the ROM's textures. |
| `tests/graphics_settings/main.cpp` | The test `graphics_settings`. |
| `tests/frame_blend/main.cpp` | The test `frame_blend`. |
| `src/debug.cpp`, `debug.h` | The menu bar: the three menus, Reset and Quit, the cursor, the Gfx Debugger's held frame. |
| `src/championship_draw.c`, `championship_draw.h` | The Extended pool and the shuffle fix; the header explains the game's draw. |
| `source/include/port.h` | The port functions the game's code calls. |
