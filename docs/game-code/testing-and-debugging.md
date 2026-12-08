# Testing and debugging

This page explains how to check that the port does what the original game does, and how to follow the game's code
step by step when it does not. [../TESTING.md](../TESTING.md) lists every test.

## In short

- The original game, run in the emulator Project64, is the measuring stick. Project64 is only an outside tool on the
  developer's computer: it is never part of the port, and the port never runs inside it.
- The same match, with the same random numbers and the same controller presses, must give the same wrestler records
  frame by frame in both. Scripts record the original's records and compare them with the port's.
- Two tests check the game's data: the game's own loader must load all 7657 resources of your ROM with a known
  fingerprint, and a Python tool must read them the same way.
- The game's C is compiled with debug information, so a debugger can stop in any game function and show its
  variables, in VS Code or in gdb.

## Contents

1. [Comparing with the original game](#1-comparing-with-the-original-game)
2. [Checking the game's data](#2-checking-the-games-data)
3. [Debugging the match](#3-debugging-the-match)
4. [Stepping through the game's code](#4-stepping-through-the-games-code)
5. [The game's functions on this page](#the-games-functions-on-this-page)

## 1. Comparing with the original game

- Both sides play the same match: the same settings, the same controller presses and the same random numbers.
- A script inside Project64 writes down what the original does. The port writes the same things from its own run.
- `tools/n64_compare.py` compares them: the four wrestler records and the random seed at every frame, and the drawing
  commands and pictures of chosen frames.
- The port runs with `--no-idle-randoms`. The script makes the matching change in the original.
- The scripts live outside both repositories, in the decompilation's folder
  `notes/gameplay_route/work/reference/out/pj64/Scripts/`.
- The recordings are made from your ROM. Keep them out of the repository.

The commands below assume two things. The decompilation sits beside `turnbuckle-dive`, as `../source`. Project64 sits
in `C:\n64\pj64`. Change the paths if yours differ. The scripts write into folders under `C:\n64\out\`, which WSL
sees as `/mnt/c/n64/out/`.

### Setting up Project64 once

1. Use a Project64 4.0 development build.
2. Turn on its debugger ("Enable Debugger"). The scripts need it.
3. Choose the *interpreter* CPU core. (A *core* is the part of the emulator that runs the N64's code; the scripts need
   the slow, exact one.)
4. Turn off "Randomize SI/PI interrupts", so the emulator times things the same way on every run.
5. For pictures, open GLideN64's `GLideN64.ini` and set `frameBufferEmulation\copyToRDRAM=1`. GLideN64 then copies
   each frame's picture back into the N64's memory whole, where the script can save it.

Project64 runs one script by itself at start when `Config/Project64.cfg` names it under `[Debugger]`:

```
Autorun Scripts=td_lockstep.js
```

Keep a copy of `Project64.cfg` before you add that line, and put the copy back afterwards. While `td_lockstep.js` runs
at every start, the game always skips its menus.

### Comparing the developer match

The *developer match* is a match the port starts straight from the boot, with fixed settings (see
[The developer match](the-match.md)): Sting against Hollywood Hogan, arena 0, run-ins off. The script starts the
same match in the original. It can be CPU against CPU, or Sting on controller 1 with the presses of a pad file.

1. Set up Project64 (above).
2. For a match with a player only: record the presses in the port. `--pad-bot 4` lets the *pad bot* play controller
   1: random stick moves and button presses, drawn from seed 4. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-match --headless --no-idle-randoms --players 1 --pad-bot 4 --time-limit 0 \
       --record-pads build/debug/bot4.pads --wr-log build/debug/port.wrlog
   ```

   This run also writes the port's *wrestler log* (the four wrestler records at every frame) to `port.wrlog`.
3. Prepare the script's folder, `C:\n64\out\lockstep\`. For a match with a player, copy the pad file into it:

   ```
   mkdir -p /mnt/c/n64/out/lockstep
   cp build/debug/bot4.pads /mnt/c/n64/out/lockstep/
   ```

   Then write `C:\n64\out\lockstep\config.json`:

   ```json
   {"players": 1, "timeLimit": 0, "pads": "bot4.pads", "capture": [30, 300]}
   ```

   Without a `config.json`, the match is CPU against CPU with a five-minute limit, and a default list of frames is
   captured.

   | Key | What it sets |
   | :-- | :-- |
   | `players` | 1: Sting is played on controller 1. 0: CPU against CPU. |
   | `timeLimit` | The time limit, as an index into the game's table: 0 none, 1 five minutes. |
   | `pads` | A pad file made by the port's `--record-pads`, in the same folder. Its controller 1 plays the match. |
   | `capture` | The match frames whose drawing commands and pictures are saved. |

4. Copy the script and make it run at start. From the `turnbuckle-dive` folder:

   ```
   cp ../source/notes/gameplay_route/work/reference/out/pj64/Scripts/td_lockstep.js /mnt/c/n64/pj64/Scripts/
   ```

   Add `Autorun Scripts=td_lockstep.js` under `[Debugger]` in `Config/Project64.cfg`.
5. Start Project64 and open the ROM. The script plays the match. A little after the match ends, it writes
   `C:\n64\out\lockstep\done.txt` and pauses the emulator. Close Project64.
6. Put your copy of `Project64.cfg` back, to take the autorun line out.
7. Make the port's records and frames. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-match --headless --no-idle-randoms --wr-log build/debug/port.wrlog
   ./build/debug/turnbuckle-dive --dev-match --no-idle-randoms \
       --capture-match-frames 29,30,31,299,300,301 build/debug/lists
   ./build/debug/turnbuckle-dive --dev-match --no-idle-randoms --hide-group 5 \
       --capture-match-frames 29,30,31,299,300,301 build/debug/pictures
   ```

   - The first line writes the wrestler log of a CPU-against-CPU match. For a match with a player, step 2 wrote it.
   - For a match with a player, add `--players 1 --time-limit 0 --replay-pads build/debug/bot4.pads` to the other two.
   - The two capture runs open the window: capturing needs it.
   - Each frame is captured with its neighbours (29, 30, 31), because Project64 names a frame by the hand-off before
     its drawing. A *frame hand-off* is the moment the game hands a finished frame over to be drawn.
   - GLideN64 leaves the *HUD* (the display drawn over the match) out of the picture it copies back. So the pictures
     come from a second run that hides draw group 5, the HUD.
8. Compare. From the `turnbuckle-dive` folder:

   ```
   python3 tools/n64_compare.py records /mnt/c/n64/out/lockstep/lockstep.bin build/debug/port.wrlog
   python3 tools/n64_compare.py frames /mnt/c/n64/out/lockstep build/debug/lists --pictures build/debug/pictures
   ```

To compare the match's sound too, see [Recording a match's sound](sound.md#recording-a-matchs-sound).

### Reading the results

`records` compares every field of every wrestler, and the random seed, at every frame of the match:

- It prints `the same: N frames, every field of every wrestler and the random seed` when all agree.
- Otherwise it prints the first frame that differs, with each field that differs and its two values (`--max N`
  sets how many, 20 at first).
- It reads the list of fields from the port's program with `gdb`, so it needs `gdb` and a Debug build
  (`--binary FILE` names another program than `build/debug/turnbuckle-dive`).

`frames` compares each captured frame:

- The *display lists* (the drawing commands the game hands the graphics chip), command by command. It leaves out the
  words that hold memory addresses, which differ between the two machines. The lists pass when they agree. One
  difference is allowed: at the end, the N64 clears the memory for the next picture, which the port leaves out on
  purpose.
- The pictures. The port's window is cut to the game's 4:3 picture and shrunk to the N64's 480x240. They pass when 95%
  of the pixels (`--share`) are within 32 (`--tolerance`, out of 255) in every colour channel.
- `--out DIR` also writes the two pictures and their difference. `--max N` sets how many differences to print per
  frame (8 at first).

Both end with exit code 0 when everything agrees and 1 otherwise. `frames` ends with 2 when the folder holds no
captured frames.

To look at one wrestler log by itself, `tools/wr_log.py` prints each wrestler's state, health and position every 300
frames. From the `turnbuckle-dive` folder:

```
python3 tools/wr_log.py show build/debug/port.wrlog
```

### Comparing a match from the menus

The menus lead to a match by seven routes:

- Championship: U.S. Heavyweight, Cruiserweight and Tag Team title.
- Exhibition: Single Match and Tag Match.
- Special Match: Battle Royal and Handicap Match.

A [pad script](controllers.md#pad-scripts) (a text file of controller presses; with `--dev-boot` its frames count
from the boot's first frame, see [The developer boot](boot-and-menus.md#1-the-developer-boot)) can press Start through the title screens,
pick the route, then press A every 200 frames. That takes the default at each screen (character select, the rules)
and reaches the match. Such a run can be played in both and compared, from the boot to the match.

Two options of the developer boot (`--dev-boot`) make it possible:

- `--wr-log FILE` writes the wrestler log at every frame hand-off while overlay 2, the match's code, is loaded. (An
  *overlay* is code the game loads into one shared memory area only when needed; overlay 1 is the menus.)
- `--sound-lockstep DIR` makes the sound in step with a recording of the original's
  (see [How the lockstep works](sound.md#how-the-lockstep-works)). Without it, a scripted run has no sound. Every
  question the game asks its music library ("does a song still play?") is then answered no. The original's answers
  depend on what plays, so the two runs could go apart.

The steps, here for a route of 7,000 frames with the pad script `ROUTE.txt`:

1. Set up Project64 (above).
2. Run the route in the port and keep its controller reads. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-boot 7000 --headless --pad-script ROUTE.txt --no-idle-randoms \
       --record-pads ROUTE.pads
   ```

3. Copy `ROUTE.pads` into `C:\n64\out\route\`. Write `C:\n64\out\route\config.json`:

   ```json
   {"pads": "ROUTE.pads", "last": 7000}
   ```

4. Write `C:\n64\out\sound\config.json`:

   ```json
   {"last": 7000}
   ```

5. Make one script of the route script and the sound script. Each is wrapped in its own function so their names stay
   apart. From the `turnbuckle-dive` folder:

   ```
   S=../source/notes/gameplay_route/work/reference/out/pj64/Scripts
   { echo '(function () {'; cat $S/td_route.js; echo '})();'
     echo '(function () {'; cat $S/td_sound.js; echo '})();'; } > /mnt/c/n64/pj64/Scripts/td_route_sound.js
   ```

6. Add `Autorun Scripts=td_route_sound.js` under `[Debugger]` in `Config/Project64.cfg`. Start Project64 with the
   ROM. Wait for `C:\n64\out\sound\done.txt`; the sound script then pauses the emulator. Close Project64, and put
   your copy of `Project64.cfg` back.
7. Play the same route in the port, with the recorded presses, and compare. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-boot 7000 --headless --replay-pads /mnt/c/n64/out/route/ROUTE.pads \
       --no-idle-randoms --wr-log build/debug/route.wrlog --sound-lockstep /mnt/c/n64/out/sound
   python3 tools/n64_compare.py records /mnt/c/n64/out/route/route.bin build/debug/route.wrlog
   python3 tools/sound_compare.py /mnt/c/n64/out/sound
   ```

Five routes have been compared this way: Exhibition's Single Match and Tag Match, and the U.S. Heavyweight,
Cruiserweight and Tag Team title runs of Championship. In each, a good run shows:

- every field of every wrestler, and the seed, the same at every match frame;
- the game's calls to its music library, and the answers it got, the same, at the same player frames;
- every synthesizer call the same, and the sound alike to 1.000 throughout.

### How it works

#### Why the two runs stay the same

1. The N64 game has an *idle thread* ([func_800004B8][f-04b8]): a part of the program that runs only when nothing
   else needs the processor. It calls the random number generator (`guRandom`) in an endless loop.
2. So the random seed (`xseed`) moves on by however much idle time each frame leaves. No two machines share that.
3. The script turns that one call, at address 0x80000560, into a *no-op* (an instruction that does nothing).
4. On PC there is no idle thread. The port stands in for it by drawing one random number at each frame hand-off
   (`g_idle_randoms` in `src/game_sdk.c`). `--no-idle-randoms` makes that zero.
5. Both sides then draw a random number only where the game asks for one: the same numbers in the same order. A
   difference means the port's code does something the original does not, which is what the comparison looks for.
6. The controller presses come from the same pad file. The port's `--record-pads` writes every pad read (a `TDPADS02`
   file, `src/dev/dev_pads.c`). The script writes controller 1's buttons and stick into the game's pad buffer
   `D_80048320` (the four controllers' latest reads) right after the game reads the controllers. That is at
   0x80003F08, inside [func_80003E78][f-3e78], before the game works out which buttons were pressed.

#### What the match script does in the original

`td_lockstep.js` starts the developer match the way the port does, and writes down every frame of it:

1. The first time the boot loop runs overlay 1, the menus ([func_8000082C][f-082c]), the script changes overlay 1's
   first instruction, at 0x80090000, into a jump to [func_8002B750][f-b750]. That builds the wrestlers' name table,
   as the menus would, and returns. The boot loop then goes on to overlay 2, the match, as in the port.
2. Before overlay 2 runs, the script writes the same settings as the port's developer match (`write_settings` in
   `src/dev/dev_match.c`), at the same addresses.
3. At every frame hand-off of the match ([func_80002BC0][f-2bc0]), it adds to `lockstep.bin`: the hand-off count, the
   match frame (`D_800E2FAC`), the seed (`xseed`) and the four wrestler records (0x3B0 bytes each, in the N64's byte
   order).
4. For each match frame to capture, it writes the frame's display lists to `dl_NNNNN.gbi`. It follows their calls and
   branches as the N64's graphics chip would. Two frames later it saves the picture GLideN64 copied back, to
   `fb_NNNNN.png` (480x240).
5. 60 frame hand-offs after the match reaches its end (phase 4), it writes `done.txt` and pauses the emulator.
   Progress and errors go to `lockstep_log.txt`.

`td_route.js` does the same for a run from the boot:

1. It makes the same no-op of the idle thread's random call.
2. It writes controller 1's presses from the pad file after every read, from the boot's first frame.
3. While overlay 2 is loaded, it adds each frame hand-off to `route.bin`, in the same form as `lockstep.bin`.
4. At hand-off `last`, it closes its files and writes `route_done.txt`. It does not pause the emulator: the sound
   script, run with it, does that. Progress and errors go to `route_log.txt`.

#### How the records are compared

1. The port's wrestler log and the script's file both start at the match's first frame hand-off. The port's may start
   earlier; `records` skips ahead to the same match frame.
2. A wrestler record is laid out a little differently on the two machines. The record's profile pointer (a memory
   address, which differs anyway) is left out. Every field after it sits 8 bytes nearer the start on the N64 than on
   PC.
3. `records` gets each field's name, place and size from the port's debug information. It reads the N64's values in
   the N64's byte order and the port's in the PC's, then compares them field by field.

## 2. Checking the game's data

All commands run from the `turnbuckle-dive` folder, with your ROM as `../source/baserom.z64`.

1. Run the two loader tests:

   ```
   ctest --preset debug -R rom_loader
   ```

2. Load one resource with the game's loader. It prints the resource's size, where it is in the ROM, and its first 16
   bytes. Write the id in hex with `0x`, or in decimal:

   ```
   ./build/debug/turnbuckle-dive --res 0x3
   ```

3. Read every resource with the Python tool. It prints the number of resources, the digest, and whether that digest
   is the same as the test's (`RES_DIGEST`):

   ```
   python3 tools/res_digest.py ../source/baserom.z64
   ```

4. When the test's digest does not match, write a *manifest* (one line per resource) and let the test name the first
   resources that differ:

   ```
   python3 tools/res_digest.py ../source/baserom.z64 --manifest build/debug/manifest.txt
   TD_MANIFEST=build/debug/manifest.txt ./build/debug/rom_loader
   ```

### The ROM loader test

The test `rom_loader` (`tests/rom_loader/main.c`) is built only when the build has game code.

1. It loads all 7657 resources with the game's own functions. It checks that each load reached the port
   (`port_res_loaded`).
2. It computes one SHA-1 over all of them, in id order. For each resource it takes the 16-byte description the loader
   writes (start, end, size, packed length), then the resource's bytes as the loader leaves them. That means unpacked,
   and after the port has turned some resources into the PC's byte order ([Resources in the PC's byte order](how-the-port-runs-the-game.md#resources-in-the-pcs-byte-order)).
3. It compares that SHA-1 with the known one, `RES_DIGEST` in the test. The digest is a fingerprint, like the ROM's
   SHA-1 in `src/rom.h`: the repository holds no game data.
4. It makes copies of the ROM in the `.v64` and `.n64` byte orders. Each must give the same digest once the ROM check
   has turned it back into `.z64` order.
5. It makes a copy with one byte of resource 1 changed. The ROM check must refuse it. The test prints that copy's SHA-1
   and the supported one, as the program does when it refuses a ROM.

The copies stay in memory: the test writes no ROM data to disk.

A second test, `rom_loader_detects_change`, runs `rom_loader --flip 0x123`. It changes one byte of resource 0x123
after it is loaded. It passes only if the program reports that the digest does not match. This shows that the
comparison really looks at the resources.

Both tests find the ROM the way the program does: the file named by `$TD_ROM`, else `baserom.z64` in the current
folder, else `baserom.z64` in the decompilation's folder. With no ROM, the test exits with code 77, and CTest lists
both as skipped. The exit codes are 0 passed, 1 failed, 2 wrong arguments, 77 skipped.

### A second reader of the resources

`tools/res_digest.py` reads every resource of your ROM without any of the game's code. It is written in Python from
the format: the resource table, the LZSS packing, and the port's byte-order conversion (it mirrors
`src/res_convert.c`). When its digest and the test's agree, the game's loader, compiled for the PC, reads every
resource exactly as the script does.

With `--manifest FILE` it also writes a *manifest*: a text file with one line per resource. Each line has the id, the
ROM start, the ROM end, 1 if packed else 0, the size, and the SHA-1 of the resource's bytes. The id, addresses and size
are in hex. When the test's digest does not match and `$TD_MANIFEST` names a manifest, the test prints the first
resources that differ from it.

A manifest lists hashes of game data. Keep it in the build folder, which git ignores, and never commit it.

When a change alters what the loader leaves in memory (for example, turning another kind of resource into the PC's
byte order), make the same change in `tools/res_digest.py`. Then put the digest both compute into `RES_DIGEST` in
`tests/rom_loader/main.c`.

## 3. Debugging the match

The `asan` preset is a build with AddressSanitizer and UndefinedBehaviorSanitizer: checkers that stop the program at a
bad memory access or an undefined C operation.

VS Code, Run and Debug, has these entries. All of them run the program in its build folder, so they use that folder's
settings file and keys. All of them load `tools/gdb/wrestler.py`.

| Entry | What it does |
|---|---|
| Debug Turnbuckle Dive: dev match | The match in its window, under the debugger (`--dev-match --no-watchdog`). |
| Debug Turnbuckle Dive: dev match (asan preset) | The same in the `asan` preset's build (choose that preset in CMake Tools first). The sanitizers stop the program at the bad line, several frames down the call stack, under the C library's and the sanitizers' own frames. |
| Debug Turnbuckle Dive: dev match, choose the wrestlers | Asks for the wrestlers (`--wrestlers`, `0x905,0x20A` at first), whose moves each takes (`--moves-from`, `0x001,0` at first: the truck driver with Sting's moves), and whether you play the first one on controller 1 or the CPU plays both. Then it starts the match in the window under the debugger. Run Without Debugging (Ctrl+F5) starts the same without the debugger. |
| Debug Turnbuckle Dive: dev boot | `--dev-boot 216000` under the debugger: the game's boot and its menus, so any mode and wrestlers can be chosen and played ([the developer boot](boot-and-menus.md#1-the-developer-boot)). 216000 frames are two hours of the game's time; the program then ends. |

VS Code fills each question with what was typed last time, not the value in the table. So Enter repeats the last
match. To change it, clear the box and type the new ids. A wrong id ends the program before the window opens, with a
message in the Terminal panel.

Useful things to type in the Watch panel:

| Watch | Shows |
|---|---|
| `D_800F9D10[0]` | Wrestler 0 as one line (state name, health, position, who holds it), with its fields below |
| `(enum TdWrState)D_800F9D10[1].state` | Wrestler 1's state by name (`src/dev/wr_states.h`) |
| `(enum TdMatchPhase)D_800EB465` | The match phase by name |
| `(int)D_800EB465` | The match phase as a number |
| `D_800E2FAC` | The match's frame count |
| `D_800F9D10[0].flags & WR_FLAG_LEGAL` | A game macro; works in a Debug build, while stopped in a game file |

- `D_800F9D10` holds the four wrestler records, 0x3B0 bytes each (`source/include/wrestler.h`).
- A breakpoint with a condition, such as `D_800F9D10[1].health < 100`, stops where that first happens.
- In gdb in a terminal, from the `turnbuckle-dive` folder, `source tools/gdb/wrestler.py` gives the same one-line
  records.

## 4. Stepping through the game's code

### Before you start

1. Set up VS Code as [../../README.md](../../README.md) says, under "Debugging in an editor". Open the
   `turnbuckle-dive` folder, and install the C/C++ and CMake Tools extensions it suggests.
2. The first time you start a launch entry, CMake Tools asks for a configure preset. Pick Debug.
3. The game's C is in the decompilation's folder, beside `turnbuckle-dive`: `../source/src/<segment>/<name>.c`. Each
   game function has a file of its own, named after the function.

### Your first breakpoint, in VS Code

1. Choose File, Open File. Open `../source/src/main/decompressLzss.c`, the game's decompressor (it unpacks the
   resources the ROM keeps packed).
2. Find the line `size = READ_BE32(arg0);`, near the top of the function.
3. Click just left of that line's number. A red dot appears: that is the *breakpoint*, where the program will pause.
   (F9 does the same for the line the cursor is on.)
4. Open the Run and Debug view: the play-button-with-a-bug icon on the left, or Ctrl+Shift+D.
5. In the list at the top of that view, choose "Debug Turnbuckle Dive: one resource". Press F5.
6. VS Code builds the program, then asks "Resource to load". Keep `0x3` and press Enter. Resource 3 is packed in the
   ROM, so the game must unpack it.
7. The program checks your ROM and calls the game's loader for resource 3. It pauses on your red-dot line, which is
   now highlighted. That line has not run yet.
8. Press F10 to run that one line. In the Variables view, under Locals, `size` now holds the number of bytes the
   function is about to unpack. VS Code also shows values next to the code while paused.
9. Look at the Call Stack view. It lists the calls that led here, newest first: `decompressLzss`, `func_80003684`,
   `res_load`, `run_game_loader`, `main`.
10. Click `func_80003684` in the Call Stack. Its Locals show `id`, the resource being loaded (3). Expand `res` to see
    the resource's description: `start`, `end`, `size` and `packed`.
11. Click `decompressLzss` again, and press F10 a few more times to watch `pos` grow as bytes are made. Hover over any
    variable in the code to see its value.
12. Press F5 to let the program run on. It prints `Loaded: resource 0x0003 (3), ...` with the resource's size and first
    16 bytes, then ends.

To see a function from its first line, put the breakpoint on the line that calls it, then press F11 when the program
pauses there. For example, in `../source/src/main/func_80003684.c`, the line `decompressLzss(b, buf);`. Shift+F11 runs
to the end of the current function and pauses in the one that called it. Shift+F5 stops the program.

### The same in a terminal, with gdb

1. From the `turnbuckle-dive` folder, start the program under gdb. This stops where `decompressLzss` starts, runs two
   lines (past the one that sets `size`), prints `size`, and prints the calls that led there:

   ```
   gdb -ex 'break decompressLzss' -ex run -ex 'next 2' -ex 'print size' -ex backtrace \
       --args ./build/debug/turnbuckle-dive --res 0x3
   ```

2. gdb now waits at its `(gdb)` prompt. Type these to look at the loader's variables:

   ```
   frame 1
   print id
   print res
   ```

   `frame 1` moves to the function one step up the call list, `func_80003684`.
3. Use these commands to go on:

   | Command | What it does |
   | :-- | :-- |
   | `next` | Runs one line. |
   | `step` | Goes into the call on this line. |
   | `finish` | Runs to the end of this function. |
   | `info locals` | Prints every local variable. |
   | `continue` | Runs on to the next breakpoint. |
   | `quit` | Ends gdb and the program. |

A breakpoint can name any game function: `break initializeAssetSizeTable`, or a numbered one such as
`break func_80003684`. In a terminal, `source tools/gdb/wrestler.py` makes gdb show each wrestler record on one line.

### The launch entries

All the entries start the program under gdb and load `tools/gdb/wrestler.py`. They are in `.vscode/launch.json`.

| Entry | What it starts | Does `decompressLzss` run? |
| :-- | :-- | :-- |
| Debug Turnbuckle Dive | The player's game, with no options. | Only on the first start, while writing `revenge.o2r`. |
| Debug Turnbuckle Dive: one resource | `--res ID`: asks for an id (1 to 7657, or 0x1 to 0x1DE9) and loads that resource. | Yes, if the resource is packed. |
| Debug Turnbuckle Dive: dev match | `--dev-match --no-watchdog`: [the developer match](the-match.md). | Yes. |
| Debug Turnbuckle Dive: dev match, choose the wrestlers | The same, after asking for `--wrestlers`, `--moves-from` and `--players`. | Yes. |
| Debug Turnbuckle Dive: dev boot | `--dev-boot 216000`: [the developer boot](boot-and-menus.md#1-the-developer-boot), for two hours of game frames. | Yes. |
| Debug Turnbuckle Dive: dev match (asan preset) | The developer match from a build made with the `asan` preset. A memory error stops it in the debugger. | Yes. |
| Debug hello window | The `hello` program. | No. |
| Debug asset viewer | The `viewer` program ([../VIEWER.md](../VIEWER.md)), which reads the ROM. | Yes, for each packed resource it loads. |

### How it works

#### Why a game function can be paused at all

The port is a native port: the game's own C, compiled for the PC, not an emulator. The Debug preset compiles that C
with no optimisation and full debug information. So the debugger knows every line and every variable of the game's
files, as it does for the port's own.

#### Function and variable names

A game function's name is its address in the N64's memory: `func_80003684` starts at 0x80003684. Functions that have
been understood have readable names, such as `decompressLzss`. A name ending in `_ovl2` is in overlay 2, the match.
Variables are named the same way, `D_` and their address.

#### Which runs reach the decompressor

- The player's game runs from the archive `revenge.o2r`. There the loader takes every resource from the archive's
  files, already unpacked, so `decompressLzss` never runs ([the archive](how-the-port-runs-the-game.md#5-the-games-data-and-the-archive)).
- On the very first start, the archive does not exist yet. The port writes it, unpacking each packed resource with
  `decompressLzss`. Then the Call Stack shows `archive_write` instead of the loader.
- `--res`, `--dev-boot` and `--dev-match` read the ROM itself, so the loader unpacks with `decompressLzss`.

#### Why the match entries add `--no-watchdog`

The developer match has a *watchdog*: a helper that stops the program when no frame arrives for 3 seconds. A program
paused at a breakpoint would trip it. `--no-watchdog` turns it off.

## The game's functions on this page

The functions the comparisons and the walk-through rely on are explained where they belong: the idle thread
`func_800004B8` and the match loop on [The match](the-match.md); `func_8000082C` on
[The boot and the menus](boot-and-menus.md); the name table `func_8002B750` on
[Moves and characters](moves-and-characters.md); the frame hand-off `func_80002BC0` on [Drawing](drawing.md); the
controller read `func_80003E78` on [Controllers](controllers.md); the resource loader `func_80003684` on
[How the port runs the game](how-the-port-runs-the-game.md).

### decompressLzss: unpacks one packed resource (address 0x800037F4)

Unpacks LZSS data. LZSS saves room by pointing back at bytes it has already made instead of storing them again.

```
decompressLzss(arg0, arg1):        arg0: the packed bytes; arg1: where the unpacked bytes go
    size = the first 4 bytes of arg0, most significant first: how many bytes to make
    src = arg0 + 4                  (the packed stream)
    fill the first 0x1000 bytes of arg1 (or "size", if smaller) with zeros
    pos = 0                         (how many bytes are made so far)
    while pos < size:
        take the next bit of "flags"; after 8 bits, read a new flag byte from src
        if the bit is 1:
            copy one byte from src to arg1[pos]; pos += 1       (a literal byte)
        else:
            read two bytes b0 and b1 from src
            length = (b1 & 0xF) + 3                             (3 to 18 bytes)
            off = a place 1 to 4096 bytes back, worked out from b0 and the top 4 bits of b1
            copy "length" bytes, one at a time, from arg1[pos + off] to arg1[pos]
                (a place before the start of arg1 gives zeros)
            pos += length
```

File: `source/src/main/decompressLzss.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `tools/n64_compare.py` | Compares the records (`records`) and the captured frames (`frames`). |
| `tools/wr_log.py` | Shows a wrestler log, or compares two logs of the port. |
| `src/dev/dev_records.c`, `.h` | Writes the wrestler log (`--wr-log`). |
| `src/dev/dev_match.c` | The developer match, and the settings it writes (`write_settings`). |
| `src/dev/dev_boot.c` | The developer boot, and its `--wr-log` while the match is loaded. |
| `src/dev/dev_pads.c` | Pad files (`--record-pads`, `--replay-pads`) and pad scripts. |
| `src/dev/inspector.cpp` | Captures display lists and pictures (`--capture-match-frames`). |
| `src/game_sdk.c` | The port's stand-in for the idle thread's random numbers (`g_idle_randoms`). |
| `src/audio/sound_replay.c` | `--sound-lockstep`. |
| `td_lockstep.js`, `td_route.js`, `td_sound.js` | The Project64 scripts, outside both repositories, in the decompilation's `notes/gameplay_route/work/reference/out/pj64/Scripts/`. |
| `.vscode/launch.json` | The launch entries and the questions they ask. |
| `.vscode/settings.json` | Shows variable values next to the code while paused. |
| `tools/gdb/wrestler.py` | Shows a wrestler record on one line in gdb. |
| `src/main.c` | `run_game_loader`: the `--res` option. |
| `src/resources.c` | `res_init`, `res_load`: call the game's loader. |
| `source/src/main/decompressLzss.c` | The game's decompressor. |
| `source/src/main/func_80003684.c` | The game's loader. |

[f-04b8]: the-match.md#func_800004b8-the-idle-thread-address-0x800004b8
[f-082c]: boot-and-menus.md#func_8000082c-runs-the-loaded-overlay-address-0x8000082c
[f-2bc0]: drawing.md#func_80002bc0-hands-over-a-frame-to-draw-address-0x80002bc0
[f-3e78]: controllers.md#func_80003e78-reads-the-controllers-address-0x80003e78
[f-b750]: moves-and-characters.md#func_8002b750-makes-the-costume-memory-address-0x8002b750
