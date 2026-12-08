# The F1 menu and its windows

F1 shows LibUltraShip's menu bar over the game. This page explains its menus, the Championship settings, and three of
the windows it opens: the Match Inspector, the Player Console and the Costume Colours. The Move Viewer, Extra
Characters and the Profile Move Editor are on [Moves and characters](moves-and-characters.md); the Sound Player and
the Sound Test on [Sound](sound.md).

## In short

- F1 shows and hides the menu bar. It has three menus, as other LibUltraShip ports have them: Settings (the program's
  own), Enhancements (what the port adds to the game) and Debug (the tools).
- Every choice is kept in the settings file, `turnbuckle-dive.cfg.json`, under its own name.
- The Championship settings change how many matches a title run has, who may enter the Cruiserweight title, who can be
  drawn as an opponent, and whether the draw is fair. All are off, or at the original game's value, at first.
- The windows only read the game's records. They run inside the game's frame hand-off, while the game waits, so they
  never change what the game does (the Costume Colours change only the colours you choose).
- Reset starts the program again with the same options; Quit ends it.

## Contents

1. [The menu bar](#1-the-menu-bar)
2. [Championship settings](#2-championship-settings)
3. [The Match Inspector](#3-the-match-inspector)
4. [The Player Console](#4-the-player-console)
5. [The Costume Colours](#5-the-costume-colours)
6. [The game's functions on this page](#the-games-functions-on-this-page)

## 1. The menu bar

1. Start the program with its window, for example the [developer match](the-match.md). From the
   `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-match
   ```

2. Press F1. The bar appears at the top.
3. Open a menu and choose an item. A window item shows a tick while its window is open; choosing it again closes it.
4. Press F1 again to hide the bar.

### The three menus

| Menu | Item | What it opens or sets | Setting name | Default |
|---|---|---|---|---|
| Settings | Input Editor | The controls: which keys and pad buttons play each controller. | `gInputEditorShown` (open or not) | closed |
| Settings | Graphics | A submenu of the graphics settings ([Drawing](drawing.md#6-the-graphics-settings)). | (see that part) | |
| Enhancements | Boot | How the game starts: "Original: the legal screen" or "Turnbuckle Dive: the spinning cube". Applies from the next start or Reset ([The boot and the menus](boot-and-menus.md#5-the-splash-screen)). | `gBootScreen` (0 original, 1 Turnbuckle Dive) | 1 |
| Enhancements | Championship, Matches | Matches in a championship run, 1 to 9, the title match last. | `gChampionshipMatches` | 9 |
| Enhancements | Championship, Cruiserweight: all groups | Lets a wrestler of any group enter the Cruiserweight title. | `gCruiserweightAllGroups` | 0 (off) |
| Enhancements | Championship, Extended pool | Adds the made-up promotions' wrestlers and more to the runs' opponents. | `gChampionshipExtendedPool` | 0 (off) |
| Enhancements | Championship, Fix opponent shuffle | Shuffles every run's opponents fairly. | `gChampionshipShuffleFix` | 0 (off) |
| Enhancements | Costume Colours | Its window ([costume colours](f1-menu-and-windows.md#5-the-costume-colours)). | `gCostumeColoursShown` | closed |
| Enhancements | Extra Characters | Its window ([extra characters](moves-and-characters.md#extra-characters)). | `gExtraCharactersShown` | closed |
| Enhancements | Profile Move Editor | Its window ([profile move editor](moves-and-characters.md#the-profile-move-editor)). | `gProfileMoveEditorShown` | closed |
| Enhancements | Sound Player | Its window ([sound](sound.md)). | `gSoundPlayerShown` | closed |
| Debug | Match Inspector | Its window ([Match Inspector](f1-menu-and-windows.md#3-the-match-inspector)). | `gMatchInspectorShown` | closed |
| Debug | Player Console | Its window ([Player Console](f1-menu-and-windows.md#4-the-player-console)). | `gPlayerConsoleShown` | closed |
| Debug | Move Viewer | Its window ([Move Viewer](moves-and-characters.md#the-move-viewer)). | `gMoveViewerShown` | closed |
| Debug | Sound Test | Its window ([sound](sound.md)). | `gSoundTestShown` | closed |
| Debug | Console | LibUltraShip's console: type commands such as `pause`, `step 10`, `slowmo 4` and `reset`. | `gConsoleEnabled` | closed |
| Debug | Stats | LibUltraShip's statistics window. | `gStatsEnabled` | closed |
| Debug | Gfx Debugger | LibUltraShip's display list debugger (below). | `gGfxDebuggerEnabled` | closed |
| (right end) | Reset | Starts the program again from the game's boot (below). Ctrl+R and the console's `reset` do the same. | | |
| (right end) | Quit | Closes the window and ends the program. | | |

Each championship setting takes effect in the port at once and is saved when it is chosen (the slider: when it is let
go). A run draws its opponents once, when it starts. So a box ticked during a run takes effect from the next run.

### The Gfx Debugger

A *display list* is the list of drawing commands the game hands to the graphics chip for a frame.

1. Open F1, Debug, Gfx Debugger.
2. Press its Debug button. The match holds on its current frame.
3. The debugger lists the frame's commands as a tree. Click one: the frame is drawn only up to that command.
4. Press Resume Game to let the match go on.

### The mouse cursor

- While the bar shows, the mouse cursor stays visible.
- Otherwise LibUltraShip hides it a few seconds after the mouse last moved. Closing the bar starts that countdown again.
- Under a debugger the cursor always stays visible: stopped at a breakpoint, the program runs no frames that could show
  it again. On Linux the program sees a debugger in `/proc/self/status` (`TracerPid`); on Windows through
  `IsDebuggerPresent`.
- Under WSL (Windows' Linux) the cursor always stays visible, and the window opens on WSLg's Wayland display. On WSLg's
  X11 display no cursor shows over the window (`src/context.cpp`). Setting `SDL_VIDEO_DRIVER=x11` chooses X11 anyway.

### Reset and Quit

**Quit** closes the window, as its close button does. The program sees it at its next frame and ends.

**Reset** starts the program again, as a console's reset button starts the game again from its boot:

1. It closes the pad files and flushes the other files.
2. It closes the window, which saves the settings.
3. A new copy of the program takes this one's place, with the same command line (`execv`; on Linux it runs
   `/proc/self/exe`, the program's own file, wherever it was started from).
4. The game boots afresh, with or without the splash screen, as the Boot setting says.

The game cannot be started over inside the program. Its boot loop never returns, and its variables have changed since
the ROM filled them when the program started.

### How the menu bar works

1. When the window opens (`dev_inspector_start`), it adds every window and the bar (`td::AddDebugMenu`, in
   `src/debug.cpp`). LibUltraShip shows and hides the bar on F1.
2. It reads the four championship settings from the settings file and hands them to the port:
   `game_sdk_set_championship_matches`, `game_sdk_set_cruiserweight_all_groups` (both in `src/game_sdk.c`),
   `championship_draw_set_extended_pool` and `championship_draw_set_shuffle_fix` (in `src/championship_draw.c`).
3. The game's code asks for them through `source/include/port.h`: `port_championship_matches` (in `func_800B0774`),
   `port_cruiserweight_all_groups` (in `func_800B0DD4` and `goBackToPreviousMenu`) and `port_extra_number` (in
   `func_800B0774`).
4. While the menus run (overlay 1, the menus' code, is loaded), the window calls `championship_draw_frame` at each game
   frame, so the Extended pool can pick again.
5. Without a window none of this happens: the port keeps 9 matches, the Cruiserweight's own pages, the original pool
   and the original draw.

## 2. Championship settings

How the game itself draws a title run's opponents is on [The boot and the menus](boot-and-menus.md). These settings,
in F1, Enhancements, Championship, change it.

### Matches per run (`gChampionshipMatches`)

1. When the game has drawn the 8 opponents, it asks the port for the run's length (`port_championship_matches`).
2. A run of n matches starts at round 9 - n (`D_80038AA8`, the run's current round).
3. So a shorter run leaves out the first contenders and still ends with the title match (round 8).
4. With 9, the original game's value, it starts at round 0, as on the N64.

### Cruiserweight: all groups (`gCruiserweightAllGroups`)

In the original game, the Cruiserweight title has a character select of its own: two pages of cruiserweights (the
game's name tables 0x0B and 0x0C). The other titles show the 9 pages, one per group ([CHARACTERS.md](../CHARACTERS.md),
"The groups").

With the box ticked:

1. The Cruiserweight select shows the 9 pages the other titles show (`func_800B0DD4` picks the first page).
2. Going back to an earlier player's choice also looks on the 9 pages (`goBackToPreviousMenu`, what the B button does in
   the menus).
3. The opponents still come from the title's list of 14, so they stay cruiserweights.

The game reads it as the select opens and when a player goes back.

### Why the game's shuffle needs a fix

The game shuffles by swapping two places chosen with `guRandom`, as many times as it has wrestlers (or teams) to draw
from. That has two faults:

- With exactly 8, 16, 32 or 64 to draw from, it changes nothing. `guRandom`'s values, taken modulo such a number, repeat
  with that period. So the shuffle makes the same swaps twice, and each undoes itself. Such a run meets the first 8 in
  the game's order every time. Example: a Tag Team run whose player's two wrestlers are a team of the list, with all
  teams unlocked, leaves 16 teams.
- Where it does shuffle, some contenders come up more often than others.

### Fix opponent shuffle (`gChampionshipShuffleFix`)

1. The game draws the run's opponents as usual.
2. When it asks for the run's length, the port's answer first calls `championship_draw_done`.
3. The port gathers the same wrestlers (or teams) the game drew from, by asking `func_800B0524` as the game did.
4. It draws 8 of them again, fairly, with its own random numbers. The game's random numbers go on as without the fix.
5. With fewer than 8 to draw from, the game's draw stays. The title holder stays the last match.

### Extended pool (`gChampionshipExtendedPool`)

It adds contenders the original game never draws:

| Title | Added |
|---|---|
| U.S., World, TV | The EWF and DAW wrestlers. The seven the game unlocks (Curt Hennig, Kidman, Meng, Barbarian, Roddy Piper, Kanyon, Wrath), once unlocked, for a title whose list leaves them out. The characters in [Extra Characters](moves-and-characters.md#extra-characters)' places that wrestle in the ring (not a manager or valet that plays its own profile). |
| Cruiserweight | The EWF and DAW wrestlers. |
| Tag Team | Eight EWF and DAW teams: AKI man & THQ man (AKI man in his second costume), Executioner & Dr. Frank, Jekel & Maya Inca Boy, Shogun & Executioner, Shogun & Dr. Frank, Hawk Hana & Han Zo Mon, Dake Ken & Brickowski, Kim Chee & Ming Chee. |

The added get the chances of one group, not more:

1. For each title, the port counts its own contenders (or teams) and the select pages (groups) they come from. A team's
   group is its first wrestler's page.
2. Each run, it picks at random as many of the added as an average group has (own contenders ÷ groups, rounded). Only
   the picked can be drawn. So a run has about one of them, as it has about one of each group.
3. Picked teams never share a wrestler.

How it does this without changing the game's code (only `func_800B0774` and `func_800B0524` read a title's list):

1. It points each cup at a copy of its list. For U.S., World and TV: the list of who is left out, less the picked game
   wrestlers. For Cruiserweight and Tag Team: their list, with the picked added.
2. The picked Extra Characters reach the draw through `port_extra_number`, which `func_800B0774` asks after the numbers
   1 to 63.
3. The shuffle fix is on too, since the pool changes how many there are to draw from. While the pool is on, the "Fix
   opponent shuffle" box shows ticked and greyed. The player's own choice is kept for when the pool is off.
4. After the draw, in a drawn team of two AKI men, the second becomes THQ man (his costume 1).
5. The port picks again after each draw, when the setting changes, and every 60 game frames while the menus run.
6. With the pool off, every cup has its own list again, and `port_extra_number` gives none.

## 3. The Match Inspector

1. Start a match in a window. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-match
   ```

2. Press F5, or choose F1, Debug, Match Inspector.
3. Use the keys below. They work with the inspector hidden too.

| Key | What it does |
|---|---|
| F5 | Shows or hides the inspector. |
| F6 | Pauses or resumes the match. "PAUSED" shows at the top left while it is paused. |
| F7 | Runs one frame, then pauses. |
| F8 | Changes the slow motion: each frame is shown 1, 2, 4 or 8 times, then back to 1. |

The same three actions are buttons at the top of the inspector, with the slow-motion factor beside them (`x1`, `x2`...).

LibUltraShip's Console (F1, Debug, Console) takes the same actions as commands:

| Command | What it does |
|---|---|
| `pause` | Pauses or resumes the match. |
| `step` or `step 10` | Runs that many frames (1 if left out), then pauses. |
| `slowmo 4` | Shows each frame that many times, 1 to 16 (1 is normal speed). |

### What it shows

#### The top line

- `frame`: how many frames the game has handed over since the match started (in the developer boot, since the boot).
- `match frame`: `D_800E2FAC`, the match's own frame count. It counts on through a restart from the pause menu.
- `phase`: `D_800EB465`, the match phase, with its name: 0 setup, 1 intro, 2 fight, 3 ending, 4 results.
- `seed`: `xseed`, the seed of the game's random numbers (`guRandom`), in hexadecimal.

#### The wrestler table

One column per wrestler, 0 to 3, each in its own colour (the same colour as its dot on the map). An empty slot stays
blank. The values come from the wrestler records `D_800F9D10` (four records of 0x3B0 bytes, laid out in
`source/include/wrestler.h`).

| Row | What it shows |
|---|---|
| character | The character id, `0xBNN` ([CHARACTERS.md](../CHARACTERS.md)) |
| state | The action state in hexadecimal and its name (blank for states not yet identified) |
| step | The step inside the state; 0 at every state change |
| animation | The animation id in hexadecimal, and its frame |
| x y z | The position. The ring's inside runs from -200 to 200 in x and z |
| heading | Where the wrestler faces, in degrees (the game counts a full turn as 0x1000) |
| health | The hidden health (0 to 255) over its ceiling, which drops as the wrestler is hurt |
| spirit | The spirit meter, 0 to 100 (the bar on screen) |
| held by | Who holds or attacks this wrestler; `-` for nobody |
| opponent | Who this wrestler faces and attacks |

#### The ring map

The map shows the ring from above: x to the right, z up. It covers -400 to 400 both ways, so the apron and the floor
around the ring are on it too. The lighter square with a white border is the ring's inside (-200 to 200). Each wrestler
is a dot with a line where it faces: heading 0 faces +z, 0x400 faces +x.

The draw groups and the draw order, which the Inspector also shows, are explained on [Drawing](drawing.md).

### How it works

#### Running inside the game's frame

1. The game hands each finished frame to the port (`port_present`, in `src/game_sdk.c`).
2. The developer match's hook then calls the window (`dev_inspector_frame`), on the game's own thread, while the game
   waits. So the inspector and the game never run at the same time, and never clash.
3. The window draws the frame's picture and the inspector on top, then waits for the next frame at the target rate:
   30 frames a second, the N64's speed (or 60 pictures a second, [Drawing](drawing.md#7-60-pictures-a-second)).
4. In slow motion it draws each frame that many times before it returns.
5. While paused it keeps drawing the same frame without returning. So the game stays where it is, and the memory the
   frame's list points to does not change.
6. A step lets the game run the asked number of frames, then pauses again.
7. Last, it reads the controllers for the game's next frame.

#### Reading the records

The inspector reads the game's records through `src/dev/dev_records.c`. That file is compiled with the game's settings
and headers, so it reads the records by their real types. The rest of the window sees only plain values
(`src/dev/dev_records.h`).

## 4. The Player Console

1. Start a match in a window, for example from the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-match
   ```

2. Press F1 and choose Debug, Player Console. Until a match runs, the window says "No match is running".
3. Read the table and the log. Use the boxes to filter the log:

| Control | What it does |
|---|---|
| Animations (func_800D427C) | Shows the lines of animations the game started through `func_800D427C`. |
| Set directly | Shows the lines of animation ids that changed without that function. |
| Zone | Shows the lines of zone changes. |
| P1 to P4 | Shows the lines of that player. |
| Clear | Empties the log. |
| Copy | Puts the lines that pass the filters on the clipboard. |
| Save | Writes the lines that pass the filters to `player_console.txt` in the program's folder (the build folder for a build you made). |
| Follow | Keeps the log scrolled to its newest line. |

### What it shows

#### The table

| Column | What it shows |
|---|---|
| P | The player, 1 to 4. An empty slot says "empty". |
| name | The game's own long name for the character, from the game's `buildWrestlerNameRecord`, for the costume the game loaded. That is how Kanyon (`0x404`) shows as "Mortis" in his costumes 1 and 3. |
| game id | The character id as the game stores it, `0xBNN` ([CHARACTERS.md](../CHARACTERS.md)). |
| bank/entry | The id split up: its bank (bits 8 to 11) and its entry in the bank (the low byte minus 1). |
| costume | The costume the game loaded for the slot (`D_8007DFB0`), or `?` when unknown. |
| where | `RING`, `apron` or `floor`, from the game's zone flags; `ring+apron` while climbing in, `apron+floor` while diving out. |
| x, y, z | The position. Y is 90 on the mat and the apron, 0 on the floor. |
| side | The side of the ring the player is on: +Z, +X, -Z or -X. |
| anim frame state | The animation id (a resource id), its frame over its length, and the action state in hexadecimal with its name. |

#### Memory

Open "Memory" to see, for each player:

- the wrestler record's N64 address (`D_800F9D10` + slot × 0x3B0) and its PC address, for a debugger;
- the character id's offset in the record (+0x002), its N64 address and its value;
- the slot's entry of `D_8006A2A4` (the character each of the four on-screen people shows), its N64 address
  (0x8006A2A4 + 2 × slot) and its value.

#### The log

Each line starts with the match frame, then the player as `P1 <short name> (0x<id>)`, and ends with the player's
position. There are three kinds:

| Kind | What the line says | When it is added |
|---|---|---|
| Animation | `anim 0xNEW <- 0xOLD  mode M` | The game's `func_800D427C` starts an animation. It gives the new id, the id it replaces, and the caller's mode. |
| Set directly | `anim 0xNEW <- 0xOLD  set directly` (shown in blue) | An animation id changed without that function. Some places in the game write the id themselves. The port finds the change at the end of the frame. |
| Zone | `now in the ring (was on the apron)` (shown in yellow) | A player's zone changed. The zones are "in the ring", "on the apron", "on the floor", "between ring and apron" and "between apron and floor". |

The log keeps its last 5000 lines. Only the lines in view are drawn, so a full log costs little. If more than 1024
changes come in one frame, the oldest are lost and a line says how many.

### How it works

#### Hearing about animations

1. In the decompilation, `func_800D427C` (which starts an animation on a wrestler) calls the port's
   `port_anim_started` on PC. It is declared in `source/include/port.h`.
2. `port_anim_started` (in `src/game_sdk.c`) passes the call to the hook that the Player Console set
   (`game_sdk_set_anim_hook`).
3. The hook notes the event, with the match frame and the player's position, in a ring of the latest 1024 events
   (`src/dev/dev_records.c`).

#### Finding the other changes

Once per game frame, in the frame hand-off (the moment the game hands a finished frame to the port and waits):

1. `dev_players_frame` compares each player's animation id and zone with the last ones it saw.
2. A different animation id that `func_800D427C` did not report becomes a "set directly" line.
3. A different zone becomes a zone line.
4. When the match frame goes back down, a new match has started, and the noted values are forgotten. The first value
   seen for a player is not logged as a change.
5. The window then takes the new events and turns them into lines.

Outside a match (overlay 2, the match's code, not loaded) nothing is read or logged.

#### Only reading

The console reads the game's records and calls the game's name function through `src/dev/dev_records.c`, which is
compiled with the game's settings (the `dev_players_*` functions). It does so in the game's frame hand-off, while the
game waits, as the [Match Inspector](f1-menu-and-windows.md#3-the-match-inspector) does.

## 5. The Costume Colours

1. Go to a screen that shows wrestlers: a match, or a menu such as the character select or the Costume Change menu.
2. Press F1 to show the menu bar. Open **Enhancements** and choose **Costume Colours**.
3. The window lists each wrestler the game has loaded, by player and character id: "Player 1: wrestler 0x001". A
   wrestler shown twice (a mirror match) is listed once, because both share one setting.
4. Each wrestler has a row for colour 1 and one for colour 2. A row is greyed, with "this costume has none", when the
   costume has no parts of that colour (as in the game's menu).
5. Tick **Colour 1** (or **Colour 2**). The wrestler now takes your colour, which starts as the painted one. The small
   square beside the box shows the colour as painted; rest the pointer on it to read it as `#RRGGBB`.
6. Click your colour's square to open the colour wheel, and pick a colour. The window shows it as `#RRGGBB`.
7. Untick the box to go back to the game's colour. The window then says which one: "the game's colour N" (the Costume
   Change menu's choice) or "as painted".

The settings file, `turnbuckle-dive.cfg.json`, is in the folder the program starts from. The window writes it once you
let go of the mouse button, not on every step of a drag.

| Setting | What it keeps |
| :-- | :-- |
| `gCostumeColoursShown` | Whether the window is open. |
| `gCostumeColour1_BNN` | Colour 1 of character `0xBNN` (bank `B`, entry `NN`), as a number written 0xRRGGBB. For example `gCostumeColour1_001` is Sting's. No setting: the game's own colour. |
| `gCostumeColour2_BNN` | Colour 2 of character `0xBNN`, the same way. |

When the program starts, it reads these settings for every character id the game can have (banks 0 to 31, entries 1
to 31) and hands them to the port. So the colours apply even while the window is closed.

### How it works

#### How the game colours a costume

A *palette* is a small table of colours that a picture uses. Each body part's picture has one.

1. Some palettes have a second row of 16 entries after their 16 colours. Those entries are *keys*: they mark which
   colours may change.
2. A key that is green marks a colour 1 colour. A key that is blue marks a colour 2 colour.
3. When the game colours a wrestler, `func_8000B884` replaces each marked colour with a shade from the game's colour
   table, resource `0xA51`. The table has 15 rows of 16 shades, lightest first. The Costume Change menu's choice picks
   the row; choice 15 leaves the colour as painted.
4. The key's own brightness picks which of the 16 shades a colour takes.

So colour 1 is not one piece of the costume. It is every part that the costume's artist marked green, and that differs
from costume to costume. For example, Sting's colour 1 is his tights and his colour 2 a red trim on two parts; his face
paint is not marked and keeps its colour. Hollywood Hogan's colour 1 is his tights and his colour 2 their white
lettering.

The skin works the same way, with red marks in the palette itself. Its shades come from the body part's skin table
(resources `0xA52` to `0xA61`), in the row of the skin tone the head gives the body
([CHARACTERS.md](../CHARACTERS.md), "The heads").

#### Your colour

On PC, `func_8000B884` first asks the port for the wrestler's own colour (`port_costume_ramp`, `src/game_sdk.c`).
When there is one:

1. The port turns it into 16 shades, shaped like the game's own rows. Shade 7 is the colour itself.
2. The lighter shades (6 down to 0) go toward white, 7% of the way a step: 49% at shade 0.
3. The darker shades (8 to 15) go toward black, by 1/16 a step: half the colour at shade 15.
4. These steps are the averages of the game's 13 coloured rows.
5. A marked colour takes the shade of its key, as it would from the game's row.

The palettes hold 15-bit colours (RGBA5551: 5 bits each of red, green and blue, and one bit of alpha). So a colour you
pick is rounded to 5 bits a component. The port writes each shade with its two bytes in the N64's order, because the
palettes stay in that order on PC.

#### When a change shows

The game colours a palette only when it builds a wrestler or changes a colour. So the window has the wrestler coloured
again at once (`dev_records_recolour` in `src/dev/dev_records.c`):

1. It finds each player slot that shows that character.
2. For each of the slot's 23 body parts that has a palette, it calls `func_8000B884` again, as `func_8000BB40` does
   when the game's menu changes a colour.
3. Fast3D, LibUltraShip's renderer, keeps decoded textures. It decodes them again because their palettes changed
   (LibUltraShip patch 0009, in `cmake/patches/libultraship/`).

The game's own save is left alone. So when you untick a colour, the original game's Costume Change choice comes back.

## The game's functions on this page

### func_800D427C: starts an animation on a wrestler (address 0x800D427C, overlay 2)

Sets a wrestler's animation, and when it is a new one, reads its details and starts it from its first frame.

```
func_800D427C(w, animId, mode):
    D_800EB680[w's slot] = w's animation id now (the one being replaced)
    w's animation id = animId
    if animId differs from the one replaced:
        on PC: tell the port (port_anim_started: slot, new id, replaced id, mode)
        D_800EB680[w's slot] = animId
        read the animation's details into w's "anim" (decodeAnimationMetadata)
        replace the 0 and 0xFF markers in those details by 1 or by the animation's length
        start at frame 0, with the animation's length of frames left
        D_800EB6B8[w's slot] = mode (the caller's mode)
```

A wrestler record's animation id set to -1 forces the next call to start the animation again. File:
`source/src/code_800BBA00/func_800D427C.c`.

`buildWrestlerNameRecord` writes a character's 0x2A-byte name record for one costume: a long name of up to 25
characters at +0, a short name of up to 11 at +0x19, and five appearance bytes at +0x24. It names Kanyon (`0x404`)
"Mortis", and AKI man (`0x601`) "THQ man", in costumes 1 and 3. File: `source/src/main/buildWrestlerNameRecord.c`.

### func_8000B884: colours one body part's palette (address 0x8000B884)

Writes the colours of one body part of one player slot, from its painted palette, its keys and the chosen colours.

```
func_8000B884(out, slot, part):
    load the colour table, resource 0xA51, into D_800485F0 (15 rows of 16 shades)
    on PC: ask the port for this wrestler's own colours 1 and 2 (port_costume_ramp)
        (the wrestler: D_8006A2A4[slot], the character the slot shows)
    palette = D_8007C438[slot][part]
    if the palette has a key row (its colour count, D_8007C318[slot][part], is 17 or more):
        for colour 1 (green keys: mask 0x07C1) and colour 2 (blue keys: mask 0x003F):
            for each of the 16 colours i:
                key = palette entry 16 + i
                if the key has no bits outside the mask, and is 2 or more:
                    shade = 15 - (the key's bits in the mask, shifted down by D_80030868, halved)
                    on PC, if the wrestler has its own colour: out[i] = its shade
                    else if the menu's choice (D_80075440[slot][colour]) is below 15:
                        out[i] = D_800485F0[choice * 16 + shade]
                    else: out[i] = the painted colour
    if the part has a skin table (D_8003086C[part]; resources 0xA52 to 0xA61):
        load it into D_800485F0
        for each palette colour with no bits outside the red mask 0xF801, and 2 or more:
            out[i] = the row of the slot's skin tone (D_80075440[slot][0]), at the shade the mark gives
    if D_800307A0 is 1: turn the colours grey (when the game sets it is not traced here)
```

File: `source/src/main/func_8000B884.c`.

### func_8000BB40: colours a slot again (address 0x8000BB40)

The game calls it when the Costume Change menu changes a colour. It keeps the new choices and colours every palette of
the slot again.

```
func_8000BB40(slot, unused, colour1, colour2):
    character = D_8006A2A4[slot]
    skin tone = the record of the head the slot wears, at +0x16
        (the character's head list in D_80032B44; the head's place in it, D_8007DFB0[slot])
    keep colour1, colour2 and the skin tone in D_80075440[slot]
    for each of the slot's 23 body parts that has a palette (D_8007C438[slot][part]):
        colour it again (func_8000B884)
```

File: `source/src/main/func_8000BB40.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `src/debug.cpp`, `debug.h` | The menu bar: the three menus, Reset and Quit, the cursor, the Gfx Debugger's held frame. |
| `src/dev/inspector.cpp` | Fills the menus: the windows, the Boot and Championship submenus, the settings' names, Reset (`Restart`). |
| `src/game_sdk.c` | `port_championship_matches` and `port_cruiserweight_all_groups`. |
| `src/championship_draw.c`, `championship_draw.h` | The Extended pool and the shuffle fix; the header explains the game's draw. |
| `src/context.cpp` | The window's start: the cursor under a debugger and under WSL, the Wayland display. |
| `source/include/port.h` | The port functions the game's code calls. |
| `src/dev/inspector.cpp`, `inspector.h` | The window and the Match Inspector: the keys, the table, the map, the switches, the draw order, the console commands. |
| `src/dev/dev_records.c`, `dev_records.h` | Reads the wrestlers, the match and the work blocks; hides and shows draw groups. Compiled with the game's settings. |
| `src/dev/dev_match.c` | Calls the window at each frame, and the hide hooks around the building of each frame. |
| `src/dev/wr_states.h` | The names of the states and phases. |
| `src/debug.cpp` | The F1 menu bar ([F1 menu bar](f1-menu-and-windows.md#1-the-menu-bar)). |
| `src/dev/player_console.cpp`, `player_console.h` | The window: the table, Memory, the log, the filters, Copy and Save. |
| `source/src/code_800BBA00/func_800D427C.c` | The game's function that starts an animation, with the PC call to the port. |
| `src/dev/costume_colours.cpp`, `.h` | The window, and the settings it reads and writes. |
| `src/game_sdk.c`, `src/game_sdk.h` | Keeps each wrestler's own colours (`game_sdk_set_costume_colour`) and makes the 16 shades (`port_costume_ramp`). |
| `src/dev/dev_records.c`, `.h` | Reads which colours a costume has and how they are painted (`dev_records_costume`), and colours a wrestler again (`dev_records_recolour`). |
| `cmake/patches/libultraship/0009-decode-a-cached-texture-again-when-its-bytes-change.patch` | Makes Fast3D decode a texture again when its palette changes. |
| `source/src/main/func_8000B884.c` | The game's colouring, with the port's question on PC. |


