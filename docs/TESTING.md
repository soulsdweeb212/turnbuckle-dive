# Testing in early development

Turnbuckle Dive does not run the game yet. Until it does, testing it means building it, running its tests, and running
its three programs to see what they print and draw. This page says where to run each command, what each test and check
does, what the programs should show, and what happens inside a program from its start to its end.

It is written for a Linux or WSL build that includes the game's code: the decompilation, on its branch
`port-groundwork`, in the folder `source` next to this repository's folder, with your ROM in it as `baserom.z64`. The
README's "Building" section explains that setup and the first build, which makes the build folder `build/debug`.

## Where each command runs

The commands on this page run in one of two folders:

- **This repository's folder** (`turnbuckle-dive`): building, and running the tests with `ctest`.
  `cmake --build --preset debug` and `ctest --preset debug` read their settings, the presets, from `CMakePresets.json`
  in the folder they are typed in, and that file is in this one.
- **The build folder** of the `debug` preset, `build/debug` in this repository's folder (each preset has its own, such
  as `build/asan`): running the programs. The build puts `turnbuckle-dive`, `hello` and `viewer` there. In the
  repository's folder, `hello` and `viewer` are the folders of those two programs' source code.

From this repository's folder, `cd build/debug` goes into the build folder, and from there `cd ../..` comes back. The
terminal stays in a folder until the next `cd`. Its prompt, the text before where you type, ends with that folder, for
example `turnbuckle-dive/build/debug$`.

hello, the viewer and turnbuckle-dive keep their files beside themselves, in the build folder, wherever they are started
from: their log (`logs/`), their settings (`hello.cfg.json`, `viewer.cfg.json`, `viewer-check.cfg.json` for the viewer's
check, `turnbuckle-dive.cfg.json`, which holds the key mapping) and, once a window has been open for a few seconds,
`imgui.ini`. The `SHIP_HOME` environment variable names another folder for them. The viewer's check reads its reference,
`viewer_ref.json`, from the folder it is started from, so it is started in `build/debug`.

## Running all the tests

From this repository's folder:

```
cmake --build --preset debug
ctest --preset debug
```

The first command builds what has changed since the last build. The second runs the tests with CTest, CMake's tool for
running tests. Two words in the table: a SHA-1 is a fingerprint worked out from bytes, the same for the same bytes and
different after any change; a digest is such a fingerprint taken over many pieces of data at once.

| Test | What it checks |
|---|---|
| `sha1` | The port's SHA-1 code, with which it recognises the supported ROM, gives the published SHA-1s of sample inputs. |
| `move_set` | The edited move profiles the Profile Move Editor makes ([Moves and characters](game-code/moves-and-characters.md), "The Profile Move Editor"), with made-up profiles in place of the ROM's and through `port_res_loaded`, as the game's loader calls it: with no change the tables load as they are; a move comes with its reversals and their animations, also from another entry of its kind (a front grapple from any front grapple with reversals, a weak A front grapple only from a weak A one, a special only from the same special, and never between entries whose animations differ in number), or from another entry of the profile it starts from; its holds go into hold entries the profile does not need, and two moves that share a hold share one copy; putting moves back gives back the tables as they were; what cannot be given is refused and changes nothing (a combo's strong B grapple, a manager's move, an empty entry, an entry that comes with another one's move, a hold, a move whose hold finds no free entry, a move of another kind of entry); a profile read from a file leaves out what cannot be given; switched off, the game gets the game's tables and the Move Viewer's own loads still the edited ones; a manager's profile loads as 0x1C7 at first (a wrestler's values) and is offered to Extra Characters only once it is changed and on, takes no move with none to start from, loads as another wrestler's (values, table and list) with its moves, refuses a manager's to start from, and takes no move into a strong B grapple when it starts from a combo profile; and with nothing to read, no move can be given. |
| `slots` | The handle table (`src/slots.c`, [How the port runs the game](game-code/how-the-port-runs-the-game.md) explains it), which stands in for an address where a game record has only 4 bytes for one: `NULL` is handle 0, an address gets the same handle each time and two addresses get two handles, also after the table has grown, and four threads that add handles while a fifth reads others all get the same, right answers. |
| `slots_never_issued` | The same program reads a handle the table never gave out. This test passes when the program stops and says so. |
| `slots_out_of_range` | The same program reads handle 0x80123456, an N64 address where a handle should be, far beyond the end of the table. This test passes when the program stops and says the handle was never given out, instead of reading outside the table. |
| `slots_full` | The same program fills the table, all 2^20 handles, and asks for one more. This test passes when the program stops and says the table is full. |
| `pad_ports` | How the game pads get controller ports ([Controllers](game-code/controllers.md), "Playing the match"), with pads that SDL makes up in memory: the first pad plays controller 1 and the second controller 2; a pad taken out leaves the others where they are; pads plugged in later fill the free controllers; a fifth stays on controller 1; only a pad that can rumble gives its controller a Rumble Pak. |
| `screen_copy` | How a frame's display list is read for the monitors ([Drawing](game-code/drawing.md), "The monitors"), with small lists made by the test: the framebuffer a frame is drawn into, and a texture loaded from inside a framebuffer, also in a list the frame calls; a texture just past a framebuffer's end, or in other memory, is no such load. |
| `opengl_check` | How the program finds out whether OpenGL can draw the game (`src/opengl_check.h`), which decides on Windows whether it draws with DirectX 11 instead: the versions OpenGL gives itself, from 3.0 up, are enough and older ones are not; a screen without OpenGL and, on Windows, an OpenGL library that is not there each give a reason, and nothing is left open. It needs no screen. `./build/debug/test_opengl_check --here` says whether OpenGL can draw on this computer. |
| `graphics_settings` | The graphics settings' values in the settings file ([Drawing](game-code/drawing.md), "The graphics settings"): a value out of range becomes the nearest one the menu can choose, good ones stay, and a setting the file does not have is not added; and the port's names for the settings are LibUltraShip's. It needs no screen. |
| `move_info` | The file of move names and notes of the Move Viewer and the Profile Move Editor, `td-move-info.json` ([Moves and characters](game-code/moves-and-characters.md), "The Move Viewer", "Names"), in a folder of the test's own: no file gives no names, the first name writes the file, a file changed by hand is read whole and its other keys are kept when the viewer writes, a move whose key is spelled another way is written back under the viewer's spelling, a move left with nothing is taken out, a broken file gives no names and is never written over, and a name given counts as a change, so that the other window takes its copy again. It needs no screen. |
| `extra_file` | The file of the Extra Characters window and the Profile Move Editor, `td-extra-characters.json` ([Moves and characters](game-code/moves-and-characters.md), "Extra Characters"), in a folder of the test's own: an old `td-alt-wrestler.json` alone becomes it, its sections as they were; writing one section keeps the other, and writing one as null takes it out; a broken file gives no sections and says why, and writing a section then starts the file anew. |
| `frame_blend` | The pictures between two of the game's frames at 60 a second ([Drawing](game-code/drawing.md), "60 pictures a second"), with frames the test makes up: a thing halfway between its places, turned halfway the shorter way and sized halfway; the parts of a turning body, and what hangs from them, staying on it; things that jump, turn about or take another pose, and new ones, drawn as the frame has them; no blending over a camera cut; and when the window rests at 30. It needs no screen. |
| `rom_missing` | `turnbuckle-dive`, given a ROM path that does not exist, starts and says "file not found". |
| `rom_loader` | The game's own loader loads all 7657 resources of your ROM (its textures, models, animations and the rest of the game's data), and their digest is the one the test knows ([Testing and debugging](game-code/testing-and-debugging.md) explains it). |
| `rom_loader_detects_change` | The same with one byte of one resource changed after loading. This test passes when `rom_loader` reports that the digest does not match. |
| `dev_match` | The developer match ([The match](game-code/the-match.md), "The developer match") plays a whole CPU-against-CPU match without a window, writing the wrestler log, and checks the G6 gate: the match ends (phase 4) and never goes past its end, within 20000 frames, its first loads are resources 0x126 to 0x12A in order, and no frame takes 3 seconds; and the memory check: the heap must not grow after the match's first minute ([The match](game-code/the-match.md), "The memory check"). |
| `dev_match_again` | The same match again, into a second log. |
| `dev_match_other_seed` | The same with the random seed started elsewhere, a different match, into a third log. |
| `dev_match_repeatable` | `tools/wr_log.py` compares the first two logs, every wrestler at every frame: they must be the same. |
| `dev_match_detects_change` | The same comparison of the first log with the other seed's. This test passes when the tool reports where they differ, which shows that the comparison sees a different match. |
| `dev_boot_menu` | The game from its boot loop, as the N64 starts it, to the main menu: a pad script presses Start on the title screen, the Rumble Pak notice and the main menu, and the boot runs 1100 frames without a window ([The boot and the menus](game-code/boot-and-menus.md), "The developer boot"). |
| `dev_match_pads_record` | Sting played by the pad bot (seed 7), every pad read saved to a pad file, and the wrestler log written ([Controllers](game-code/controllers.md), "Playing the match"). |
| `dev_match_pads_replay` | The same match from the pad file, into a second log. |
| `dev_match_pads_replay_same` | The two logs must be the same, frame for frame. |
| `dev_match_two_matches` | Two matches one after the other, each with its log. |
| `dev_match_two_matches_same` | The second match's log must equal the first's, from its second entry on. |
| `dev_match_pause_restart` | A pad script pauses the match and chooses the pause menu's restart: the match must start again and end. |
| `dev_match_pinfall` | The pad bot (seed 4), no time limit: the match must end with a wrestler pinned. |
| `dev_match_royal` | A battle royal of four wrestlers, each on their own, all played by the CPU, with a 10-minute limit (`--battle-royal --time-limit 10`), with the same checks as `dev_match`, into a log. |
| `dev_match_royal_again` | The same battle royal again, into a second log. |
| `dev_match_royal_repeatable` | The two battle royal logs must be the same, every wrestler at every frame. |
| `dev_match_detects_leak` | A match that allocates 64 bytes at every frame and never frees them (`--leak-per-frame 64`). This test passes when the memory check fails the match, which shows that the check catches a leak. |
| `game_vars` | Every game file of the developer program links with the game's variables, and the variables start as on the N64: each value in the PC's byte order equals the ROM's, each address table holds what its N64 addresses name, and each handler table entry is the function the N64 calls. |
| `game_vars_detects_change` | The same with one value left in the N64's byte order. This test passes when the check reports it. |
| `game_calls` | The call check ("The call check" below): no call in the game files this build compiles would crash or pass a wrong value on a 64-bit PC, Linux or Windows. Needs clang; Linux only; no ROM needed. |
| `game_calls_detects_crash` | The call check on `tests/calls`, a small stand-in for the decompilation with one call that crashes on 64-bit Windows: the 0 for a pointer that crashed the Windows build. This test passes when the check rates that call a crash. |
| `gdb_knows_game_macros` | gdb, reading `turnbuckle-dive`, prints the game's macro `WR_FLAG_LEGAL`: the debug information holds the game's macros. Only in a Debug build, with gdb installed. |
| `gdb_prints_wrestlers` | gdb, with `tools/gdb/wrestler.py`, prints a wrestler record as one readable line, and a state by its name. Same conditions. |
| `sanitizer_catches_overflow` | Only in the asan preset: a program reads one byte past the wrestler records, and passes when AddressSanitizer reports it with the program's file and line. |
| `byte_order_match` | Only in the order preset: plays the developer match under the byte-order check (below, "The byte-order check") and passes when no read of the game's code gives another value than the N64's. It takes about a minute. |
| `game_trace_intro` | Only in the trace preset: boots the game for 1600 frames under the game trace (below, "The game trace") and passes when the trace saw `buildPlayerBodyParts`, which builds a character's look, run first at frame 0 (the boot gives the four player slots Sting's) and last at frame 1545 (Jackreen, the intro's first character). |
| `viewer_reference` | `tools/viewer_ref.py` works out from your ROM, without the game's code, what the asset viewer must build and draw, and writes it to `build/debug/viewer_ref.json`: the reference. |
| `viewer_check` | The asset viewer builds its three subjects (a wrestler's head from its three parts, an effect sprite and a 2D picture) with the game's code and compares them with the reference: first the vertices and triangles of each of the head's parts, and the camera placed over them, then every pixel of each picture. Between the head's two sides Fast3D draws at another resolution, as when someone stretches the window. Last, the picture's palette is changed in memory, and the picture must be drawn in the new colours. Its window opens, draws and closes by itself. |
| `archive_check` | The port writes the game's archive from your ROM, opens it again, and the game's own loader loads all 7657 resources twice, once from the ROM and once from the archive: the two runs must give the same descriptors and the same bytes. The ROM image built from the archive must also equal the ROM wherever it holds ROM bytes ([How the port runs the game](game-code/how-the-port-runs-the-game.md), "The game's archive"). The test deletes the archive at its end. |
| `archive_check_detects_change` | The same with one byte of one resource changed after it is loaded from the archive. This test passes when `archive_check` reports that the two runs differ. |
| `archive_check_guard` | A read inside a packed resource of the archive's ROM image. This test passes when the program stops and says that the archive keeps that data as files. |
| `first_launch` | The player's launch, run three times with an empty folder of its own, each time booting the game for 300 frames without a window: the first launch must find the ROM, write the game's archive into the folder and boot from it; the second must boot from the archive without writing; after the archive is cut in half, the next launch must write it again. The test deletes the folder at its end. It runs on Linux only, where the folder can be given to the program in `SHIP_HOME` ([How the port runs the game](game-code/how-the-port-runs-the-game.md), "The game's archive"). |

Near the end, CTest prints how many passed, `100% tests passed, 0 tests failed out of 48` (49 in the asan, order and trace presets), and
then the time the tests took. The tests from `rom_loader` on, but for the two gdb tests and the two call checks, need your ROM. When they find none, CTest marks them `***Skipped` instead of `Passed`, still
counts them in that line, and names them at the very end, under `The following tests did not run:`.

hello's check is not one of these tests: it is run by hand, below.

## How a check decides

hello and the viewer each have a check, `--check`, in which the program judges its own picture, so nobody has to look
at the window. The program draws its picture, reads the finished picture back from the framebuffer, the image the
picture is drawn into, and compares it with what it must be. hello compares it with the shapes and colours of its own
test picture. The viewer compares it, pixel by pixel, with the reference; before it draws the head, it also compares
the vertices and the triangles that the game's functions built for each of its parts, and the camera it placed over
them, with the reference's.

A program prints its text in the terminal it was started from; its window shows only the picture. LibUltraShip prints
its log lines there too, each starting with the date and time in brackets, and keeps them in `logs/`. The check's own
lines start with `check:`. Some say what it read or counted, and each comparison ends with a line that starts
`check: PASS`, or `check: FAIL` and what is wrong.

When a program ends, it hands back a number, its exit code. CTest, and CI, the build and test that GitHub runs after
every push ([CI.md](CI.md)), go by it:

| Exit code | Meaning |
|---|---|
| 0 | every comparison passed |
| 2 | a comparison failed, or the check could not be finished: for example, the viewer found no reference, or the window was closed before the check was done |
| 1 | the program could not start: an option it does not know, a log or `f3d.o2r` it could not open, no screen to open its window on or no OpenGL 3.0 or newer to draw in it with, or, for the viewer, a ROM it cannot use, such as one that is not the supported one |
| 77 | only the viewer's check: it found no ROM; CTest lists the test as skipped |

## The checks by hand

Run `ctest` first, as above: its test `viewer_reference` writes the reference, `viewer_ref.json`, into `build/debug`,
where the viewer's check reads it. Then, from this repository's folder:

```
cd build/debug
./hello --check --frames 30
echo $?
./viewer --check --reference viewer_ref.json
echo $?
```

`echo $?` prints the exit code of the command before it. A frame is one whole picture, and the programs draw 60 a
second. hello makes its check after its third frame and goes on drawing until its window is closed; `--frames 30` ends
it after 30 frames, as CI runs it. The viewer's check closes its window by itself once it has compared all its
subjects. Meanwhile the window shows each picture it compares for a moment: the head from in front of one side, then
from behind the other side, then the sprite and the picture.

## Looking at it yourself

From this repository's folder (leave out the `cd` if you are still in `build/debug` from the checks above):

```
cd build/debug
./turnbuckle-dive
./hello
./viewer
./viewer --sprite
./viewer --picture
```

`turnbuckle-dive` prints what it found in your ROM and whether it is the supported one, then starts the game in its
window ([How the port runs the game](game-code/how-the-port-runs-the-game.md), "The game's archive", says where its data comes from). `./turnbuckle-dive --dev-match` plays a match in the Match Inspector's window: a table of the wrestlers
and a map of the ring, moving live ([The match](game-code/the-match.md), "The developer match"). Each of the other commands opens a window that stays open until you close it.
Closing the window ends the program, and the terminal then takes the next command. You should see:

- `./hello`: its test picture. On a dark background are a shaded triangle, three ring ropes and a square that moves
  across, and above them the shapes and the eight palette squares that its check measures (the comment at the top of
  `hello/main.cpp` describes them all).
- `./viewer`: a wrestler's head, turning half a degree each frame: the face, with white and black face paint, at the
  front, brown hair over the top, the sides and the back, and below them the jaw and the neck. These are the three
  parts the game builds the head from ([VIEWER.md](VIEWER.md) lists them).
- `./viewer --sprite`: an effect sprite, a white puff with soft see-through edges.
- `./viewer --picture`: the game's legal screen, with sharp text.

[VIEWER.md](VIEWER.md) lists the viewer's other commands: other models, sprites and pictures, a fixed angle, and
screenshots.

## Seeing the drawing commands

The game draws by writing lists of N64 drawing commands, called display lists. Fast3D, LibUltraShip's renderer, turns
those commands into OpenGL calls, the standard way for a program to have the GPU (the graphics card) draw. There are
two ways to see them, both in `build/debug` (`cd build/debug` from this repository's folder):

- `./viewer --dump` draws one frame, prints every command of its lists in the order Fast3D runs them, and ends.
  `./turnbuckle-dive --dev-match --dump-frame 600 frame600.txt` does the same for the match: it writes the commands of
  the match's frame 600 to `frame600.txt`, and the match goes on.
- In a viewer window, press F1: a menu bar appears at the top. Open its Debug menu and choose Gfx Debugger, then click
  the Debug button in the Gfx Debugger's window. The frame freezes, and its commands show as a tree. Clicking a
  command draws the frame only up to that command. The Resume Game button, which takes the Debug button's place, lets
  the viewer go on.

## The byte-order check

The N64 keeps the bytes of a number biggest first; a PC keeps them smallest first. Game code that writes a value at
one size and reads the same bytes at another size (one byte of a 4-byte number, or two 2-byte fields read as one
4-byte number) then reads a different value on a PC than on the N64, and the match plays differently. That is how
the Irish whip stopped short of the ropes. The compiler cannot see it when the two sizes are in different files, so
a check watches the game run instead. It is a build of its own, the `order` preset (Linux and GCC only), run from this
repository's folder:

```
cmake --preset order
cmake --build --preset order
cd build/order
./turnbuckle-dive --dev-match --headless --no-watchdog
cd ../..
python3 tools/order_check.py build/order/turnbuckle-dive build/order/order_check.txt
```

`ctest --preset order` runs the tests in that build, among them `byte_order_match`, which does the same for the
default match and fails when the list names a line.

The match takes about a minute instead of a few seconds, because every read and write of the game's code goes
through the check. At the end the program writes `order_check.txt`, and `tools/order_check.py` turns it into names:
each line of game code whose read gave another value than the N64 would have read, how many times, from which frame,
and the lines that wrote those bytes. `no read differs from the N64` means that no read did, in that match. `--seed N`
plays another match, which runs other code; `TD_ORDER_CHECK_OUT=name.txt` before the command names the list's file,
and the tool adds up the lists it is given.

How it works: for every byte the game code writes, the check records the size and place of the value it belongs to,
and the line that wrote it. When game code reads bytes that were written at another size, the check works out the
value the N64 would read there (each value's bytes in the other order) and compares it with the value the PC read.
A copy that keeps the bytes in order (a value read and written again at the same size) is not a finding. Bytes the
port converted from the ROM count as written at the size the port converted them, and bytes nothing has written yet
match any read. The comment at the top of `src/dev/order_check.c` says more. The check sees only the code that the
match runs.

A finding is fixed in the game file, in a `#ifdef TARGET_PC` version of the line that reads the value the N64 reads
(the decompilation's docs/port.md, "Byte order on PC").

## The game trace

The game trace shows which of the game's functions run at each moment of a run: in the intro, in a menu, in a match. It
is for reading the decompilation in the order the game uses it: to find the code behind something on the screen, or the
code that only one part of the game runs. It is a build of its own, the `trace` preset (Linux, GCC or Clang), run from
this repository's folder:

```
cmake --preset trace
cmake --build --preset trace
TD_GAME_TRACE_OUT=build/trace/intro.txt build/trace/turnbuckle-dive --dev-boot 6200 --headless
python3 tools/game_trace.py --out build/trace/intro.md build/trace/intro.txt
```

The third command boots the game for 6200 frames without a window, which plays the intro once, and writes the trace to
`build/trace/intro.txt`; without `TD_GAME_TRACE_OUT` it goes to `game_trace.txt` in the folder the program runs in. Any
run of the program is traced the same way: `--dev-match`, a developer boot with a pad script that goes through the
menus (`--pad-script`), or the game played in its window, whose trace is written when the window is closed (a reset
from the F1 menu starts the program again, and the trace with it). The fourth command writes the report,
`build/trace/intro.md`, a Markdown page.

The report lists the game's functions that ran, by the moment each ran for the first time. A moment is a frame and the
time from the start (30 frames a second), and it groups the functions that first ran within a second of each other.
Each function has one line: its name, its file in the decompilation, what that file says it does, the stretches of
frames in which it ran, and how many times it ran. What the file says is the comment above the function, or for a
Nintendo SDK function its "SDK:" line, or for the function a file is named after the comment at the top of the file;
failing those, the file's note for the PC, marked so. Notes on how the code matches the ROM's bytes, and comments that
explain a type, a variable or a macro, are passed over. A function whose file explains nothing yet says so, and so does
one whose code is still the machine's draft (m2c's), and the top of the report says how many of the functions listed
have no explanation yet: the places where reading the code would teach the most. The report also says when the program
loaded the menus' code and the match's code into the overlay area. The port's own functions that run with the game's
are counted but left out: those of its files that are built like the game's (such as `src/extra_characters.c`) and
the decompilation's helpers in `port.h` (such as `port_be16`). The Move Viewer's work is left out altogether: while
it runs the game's code for a scene of its own the trace notes nothing (`game_trace_pause`), and its own file,
`src/dev/move_viewer_game.c`, is compiled without the call, so a run's trace is the same with its window open as
without it.

`tools/game_trace.py` takes these options before the trace's file:

- `--frames A-B`: only the functions that ran between frames A and B. With `--only-there`, only those that ran then
  and at no other time of the run: `--frames 1500-5900 --only-there` on the trace above lists the functions that only
  the intro runs.
- `--code`: each function's C code, from the decompilation, under its line.
- `--find NAME`: one line about one function instead of the report: its first and last frame, in how many frames it
  ran and how many times.
- `--out FILE`: the report into FILE; without it the report goes to the terminal.
- `--run PROGRAM ARGUMENTS...`: runs the program with its arguments first, the trace going to a temporary file; it
  takes the place of the trace's file.

The program the tool reads the names from is `build/trace/turnbuckle-dive` unless a second file follows the trace's: a
trace holds addresses inside the program that wrote it, so it is read with that program and no other, before the next
build changes it.

How it works: the compiler option `-finstrument-functions`, given to the game's files only, puts a call at the start of
every function of those files, which `src/dev/game_trace.c` provides. For each function the call counts the runs and
the frames it ran in, and keeps the stretches of frames in which it ran: a function that has not run for more than a
second starts a new stretch when it runs again. A frame is one of the game's frame hand-offs. At the end of the
program the trace writes each function's address, counted from where the program is loaded; the tool asks
`addr2line` (GNU binutils) for the name, file and line at each address and reads the explanation from the file. The
trace sees only the code a run reaches, and only on the thread that runs the game's code, which on PC is all of it (the
game's render and audio threads are never started; the game's thread does their part). Calls from any other thread
are counted, and the report says so when there were any.

## The call check

When one function calls another, the two must agree on how each argument travels: in which register or place in
memory, and in how many bytes. The game's code often declares a function a little differently from how the function
is written, for example a number where the function takes an address. On the N64 that does no harm, because numbers
and addresses are both 4 bytes and travel the same way, and the decompilation keeps those declarations because the
N64 code it must match depends on them. On a 64-bit PC an address is 8 bytes, and Linux and Windows each pass
arguments their own way, so the same call can hand the function a broken address or a different number. That is what
crashed the Windows build after about 2,400 frames of a match: two game files passed 0, meaning "no address", as the
fifth argument, a 4-byte number in their declaration. 64-bit Windows passes the fifth argument and the later ones in
8 bytes of memory, of which the caller wrote only 4, so the address's other half kept whatever was there. Linux passes
it in a register, where the 0 arrives whole, so Linux never crashed.

The decompilation's `tools/port_calls.py` finds such calls without running the game. It has clang read every game file
the port compiles, finds the function each call reaches, works out on the N64, on Linux and on 64-bit Windows where
each argument travels and how many of its bytes the caller writes and the function reads, and rates each difference:
a crash, a wrong value, or harmless. The test `game_calls` runs it over the files `td_game_all` compiles and fails on
any call rated a crash or a wrong value, with the file and line of each. It runs on Linux only: the checker's answer
is the same on any machine, and on Windows it would need clang and Python as well. The release workflow runs it before
it builds either file (docs/CI.md, "Releases").

Two of the game's calls pick the function they call from a list of function addresses in the game's data: that is how
a CPU wrestler runs the behaviour it chose. That data comes from the ROM, so the decompilation also keeps the names of
the functions each list holds in `port/call_tables.txt`. Without the ROM (on GitHub, or before the decompilation's
first build) the checker reads that file. With the ROM, it reads the data itself and fails when the file says
otherwise, which happens only after one of those functions is renamed; it then prints the command that writes the
file again (the decompilation's docs/port.md, "Checking the calls between game files").

`game_calls_detects_crash` shows that the check sees the mistake. `tests/calls/decomp` is a small stand-in for the
decompilation, with only what the checker reads (`build.json`, the file of Nintendo SDK functions, the port's choices
in `tools/port_filelist.py` and two C files), in which the call that crashed is left as it was. The test passes when
the checker rates that call a crash.

A finding is fixed in the game file that makes the call: a `#ifdef TARGET_PC` declaration with the types of the
function as it is written, and the N64's own declaration kept for the N64 (the decompilation's docs/port.md,
"Prototypes on PC").

## What happens inside a program, from start to end

This is `viewer --check`, in order. Steps 1 and 2 come before the window opens, in step 3, and step 9 ends the
program. The file named in each step holds its code.

1. **The ROM.** `viewer_open_rom` (`viewer/viewer_rom.c`) finds your ROM, reads it into memory and checks its SHA-1.
   Then `res_init` (`src/resources.c`) starts the game's code on it: the game's loader reads the ROM's table of
   resources.
2. **The reference.** `LoadReference` (`viewer/main.cpp`) reads `viewer_ref.json`: the subjects to draw, the vertices
   and triangles of each of the head's parts as the tool decoded them, the camera the tool placed over them, and the
   colours each pixel may have.
3. **LibUltraShip's parts.** Under WSL, unless you have set `GALLIUM_DRIVER` yourself, the program first sets it to
   `d3d12` when WSL can reach the GPU, so that the GPU draws through Direct3D 12, and prints a line that starts `WSL:`.
   Then `StartLibUltraShip` (`src/context.cpp`) creates a `Ship::Context` and adds LibUltraShip's parts to it in a
   fixed order. Among them:
   - the log and the settings;
   - the resource manager, which opens `f3d.o2r`, LibUltraShip's shaders (the small programs the GPU runs to draw);
   - the window (`Fast::Fast3dWindow`), the controllers and the sound;
   - the `UltraBridge`, which lets plain C calls such as `WindowIsRunning()` find the window.

   The window appears at `window->Init()`: SDL3, the library LibUltraShip uses for windows, input and sound, creates
   it with an OpenGL context, through which the program hands the GPU its drawing. Before it adds the window,
   `StartLibUltraShip` has SDL start its video and, on Linux, load OpenGL (on Windows it tries OpenGL in a window that
   is never shown, and has LibUltraShip draw with DirectX 11 if it cannot draw); after `window->Init()` it asks SDL and
   OpenGL whether the window, its OpenGL context and an OpenGL of version 3.0 or newer are there. When one of them is
   missing, the program says which and ends with exit code 1.
4. **The picture's shape.** `ShowGamePicture` (`src/context.cpp`) sets up the game's 480x240 picture, shown at 4:3, at
   60 frames a second. For a check, Fast3D draws it at twice the window's resolution into a framebuffer of its own, an
   image apart from the window, which can be read back.
5. **The game's data and drawing commands.** For each of the head's parts, `viewer_head_load` (`viewer/viewer_game.c`)
   takes memory from `allocateHeap`, the port's stand-in for the game's heap (`src/game_heap.c`), has the game's loader
   put the part's mesh in it (the part's shape: its corner points, called vertices, and the triangles between them),
   and fills in the game's display record for it (`Nw2TextureDisplayObj`). Then the game's own functions do the work:
   - `func_8000486C` writes the vertices;
   - `buildVertexDisplayList` writes the triangle list, and `buildObjectDisplayListTail` a first material list, for a
     mesh without a texture;
   - `func_80004E08` loads the texture, the image laid over the triangles, and its palette, the table of colours from
     which each of the texture's pixels picks one by its number;
   - `buildCiTextureDisplayList` writes the material list again: it loads the palette and the texture, then goes on to
     the triangle list.

   The lists are arrays of `Gfx`, the C type of one drawing command: 8 bytes on the N64, and 16 in this build, so that
   a command can hold a whole 64-bit address. Then `CheckHeadData` (`viewer/main.cpp`) compares each part's vertices
   and triangles with the reference's, before anything is drawn, and `CheckCamera` compares the camera that `FitHead`
   places over the vertices of all the parts with the reference's. When they do not match, nothing is drawn, and the
   check ends with exit code 2.
6. **The frame.** `BuildHeadFrame` (`viewer/main.cpp`) writes the viewer's own list, `sFrame`. It clears the picture
   to dark blue, sets the render state, with a depth buffer so that the nearest part shows at each pixel, and sets the
   camera's two matrices. Then, for each part, it loads the part's vertices and calls the game's material list, which
   loads the texture and goes on into the triangle list, which draws the part and returns. Last, it turns the depth
   buffer off again, draws two white one-pixel markers in opposite corners, at (0,0) and (479,239), and ends the list.
7. **Each frame.** `DrawFrames` (`viewer/main.cpp`) checks with `WindowIsRunning()` that the window is still open, and
   calls `window->HandleEvents()`, which takes key presses, the mouse and the close button from SDL. Then it calls
   `window->DrawAndRunGraphicsCommands(sFrame, {})`: Fast3D's interpreter (`Interpreter::Run`) steps through the
   commands and turns them into OpenGL calls, and `SDL_GL_SwapWindow` puts the picture on the screen.
8. **The read-back.** After the third frame, `ReadPicture` (`src/frame.cpp`) copies the framebuffer into the program's
   memory. `CheckCorners` (`src/frame.cpp`) finds the two markers, which show whether the rows were read top-down or
   bottom-up, and `CheckPixels` (`viewer/main.cpp`) compares every pixel with the reference. The head is loaded once and
   drawn from two sides, steps 6 to 8 for each side, with Fast3D drawing at another resolution for the second, as when
   someone stretches the window, and at its own again after them. Then the sprite and the picture are each loaded, drawn
   and read back the same way, with their own functions: `viewer_sprite_load` and `BuildSpriteFrame` for the sprite, and
   `viewer_picture_load`, `BuildPictureCommands` and `BuildPictureFrame` for the picture ([VIEWER.md](VIEWER.md) names
   the game's functions they call).
9. **Closing.** `StopLibUltraShip` (`src/context.cpp`) calls `window->Close()`, which turns off the window's "running"
   flag, and then lets go of the context. The context saves the settings, takes its parts out and stops the log. A part
   is destroyed only when nothing else holds on to it, as the sound and the events parts are: the "Destructing
   component" lines at the end of the output are theirs. The window's part is still held by other parts, the F1 menu
   bar for one, so it is not destroyed, and the window stays on the screen, no longer drawn. Last,
   `viewer_close_rom` frees the ROM, and the program ends with its exit code. The system then closes the window, as it
   closes everything a program leaves open.

Clicking a window's close button ends the program the same way. SDL sends a "close requested" event, `HandleEvents`
calls `Close()`, and `WindowIsRunning()` becomes false. The program's frame loop then ends, and it shuts down as in
step 9. In a check, a window closed before the check is done ends it with exit code 2.

hello goes through the same steps without the ROM, the reference and the game's code: it writes the commands of its own
test picture itself, and its check knows the shapes and colours that picture must have.
