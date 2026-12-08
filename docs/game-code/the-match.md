# The match

The *developer match* plays a whole match with the game's own code, straight from the start, without the menus. It is
the quickest way to see the match code run, and the tests use it to check that the port plays the match as the N64
does.

## In short

- It does what the N64 does before a match, in the same order, then runs the game's own match code.
- By default it is Sting against Hollywood Hogan, both played by the computer (the CPU), in arena 0, with a 5-minute
  time limit and run-ins off.
- It checks itself as it runs and ends with `dev-match: passed after N frames`, or with a `FAIL:` line.
- With the same random seed (the number the game's random numbers start from) it plays the same match, frame for frame.
- It needs the build that holds every game file of the developer program, `td_game_all`
  ([how the game is compiled](how-the-port-runs-the-game.md#2-how-it-is-compiled)).
- Logs and pictures it writes are made from your ROM: keep them in the build folder, never in the repository.

## How to use it

### Start a match

From the `turnbuckle-dive` folder, with the `debug` preset built:

```
./build/debug/turnbuckle-dive --dev-match
```

The program finds the ROM as the other modes do: give its path as the last argument, or set `TD_ROM`.

A battle royal instead: Sting, Hollywood Hogan, Giant and Ultimo Dragon, each on their own, all four played by the CPU.
From the `turnbuckle-dive` folder:

```
./build/debug/turnbuckle-dive --dev-match --headless --battle-royal --time-limit 10
```

`--headless` means "no window": the match runs as fast as it can and prints a line every 300 frames.

Other wrestlers, by character id ([CHARACTERS.md](../CHARACTERS.md) lists them). This puts the intro's truck driver
(`0x905`) with Sting's moves against Giant-Stinger (`0x20A`). From the `turnbuckle-dive` folder:

```
./build/debug/turnbuckle-dive --dev-match --wrestlers 0x905,0x20A --moves-from 0x001,0
```

### Options

| Option | What it does |
|---|---|
| `--headless` | No window. The match runs as fast as it can and prints a line every 300 frames. The tests use it. |
| `--wr-log FILE` | Writes the *wrestler log*: the four wrestler records at every frame (format below). |
| `--res-log FILE` | Writes one line per resource the game loads: `frame N: resource 0xID` (frame 0 is the boot). |
| `--seed N` | Starts the random seed (`xseed`) at N instead of the ROM's value: a different match. |
| `--players 1` | Sting (or the first of `--wrestlers`) is played on controller 1, against the CPU. `0`, the default, is CPU against CPU. Any number above 0 counts as 1. |
| `--time-limit MINUTES` | 5 by default; 10, 15, 30 or 60; `0` for none (the match then ends only by a fall, a submission, a count-out and the like). Another number gives 5 minutes. |
| `--battle-royal` | A battle royal of four, each on their own (below, "What the match is set up with"). |
| `--wrestlers ID,ID,...` | The wrestlers by character id, in place of Sting and Hollywood Hogan (two) or the battle royal's four. Ids are hexadecimal, with or without `0x`: `0xBNN` is bank B, then the entry's number + 1. Any id the game's character tables hold works, also one the menus never offer, such as `0x20A` (Giant-Stinger) or `0x905` (the intro's truck driver). |
| `--moves-from ID,ID,...` | For each wrestler, in the same order, the character whose profile, moves and animations it takes; `0` keeps its own. It keeps its own look, name and sounds. A manager or valet plays as a ringside companion (no grapples, it starts on the floor); with a wrestler's moves it wrestles. The game's table is by character, so a character in two slots takes the same moves for both. |
| `--record-pads FILE` | Saves every controller read, in the order the game makes them ([Controllers](controllers.md), "Pad files"). |
| `--replay-pads FILE` | Gives the game the reads of such a file again. |
| `--pad-script FILE` | Controller 1 presses buttons at given frames ([Controllers](controllers.md#pad-scripts), "Pad scripts"). Needs `--players 1`. |
| `--pad-bot SEED` | Controller 1 moves and presses at random, from SEED; never Start. Needs `--players 1`. |
| `--matches N` | Plays N matches one after the other, each as the first ("Several matches" below). |
| `--screenshot FILE` | Saves the window as a PNG at frame 300; `--screenshot-frame N` picks another frame. OpenGL only. |
| `--screenshot-every N` | With `--screenshot PREFIX`: saves the window every N frames, as `PREFIX-NNNNN.png`. OpenGL only. |
| `--dump-frame N FILE` | Writes every drawing command of frame N to FILE, with the vertices each `G_VTX` loads (position, texture coordinates S and T, colour). [TESTING.md](../TESTING.md), "Seeing the drawing commands". |
| `--hide-group N` | Does not draw draw group N, as the [Match Inspector](f1-menu-and-windows.md#3-the-match-inspector)'s switches do. May be given more than once. |
| `--capture-match-frames N,N,... DIR` | At each of those match frames (up to 64), saves the window as `DIR/port_NNNNN.png` and the frame's display list as `DIR/port_NNNNN.txt` ([comparing with the original](testing-and-debugging.md#1-comparing-with-the-original-game)). |
| `--no-idle-randoms` | Draws no random numbers in place of the N64's idle thread ("The same match every time" below; [comparing with the original](testing-and-debugging.md#1-comparing-with-the-original-game)). |
| `--sound-lockstep DIR` | The match's sound, in step with a recording of the original's ([sound](sound.md)). |
| `--leak-per-frame BYTES` | Allocates that many bytes at every frame and never frees them, to show that the memory check catches a leak. |
| `--no-watchdog` | No watchdog. The VS Code entries use it, so a stop at a breakpoint is not taken for a hang. |
| `--archive FILE` | Reads the game from its archive instead of the ROM ([the archive and the loader](how-the-port-runs-the-game.md#5-the-games-data-and-the-archive)). |

A wrong character id ends the program at once, before any window opens, with a message that names the wrong one (exit
code 2). A profile number given in place of a character id is recognised, and the message names the character that has
that profile.

### Playing it yourself

`--players 1` puts Sting on controller 1, against the CPU. [Controllers](controllers.md) has the controls, and how to
record, replay or script the controllers.

### Several matches

`--matches N` plays N matches one after the other. Before each match after the first:

1. Overlay 2 (the match's code and variables, below) is loaded afresh, as the N64's boot loop does.
2. The match settings are written again (a match writes the end health into them).
3. The random seed and the pads go back to the first match's start.

Match n's wrestler log is the `--wr-log` file with `.n` after it. Each later match plays as the first, except for the
joints in its first log entry. The game copies them from the scene's objects, which keep the last match's poses; the N64
does the same. `tools/wr_log.py diff A B --from 1` leaves that entry out.

### Comparing two runs

`tools/wr_log.py` reads the wrestler log. It needs only Python 3.

- `show FILE [--every N]` prints the state, health and position of wrestlers 0 and 1 every N frames (300 by default).
- `diff A B [--from N]` names the first frame, wrestler and field where two logs differ (exit code 1), or prints
  `the same` (exit code 0). It exits with 77 when a log is missing. `--from N` starts at entry N (0 is the first).

From the `turnbuckle-dive` folder:

```
./build/debug/turnbuckle-dive --dev-match --headless --wr-log build/debug/a.wrlog
./build/debug/turnbuckle-dive --dev-match --headless --wr-log build/debug/b.wrlog
python3 tools/wr_log.py diff build/debug/a.wrlog build/debug/b.wrlog
```

The wrestler log's format, little-endian: `TDWRLOG1`; u32 record size, u32 number of records (4), u32 number of
fields; for each field a u16 name length, the name, u32 offset and u32 size; then one entry per frame: u32 frame, u32
match frame (`D_800E2FAC`), u32 seed (`xseed`), i32 phase, and the four wrestler records as the PC holds them. The
address of each record's profile is written as 0, because addresses change from run to run.

Other seeds play other matches, which reach other code. Running many of them (`--seed 1`, `--seed 2` and so on) in the
`asan` preset is a quick way to find bugs.

### The tests

These tests check the developer match and its tools; `ctest` runs them ([TESTING.md](../TESTING.md)). The ones that
play a match play it without a window. Without a ROM they report "skipped" (the program exits with 77).

| Test | What it runs or checks |
|---|---|
| `dev_match`, `dev_match_again` | The default match twice, each writing a wrestler log. |
| `dev_match_other_seed` | The match with `--seed 0x1234567`. |
| `dev_match_repeatable` | `wr_log.py diff` of the first two logs: they must be the same. |
| `dev_match_detects_change` | `wr_log.py diff` of the first log and the other seed's: it must say `differs`. |
| `dev_match_pads_record`, `dev_match_pads_replay`, `dev_match_pads_replay_same` | Sting played by the pad bot (seed 7), every read recorded, then replayed; the two logs must be the same. |
| `dev_match_two_matches`, `dev_match_two_matches_same` | `--matches 2`; the second log must equal the first from entry 1. |
| `dev_match_pause_restart` | `tests/pads/restart.txt`: the match must restart and then pass. |
| `dev_match_pinfall` | No time limit, the pad bot (seed 4): it must end with a wrestler in state 39 (pinned). |
| `dev_match_royal`, `dev_match_royal_again`, `dev_match_royal_repeatable` | The 10-minute battle royal twice; the two logs must be the same. |
| `dev_match_detects_leak` | `--leak-per-frame 64`: it must fail with the memory check's message. |
| `byte_order_match` | Only in the `order` preset: the byte-order check finds no wrong read in the default match. |
| `gdb_knows_game_macros`, `gdb_prints_wrestlers` | Only with gdb and a Debug build: gdb knows `WR_FLAG_LEGAL`, and prints a wrestler record as one line. |
| `screen_copy` | How a frame's display list is read for the monitors ([Drawing](drawing.md), "The monitors"). Needs no ROM. |

## How it works

### What the N64 does before a match

The N64's boot loop, `func_80013108`, never returns. It sets up graphics, sound, controllers and the table of resource
sizes once. Then it runs two *overlays* in turn, forever. An overlay is a piece of code the game loads into the same
memory area only when it needs it: overlay 1 is the menus, overlay 2 is the match. The menus write the match settings
into memory that both overlays can see; the match reads them.

### What the developer match does instead

It does the same, in the same order, but skips the menus:

1. It loads the game's variables: those of `main` (the code that is always loaded) start from the ROM, and overlay 2's
   are loaded as `func_80000700` loads overlay 2.
2. It makes the four calls that open the boot loop: `func_80001260` (graphics), `func_80003120` (sound),
   `func_80003D20` (controllers) and `initializeAssetSizeTable` (the table of resource sizes).
3. It calls `func_8002B750`, which builds the wrestlers' name table. On the N64 the menus call it.
4. With `--moves-from`, it points each borrowing character at the other character's profile, moves and animations, in
   the game's character table `D_80038A64`. This happens once: the table belongs to `main`, which a second match does
   not reload.
5. It writes the settings the menus would write for the match (next part).
6. It calls overlay 2's entry, `func_80090000_ovl2`, which runs the whole match and returns when it ends.

### What the match is set up with

Three blocks of the game's memory hold the settings:

- `D_8007E228`: the match setup block. Its first word is not a setting and is never written (`func_80001260` sets it).
- `D_8007E8C0`: the players' controllers and the match type.
- `D_8007EF30`: the game's options and the menus' own records.

| Where | Value written | Meaning |
|---|---|---|
| `D_8007E228` +0x58 | 0x120 (singles), 0x400 (battle royal), plus bit 0x1 to 0x8 for each slot the CPU plays or that is empty | Match kind: singles with slot 2 on the other team, or everyone on their own |
| `D_8007E228` +0x60 + 8 × slot | `FF 32 32 32 32 32 00 00` | Health and the five body parts full, nothing carried |
| `D_8007E228` +0x92 | the limit's place in the game's table `D_800E399C` (none, 5, 10, 15, 30, 60 minutes) | Time limit |
| `D_8007E228` +0x608 | 0x7F | Music on |
| `D_8007E228` +0x610 + 4 × slot | 5 | Damage handicap ×1.0 |
| `D_8007E228` +0x624 | 1 | The song of arena 0 |
| `D_8007E228` +0x688 + 4 × slot | character id | The slot's wrestler |
| `D_8007E8C0` +0x000 + 4 × slot | 1 = player on controller 1, 0 = CPU, -1 = empty | Who plays the slot |
| `D_8007E8C0` +0x010 | 0 singles, 3 battle royal | Match type |
| `D_8007E8C0` +0x048 + 9 × slot | `00 01 05 03 02 04 07 06 0A` | The default button mapping |
| `D_8007E8C0` +0x66C | 2 (a count-out at 20), 0 in a battle royal (none) | Ring-out count |
| `D_8007EF30` +0x000 | 1 | The default of the blood option |
| `D_8007EF30` +0x170 | 0x0033; 0x0433 in a battle royal | Rules: the first preset's, run-ins off; 0x400 means a wrestler thrown over the top rope is out |
| `D_8007EF30` +0x1A0, +0x1A1 | the menus' time-limit and ring-out choices | What the menus would show |
| `D_8007EF30` +0xCE0 | 0 | Arena 0 |
| `D_8007EF30` +0xCFC | 1; 6 in a battle royal | A menu choice the menus copy there; its meaning is not traced yet |

A battle royal also writes the values that a run of the menus to Special Match, Battle Royal leaves different from a
singles match: all four slots in the match (`D_8007E228` +0x08, `D_8007E8C0` +0x70), the menus' record of each slot
(`D_8007EF30` +0x4C + 0x10 × slot), the line-up (`D_8007EF30` +0xC90), the menus' match mode 0x0183 (`D_8007EF30`
+0x008; bit 0x80 marks the battle royal), four wrestlers (+0x00C), and run-ins off (+0x1A8).

### What happens at each frame

The game hands each finished frame to the port (`port_present`, in `src/game_sdk.c`). The developer match's hook then:

1. Counts the frame and tells the watchdog the program is alive.
2. Reads the four wrestler records and writes them to the wrestler log, if there is one.
3. Every 300 frames, reads the memory (next part). A headless run prints a line with the frame, the match frame, the
   phase, each wrestler's health and the heap.
4. Prints how the wrestlers stand when the match ends (phase 2 to 3), for example a wrestler in state 39, "pinned".
5. Notices a restart: the phase goes back down.
6. From 91 frames after phase 4 begins, presses A every other frame (pressed one frame, released the next), so the
   results screen sees a new press.
7. Works out the script's or the bot's buttons for the next pad read.
8. Calls the window, if there is one ([Match Inspector](f1-menu-and-windows.md#3-the-match-inspector)).

### The checks

The developer match ends with `dev-match: passed after N frames`, or `dev-match: FAILED after N frames` (exit code 1)
after one or more `dev-match: FAIL:` lines. It checks:

- The match ends: the phase (`D_800EB465`, 0 setup, 1 intro, 2 fight, 3 ending, 4 results) reaches 4 and never goes
  past 4. The fight phase has six end checks, and each one that is true adds 1 to the phase. Two in one frame would skip
  phase 3; three would push it past 4, where the match never ends.
- The match's first five loads are resources 0x126 to 0x12A, in that order (`resetMatchState`).
- In a headless run, the heap does not grow after the first minute (the memory check, next part).

Two checks stop the program instead of printing `FAIL:`:

- A match still running after 20000 frames has hung. A long time limit raises this to the limit's frames plus 6000
  (the game's clock runs at 30 frames a second, 1800 a minute). With no time limit it is 216000 frames, two hours. The
  program stops with `Turnbuckle Dive stopped: dev-match: the match has not ended after N frames`.
- A *watchdog*, a separate thread, stops the program when no frame arrives for 3 seconds: a hang inside one frame.

### The memory check

Every 300 frames the developer match reads how much memory the program holds (`src/dev/dev_memory.c`):

- The *heap*: the bytes that `malloc` and `new` have handed out and not had back. On Linux the C library says
  (`mallinfo2`); in the `asan` preset AddressSanitizer says; on Windows the program adds up the busy blocks of the
  process's heap.
- The program's resident memory: how much of it is in the computer's memory now, and the most so far.

In the `order` preset (the byte-order check, [TESTING.md](../TESTING.md)) the check's own records are left out
(`order_check_own_bytes`). That check keeps 320 KiB of records for each 64 KiB of memory the game first writes to, to
the end. Without this, a match that writes to new places would look like a leak.

What it does with the readings:

1. One minute into the match (frame 1800), when the match has loaded what it starts with, the heap's value becomes the
   base.
2. After that it keeps the highest value.
3. At the end it prints how long the frames took, and the heap one minute in, at the end and at most.
4. In a headless run, a heap more than 256 KiB above the base fails the match. Memory taken again and again and never
   given back is a *leak*.

A match in the window only reports, once a minute, since the window's menus take memory as they open.

LeakSanitizer (in the `asan` preset) finds memory that nothing points to any more when the program ends. This check
also finds memory the program still points to but keeps taking, such as a list that grows at every frame. It works on
Windows too.

### The same match every time

A run with the same seed gives the same match, frame for frame, in a Debug build and in the `asan` preset, wherever
the system puts the program in memory. Two things make it so:

- On the N64 an *idle thread* (`func_800004B8`) calls `guRandom` whenever the processor has nothing else to do.
  `guRandom` is the game's random number function; each call moves the seed `xseed` on. So on the N64 the seed moves
  on by however much idle time each frame leaves. On PC no thread idles. Instead `port_present` draws one random number
  at each frame and at each wait for the screen refresh (`g_idle_randoms` in `src/game_sdk.c`; `--no-idle-randoms`
  makes it 0).
- A few game functions read a local variable before they set it, where the N64 reads whatever its stack held. Game
  files are compiled with `-ftrivial-auto-var-init=zero` (in `td_game_code`, `CMakeLists.txt`), so such a variable
  starts as zero on every run.

The four wrestlers' records (`D_800F9D10[4]`, 0x3B0 bytes each), with their states, health and spirit, are
explained in the decompilation's `docs/wrestler.md`. How the picture is drawn is on [Drawing](drawing.md); debugging a
match step by step is on [Testing and debugging](testing-and-debugging.md).

## The game's functions on this page

The functions of the boot that the developer match runs (`func_80013108`, `func_80000700`, `func_8000082C`,
`func_80090000_ovl2`) are explained on [The boot and the menus](boot-and-menus.md). `func_80001260` is on
[Drawing](drawing.md), `func_80003120` on [Sound](sound.md), `func_80003D20` on [Controllers](controllers.md), and the
name tables (`func_8002B750`, `func_8002BAB8`) on [Moves and characters](moves-and-characters.md).

### func_80090030: the match loop (address 0x80090030, overlay 2)

Sets the match up, then runs it frame by frame until it ends.

```
func_80090030():
    set up: resetMatchState (the match's first loads, resources 0x126 to 0x12A) and the other parts
    wait for one screen refresh
    repeat every frame until "done":
        read the controllers (func_80003E78)
        if the pause menu is closed:
            run the opening fade until it is over (its colour 0xFF, 0xFF, 0xFF; not traced in detail)
            if the end flag (bit 0x80 of D_800FADCF) is set and the closing fade has finished: done
            else run the match one step (runMatchPhaseStateMachine)
        run the pause menu and take its answer (not traced here)
        an answer above 2 ends the match 60 frames later; answer 3 (restart) also sets D_800F99B0
        a player who newly presses Start (button bit 0x1000 in D_8006E178) opens the pause menu;
            Start or B closes it
        build and hand over the frame's picture
        keep asking for the match's song (D_8007E228 +0x624) at the volume it wants
    after the loop: if the pause menu ended it, clear D_8007E228 +0x620
    stop the music, wait for two screen refreshes, clean up
```

File: `source/src/ovl2_80090000/func_80090030.c`.

`resetMatchState` resets the match's state and loads its first five resources. `runMatchPhaseStateMachine` runs one
step of the match's phases (`D_800EB465`, 0 to 4); in the fight phase its six end checks each add 1 to the phase.

### func_800004B8: the idle thread (address 0x800004B8)

On the N64, starts the system's managers and the game, then spends all spare time drawing random numbers.

```
func_800004B8(arg0):
    start the cartridge manager; D_8003DD98 = the cartridge's handle (osCartRomInit)
    start the scheduler, with NTSC or PAL timing from osTvType
    start the game's main thread, which runs the boot loop (func_80013108)
    lower its own priority to the lowest
    forever: guRandom()
```

On PC no thread runs it; `port_present` draws the random numbers instead. File: `source/src/main/func_800004B8.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `src/main.c` | Reads the command-line options and starts the developer match. |
| `src/dev/dev_match.c`, `dev_match.h` | The developer match: the set-up, the settings, the checks, the watchdog, the pad bot. |
| `src/dev/dev_pads.c`, `dev_pads.h` | Pad files, the pad script and the window's controllers. |
| `src/dev/dev_memory.c`, `dev_memory.h` | Reads the heap and the resident memory. |
| `src/dev/dev_records.c`, `dev_records.h` | Reads the wrestler records and the match; writes the wrestler log. Compiled with the game's settings. |
| `src/dev/wr_states.h` | The names of the wrestler states and match phases, for the debugger. |
| `src/dev/inspector.cpp` | The window: draws each frame, reads the controllers, copies the picture for the monitors. |
| `src/game_sdk.c` | `port_present`, `port_gfx_submit`, the idle random numbers, the controllers and the Rumble Pak. |
| `src/screen_copy.h`, `screen_copy.cpp` | The picture copy for the monitors. |
| `src/context.cpp` | The window's start: controller defaults, the game pad list, SDL's game pad part. |
| `tools/wr_log.py` | Shows and compares wrestler logs. |
| `tools/gdb/wrestler.py` | Shows a wrestler record as one line in gdb and VS Code. |
| `.vscode/launch.json` | The VS Code entries. |
| `CMakeLists.txt` | The tests listed above. |
