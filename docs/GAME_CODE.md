# Game code

Turnbuckle Dive plays WCW/nWo Revenge by running the game's own code on your PC. This page is the place to start: it
gives the big picture, the words you will meet, and which page to read for each part of the game.

## The big picture

1. **Your ROM.** This repository holds none of the game's data. On the first start, the port reads your ROM and writes
   the game's *archive*, `revenge.o2r`: the game's pictures, models, animations, sounds and starting values, in a zip
   file. After that, the port starts from the archive.
2. **The game's own C.** The decompilation, in the folder `source` next to this repository, holds the game's code as C.
   Built for the N64, it makes the original ROM, byte for byte. The port compiles the same C files for the PC. A few
   places in them start with `#ifdef TARGET_PC`: those parts run only on the PC, and the N64 build skips them.
3. **Stand-ins for the N64.** The game was written to talk to the N64's chips and to Nintendo's libraries. The port
   gives it PC versions of them:
   - drawing goes to LibUltraShip's *Fast3D*, which turns the N64's drawing commands into OpenGL or DirectX;
   - sound goes to the port's own music player and mixer;
   - controllers and the keyboard come from LibUltraShip's *control deck*;
   - reads from the cartridge come from the archive.
4. **Every frame.** 30 times a second, the game reads the controllers, moves everything on, builds a list of drawing
   commands and hands it over. The port draws that list in the window and plays the sound.

```
your ROM ──(first start)──▶ revenge.o2r (the game's data)
                                   │
                                   ▼
   controllers ──▶   the game's own C, compiled from source/
                          │                      │
                 drawing commands          sound commands
                          ▼                      ▼
              LibUltraShip's Fast3D     the port's music player and mixer
                          ▼                      ▼
                     your screen            your speakers
```

## Words to know

| Word | What it means |
| :-- | :-- |
| ROM | The contents of the game cartridge, as one file (`.z64`). |
| Decompilation | The game's code turned back into C by hand, so that it builds the exact same ROM. It lives in the folder `source`. |
| Port | This program: the game's C compiled for the PC, with PC stand-ins for the N64's chips. It is not an emulator. |
| LibUltraShip | A library shared by several PC ports of N64 games. It draws N64 drawing commands, reads controllers, plays sound and gives the F1 menu. |
| Resource | One piece of the game's data: a texture, a model, an animation, a song. The ROM holds 7657 of them, each with a number, its *id*. |
| Archive | `revenge.o2r`, the zip file the port writes from your ROM. LibUltraShip reads it. |
| Overlay | A piece of the game's code that is loaded into memory only while it is needed. Revenge has two: overlay 1, the menus, and overlay 2, the match. |
| Display list | A list of drawing commands that the game hands to the graphics chip, one list per picture. |
| Frame | One step of the game, and the picture it draws. The game runs 30 frames a second. |
| Byte order | The order of the bytes inside a number. The N64 stores the biggest byte first and a PC the smallest first, so the port turns the game's data around when it loads it. |
| `TARGET_PC` | The switch in the game's C that marks the parts written for the PC. |
| `func_80003684` | A game function that has no name yet. Its name is its address in the N64's memory. Each page explains every such function it names, in plain pseudocode. |
| `D_800482E0` | A game variable that has no name yet, named the same way, by its address. |
| Headless | Running without a window, as the tests do. |
| Setting | A choice kept in the settings file, `turnbuckle-dive.cfg.json`, under a name such as `gChampionshipExtendedPool`. LibUltraShip calls these *cvars*. |

## The pages

All the pages are in [game-code/](game-code/).

| Page | Read it to learn |
| :-- | :-- |
| [How the port runs the game](game-code/how-the-port-runs-the-game.md) | Where the game's C comes from, how it is compiled, what the port gives it in place of the N64, how the game's variables get their starting values, and the archive. |
| [Drawing](game-code/drawing.md) | How the game builds a picture, how the port draws it, the graphics settings and 60 pictures a second. |
| [The boot and the menus](game-code/boot-and-menus.md) | How the game starts, how its menus work, how a menu choice becomes a match, championship runs, and the save file. |
| [Sound](game-code/sound.md) | How the game's music and sound effects are played on the PC, the Sound Player, and checking the sound against the original. |
| [Controllers](game-code/controllers.md) | Game pads and the keyboard, the default controls, the Input Editor, and recording or scripting the controllers for tests. |
| [The match](game-code/the-match.md) | The developer match: a match straight from the start, its options and checks, and how to get the same match every time. |
| [The F1 menu and its windows](game-code/f1-menu-and-windows.md) | The menu bar and its settings, the Match Inspector, the Player Console and the Costume Colours. |
| [Moves and characters](game-code/moves-and-characters.md) | Where the moves are, the Move Viewer, Extra Characters and the Profile Move Editor. |
| [Testing and debugging](game-code/testing-and-debugging.md) | Comparing the port with the original game, the ROM loader tests, and stepping through the game's code in a debugger. |

[TESTING.md](TESTING.md) lists every test. [CHARACTERS.md](CHARACTERS.md) and [PROFILES.md](PROFILES.md) list the
game's characters and the profiles that decide how they fight. [VIEWER.md](VIEWER.md) explains the asset viewer.

## Looking for an old section?

This page used to hold everything. Its old sections are now here:

| Old section | Now on |
| :-- | :-- |
| Where the game's C comes from; How it is compiled; What the port provides to the game; The game's variables; Resources in the PC's byte order; Every file of the game: td_game_all; Adding a game file; The game's archive | [How the port runs the game](game-code/how-the-port-runs-the-game.md) |
| The picture; The monitors; The graphics settings; 60 pictures a second | [Drawing](game-code/drawing.md) |
| The developer boot; The save file; The splash screen | [The boot and the menus](game-code/boot-and-menus.md) |
| The Sound Player; Comparing the sound with the original; A match's sound | [Sound](game-code/sound.md) |
| Playing the match | [Controllers](game-code/controllers.md) |
| The developer match; The memory check; Options; The checks; The same match every time | [The match](game-code/the-match.md) |
| The Match Inspector; The Player Console; The Costume Colours | [The F1 menu and its windows](game-code/f1-menu-and-windows.md) |
| Where the moves are; The Move Viewer; Extra Characters; The Profile Move Editor | [Moves and characters](game-code/moves-and-characters.md) |
| Debugging the match; Comparing with the original game; A match from the menus, against the original; The ROM loader test; A second reader of the resources; Stepping through game code | [Testing and debugging](game-code/testing-and-debugging.md) |
