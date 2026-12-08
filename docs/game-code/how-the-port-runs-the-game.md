# How the port runs the game

Turnbuckle Dive does not copy the game or imitate it. It compiles the game's own C for the PC, gives that C PC
versions of the N64 parts it talks to, and starts it with the values your ROM gives it. This page explains each of
those steps. [Game code](../GAME_CODE.md) has the big picture and the words used here.

## In short

- The game's C lives in the decompilation, the folder `source` next to this repository, on its branch
  `port-groundwork`. CMake compiles it straight from there; this repository keeps no copy.
- Every game file gets the same compiler settings (`td_game_code` in `CMakeLists.txt`), so GCC and Clang read the
  game's C as the N64's compiler did. `td_game_all` holds every file the game's boot reaches: 1201 today.
- The game calls port functions, declared in the decompilation's `include/port.h`. They stand in for the cartridge,
  the heap, the N64's system library, drawing and sound. The game runs on one thread, its own.
- The game's variables get their starting values from your ROM when the program starts (`game_vars_load`), as the
  N64 copies them from the cartridge.
- The game's data comes from the archive `revenge.o2r`, which the port writes from your ROM on the first start.

## Contents

1. [Getting the game's C into the build](#1-getting-the-games-c-into-the-build)
2. [How it is compiled](#2-how-it-is-compiled)
3. [What the port gives the game](#3-what-the-port-gives-the-game)
4. [The game's variables](#4-the-games-variables)
5. [The game's data and the archive](#5-the-games-data-and-the-archive)
6. [The game's functions on this page](#the-games-functions-on-this-page)

## 1. Getting the game's C into the build

The README's "Building" section says how to get the decompilation and build. This part says how the build finds the
game's C and decides whether it can compile it.

### Where the game's C comes from

1. The decompilation's `src/<segment>/<name>.c` files hold the game's functions, one function per file. Its
   `include/common.h` holds the shared types.
2. `include/port.h` starts the game's PC code. `common.h` includes it at its end, so every game file sees it. Only the
   `port-groundwork` branch has it.
3. CMake compiles the files straight from the decompilation's folder. `TD_DECOMP` is `TD_DECOMP_DIR` written without
   `..`, which is how debuggers and editors show the paths.

The decompilation's `docs/port.md` explains how its N64 and PC sides fit together.

### Which compilers can build it

Configure checks, in this order (`CMakeLists.txt`, the lines that set `TD_GAME_CODE`):

1. The compiler is GCC or Clang (on Windows: clang-cl, not `cl`).
2. The decompilation's folder has `include/common.h`.
3. It has `include/port.h`.
4. It has `port/game_vars.tsv`.
5. Python 3 is installed. It writes the C of the game's variables (`tools/game_vars.py`) and runs the file-list tool.

If all hold, `TD_GAME_CODE` is on and the game is built. Otherwise configure prints why, as the next table shows.

### Read the "Game code" line

Configure prints one line that says whether the build includes the game:

| Line | What it means |
| :-- | :-- |
| `-- Game code: compiled from /home/you/projects/source` | The game is in the build. |
| `-- Game code: not built (no decompilation in /home/you/projects/source; set TD_DECOMP_DIR to its folder)` | The folder has no `include/common.h`. Clone the decompilation, or point `TD_DECOMP_DIR` at it. |
| `-- Game code: not built (/home/you/projects/source has no include/port.h, the start of the game's PC code: check out the decompilation's port-groundwork branch)` | The decompilation is on a branch without the PC code. |
| `-- Game code: not built (/home/you/projects/source has no port/game_vars.tsv, the map of the game's variables: update the decompilation's port-groundwork branch)` | The branch is too old. Pull it. |
| `-- Game code: not built (the game's C needs GCC or Clang, and this is Visual Studio's own compiler, cl; the preset windows-clang-relwithdebinfo uses its clang-cl)` | Use the clang-cl preset (below). |
| `-- Game code: not built (the game's C needs GCC or Clang, and this compiler is ...)` | Any other compiler. Use GCC or Clang. |
| `-- Game code: not built (no Python 3, which writes the C of the game's variables)` | Install Python 3. |

A build without the game still works. `turnbuckle-dive` only checks the ROM, and the tests that need the game are left
out. CI's check of each commit builds this way, because it has no copy of the decompilation ([../CI.md](../CI.md)).

### Build on Windows

Visual Studio's own compiler, `cl`, cannot read the game's C: the code uses options and extensions of GCC and Clang.
So Windows builds the game with *clang-cl*: Clang with Visual Studio's options, libraries and linker.

1. In the Visual Studio Installer, choose Modify, then Individual components, and add "C++ Clang Compiler for
   Windows".
2. Configure with the preset `windows-clang-relwithdebinfo`. It compiles both the C and the C++ with clang-cl, because
   CMake allows only one C compiler and one C++ compiler per build.
3. In VS Code, pick that preset. VS Code uses whichever compiler the preset names.

clang-cl gives the game's C exactly the settings it gets on Linux. The one difference is that a `long` is 32 bits on
Windows. The checks on pointers cut to 32 bits (below) stop the build wherever that would matter.

## 2. How it is compiled

### The settings every game file gets

The game's C was written for the N64's compiler, KMC GCC 2.7.2. The function `td_game_code` in `CMakeLists.txt` makes
GCC and Clang read it the same way on a 64-bit PC. Each setting has a comment there.

| Setting | Why |
| :-- | :-- |
| `-std=gnu17` | C17 with GCC's extensions. The game uses those extensions, and old-style `()` declarations that C23 rejects. |
| `TARGET_PC` | Picks the PC side of every `#ifdef TARGET_PC` in a game file or in `port.h`. The N64 side stays in the `#else`. |
| `NON_MATCHING` | Picks the C versions of functions that the N64 build takes from hand-written assembly. |
| `AVOID_UB` | Picks, where a file has one, a version without the undefined behaviour the original keeps to match the ROM. |
| `F3DEX_GBI_2` | The display-list format the game uses, the one LibUltraShip is built for too. |
| `-fno-strict-aliasing` | The game reads the same memory through pointers of different types. |
| `-fwrapv` | A signed integer that overflows wraps around, as on the N64's CPU. |
| `-fsigned-char` | Plain `char` is signed, as on the N64 (on ARM Linux it would be unsigned). |
| `-ffp-contract=off` | No fused multiply-add: the N64 rounds `a*b` before it adds `c`. |
| `-fno-builtin-sinf -fno-builtin-cosf` | The game has its own `sinf` and `cosf` (renamed `n64_sinf`, `n64_cosf` by `port.h`). The compiler must not compute them itself. |
| `-ftrivial-auto-var-init=zero` | Every local variable starts as zero. A few game functions read a local before they set it; with zeros every run gives the same result ([the developer match](the-match.md), "The same match every time"). |
| `-Werror=implicit-function-declaration`, `-Werror=int-conversion`, `-Werror=pointer-to-int-cast`, `-Werror=int-to-pointer-cast` | Stop the build on code that would cut a 64-bit pointer to 32 bits. |
| `src/game_extern.h` before each file (Clang only) | Clang must assume nothing about where a game variable starts ([the game's variables](how-the-port-runs-the-game.md#4-the-games-variables), "Alignment"). |
| `-g3` (Debug builds, not clang-cl) | Puts the game's macros in the debug information, so a debugger knows names such as `WR_FLAG_LEGAL`. The test `gdb_knows_game_macros` checks it. |
| `-fno-sanitize=object-size,bounds` (asan preset) | The game reads through a label plus an offset, one past a row into the next, and `&D_800F9D10[-1]` (the wrestler records, index -1) for "no wrestler". The bytes are there; AddressSanitizer still stops a read past a whole block. |
| `-fsanitize=thread` (preset `order`) | Puts the byte-order check's calls in the game files (`src/dev/order_check.c`, [../TESTING.md](../TESTING.md), "The byte-order check"). |
| `-finstrument-functions` (preset `trace`) | Puts the game trace's call at the start of every game function ([../TESTING.md](../TESTING.md), "The game trace"). |

Two more facts about these settings:

- Game files do not get `td_strict`, the strict warnings that the port's own code gets. They are the decompilation's
  code, written to match the ROM. The `-Werror=...` options pick out the problems that matter on a 64-bit PC.
- A Debug build compiles game files without optimisation and with debug information, like the port's code. So a
  debugger can step through them line by line ([stepping through game code](testing-and-debugging.md#4-stepping-through-the-games-code)).

Some port files include the game's headers, so they also get `td_game_code`, plus the warnings `-Wall -Wextra` (`/W4`
on clang-cl): `src/extra_characters.c`, `src/championship_draw.c`, `src/dev/dev_records.c`,
`src/dev/sound_player_game.c`, `src/dev/move_viewer_game.c`, `src/frame_scene.c` and `viewer/viewer_game.c`.
`src/game_check.c` gets `td_game_code` alone (see "What the game files rely on").

### Which files are compiled

There are two sets.

**`td_game`: the small set.** A static library of 18 files that the asset viewer ([../VIEWER.md](../VIEWER.md)) and
the `rom_loader` test use. `td_resources` links it with `WHOLE_ARCHIVE`, so every file in it goes into the program, even
one that nothing calls yet. The link then names everything a game file needs and the build lacks.

| File | What it does |
| :-- | :-- |
| `src/main/initializeAssetSizeTable.c` | At boot, reads the resource table from the ROM and works out each resource's size. |
| `src/main/lookupResourceDescriptor.c` | Gives a resource's place in the ROM, its size once loaded, and whether it is packed. |
| `src/main/func_80003684.c` | Loads one resource into memory (below). |
| `src/main/decompressLzss.c` | The game's LZSS unpacker. *LZSS* is the packing scheme the game uses to make resources smaller. |
| `src/main/readRomSynchronousChunks.c` | Reads bytes of the ROM. On the N64 a cartridge transfer; on the PC a copy from the ROM in memory (`port_rom_read`). |
| `src/main/func_8000486C.c` | Turns a mesh's 8-byte packed vertices into the 16-byte vertices (`Vtx`) that the N64 draws (below). |
| `src/main/buildVertexDisplayList.c` | Writes a mesh's triangle list. |
| `src/main/buildObjectDisplayListTail.c` | Writes the material list of a mesh without a texture. |
| `src/main/buildCiTextureDisplayList.c` | Writes the material list of a mesh with a texture, which loads its texels. |
| `src/main/func_80004E08.c` | Loads a texture and its palette into a display record (below). |
| `src/main/convertRgba16ToGrayscale.c` | Turns a palette's colours into grey levels in place, when the game's grayscale switch is on. |
| `src/main/func_8000670C.c` | Loads an effect sprite's texture and palette (below). |
| `src/main/func_80007920.c` | Fills in one vertex, such as a corner of an effect sprite's square (below). |
| `src/main/buildCi4TextureDisplayList.c` | Writes an effect sprite's render state and the commands that load its 4-bit texels. |
| `src/code_80090000/func_80096A6C.c` | Writes the commands that load one tile of a picture (below). |
| `src/code_80090000/func_80096D8C.c` | Draws a picture as tiles, each a texture rectangle (below). |
| `src/main/allocateHeap.c` | The game's heap: gives a block of memory. On the PC it calls `port_heap_alloc`. |
| `src/main/releaseHeapBlock.c` | Gives a block back. On the PC it calls `port_heap_free`. |

A *display list* is the list of drawing commands the game hands to the graphics chip. On the PC each command is 16
bytes and holds a whole 64-bit pointer. The two files in `src/code_80090000` belong to overlay 1. An *overlay* is code
the game loads into one shared memory area only when it needs it (overlay 1: the menus; overlay 2: the match).

**`td_game_all`: every file of the boot.** An object library of every game file the game's boot reaches: the boot
loop, the menus (overlay 1) and the match (overlay 2). Today that is 1201 files. Two programs link all of them, with
the game's variables (`td_game_vars`) and the SDK stand-ins (`td_game_sdk`):

- `turnbuckle-dive`, for the player's game, `--dev-match` and `--dev-boot` ([developer boot](boot-and-menus.md#1-the-developer-boot),
  [developer match](the-match.md));
- the test program `game_vars_check` ([the game's variables](how-the-port-runs-the-game.md#4-the-games-variables), "The check").

So a game file that stops compiling, or uses a name the port lacks, stops the build.

`turnbuckle-dive` links the objects directly, not `td_resources`, because `td_game` holds some of the same files. So
`src/resources.c` is compiled into it directly.

Without `td_game_all` (no Python 3, or no file list), `turnbuckle-dive` links only `td_game`. It then runs the game's
ROM loader after the ROM check, and has no game to play, no `--dev-match` and no `--dev-boot`.

### How the file list is worked out

The decompilation's tool `tools/port_filelist.py` works out the list. It starts at the boot's first functions
(`--set boot`) and follows every call, file by file. It also follows calls made through tables of function addresses
in the game's data. The decompilation's `docs/port.md`, "The developer program's files", explains it in full.

1. When CMake configures, it runs the tool in the decompilation's folder:
   `port_filelist.py --set boot --output <build>/game_match_files.txt --depends <build>/game_match_depends.txt`.
2. The tool writes two files into the build folder: the list (`game_match_files.txt`) and every file it read to make
   it (`game_match_depends.txt`). CMake configures again when one of those files changes, so the list follows the
   decompilation.
3. Configure prints how many files it found:

   ```
   -- Game code: td_game_all compiles the game's 1201 files
   ```

The tool needs data that the decompilation's own build extracts from your ROM on its first run (its `asm/data` and
`assets` folders), because the tables of function addresses are game data. So the decompilation also keeps the list in
a file of its own, `port/game_files.txt`, which holds nothing but paths of its C files. What the build compiles:

| Case | What configure does |
| :-- | :-- |
| The tool runs and its list equals `port/game_files.txt` | Compiles the tool's list. |
| The tool runs and its list differs | Compiles the tool's list, and warns that a build without the ROM would compile another set. |
| No ROM data (`asm/data` missing), as on CI or for a release | Compiles `port/game_files.txt`, unchecked, and says so: `-- Game code: the file list is port/game_files.txt, not checked (...)` |
| The tool stops with an error | Warns with the tool's message and compiles `port/game_files.txt`, unchecked. |
| The tool stops and there is no `port/game_files.txt` | Warns, and leaves `td_game_all` out. |

The tool stops with an error when the decompilation's list is not complete: a game file calls a name that no file
defines, or the decompilation's `build/game.ld` no longer matches its `build.json` (after a pull, until its build runs
again). A "README" in the quoted message means the decompilation's README. After an error, CMake keeps watching the
files the tool reads, so the next build configures again by itself once the cause is fixed.

To run the tool at all, run the decompilation's build once, as its README says (`python3 build.py`).

### Updating port/game_files.txt

The list changes when a change in the decompilation adds or drops a file of the boot. Configure then warns. From the
`source` folder, write the file again and commit it there:

```
python3 tools/port_filelist.py --set boot > port/game_files.txt
```

### What the game files rely on

- Every record that holds addresses has its PC layout, which the files follow. The decompilation's `docs/port.md`,
  "Shared records on PC", lists them. Some records keep their N64 layout and hold 32-bit handles instead
  ([what the port provides](how-the-port-runs-the-game.md#3-what-the-port-gives-the-game), "The handle table").
- A few functions stop the program with a message where the N64 would go wrong on bad input (`port_fatal`).
- `src/game_check.c` is compiled with the game's settings but never linked. It stops the build if `src/game.h` and the
  decompilation's `port.h` declare what they share differently. `td_game` depends on it, so the check also runs when
  only one program is built.

### Adding a game file

A game file of the boot needs no change here: `td_game_all` takes its list from the decompilation (see "Which files
are compiled", below). These steps are for the small library `td_game`, which the asset viewer and the `rom_loader`
test use.

1. In `CMakeLists.txt`, add the file's path to `add_library(td_game ...)`, written like the others:
   `${TD_DECOMP}/src/main/...`.
2. Build. The link names every function or variable that the new file uses and the build does not have yet. Add the
   game file that defines each one the same way.
3. When such a file cannot run on the PC yet, write a stand-in in `src/` instead, like those in `src/game_sdk.c`. Give
   it a comment that says why it is needed and what replaces it.
4. A game variable that the link lacks is missing from the decompilation's map, `port/game_vars.tsv`. Run the
   decompilation's `tools/port_data.py` as its `docs/port.md` says ([the game's variables](how-the-port-runs-the-game.md#4-the-games-variables)).
5. If port code calls a function of the new file, declare the function in `src/game.h`.
6. If the file needs PC code, add it in the decompilation, in an `#ifdef TARGET_PC` block. Then prove the N64 build
   is unchanged. From the `source` folder:

   ```
   python3 build.py
   python3 tools/check_rodata.py
   ```

   `build.py` must end with "identical" (the built ROM equals `baserom.z64` byte for byte). `check_rodata.py` must
   report "0 not found" (the jump tables and constants of the C match the ROM).

When a change in the decompilation adds or drops a file of the boot, update `port/game_files.txt` (see "Updating
port/game_files.txt", below).

## 3. What the port gives the game

The game was written for the N64. Wherever it reaches for the N64's hardware or Nintendo's libraries, the port
answers instead. How a frame reaches the screen is on [Drawing](drawing.md); how the sound is made is on
[Sound](sound.md).

### Two headers that must agree

1. The game's files include `common.h`, which includes `port.h` at its end. `port.h` declares the port's functions
   with the game's types.
2. The port's files include `src/game.h`, which declares the same functions with standard C types (`uint32_t` and so
   on), because `port.h` needs the game's own headers.
3. `src/game_check.c` includes both, compiled with the game's settings and never linked. It declares each shared
   function twice and compares the resource descriptor field by field. Any difference stops the build.

### The functions the port provides

| Function | File | What it does |
| :-- | :-- | :-- |
| `port_fatal` | `src/port.c` | Prints "Turnbuckle Dive stopped: " and a message, then stops the program with `abort()`. The game's PC code calls it where the N64 would hang or crash. Under a debugger, the program stops right there. |
| `port_rom_read` | `src/rom.c` | Copies bytes of the player's ROM, which the program has checked and keeps in memory. A read that does not lie wholly inside the ROM stops the program. |
| `port_res_read` | `src/port.c` | The loader asks it first for a resource's unpacked bytes. When the program runs from the game's archive, the archive gives them ([the archive and the loader](how-the-port-runs-the-game.md#5-the-games-data-and-the-archive)); otherwise it answers 0 and the loader reads the ROM. |
| `port_res_loaded` | `src/port.c` | The loader calls it each time a whole resource is in memory ([the game's variables](how-the-port-runs-the-game.md#4-the-games-variables), "Resources in the PC's byte order"). |
| `port_ptr_to_slot`, `port_slot_to_ptr` | `src/slots.c` | The handle table, behind `port.h`'s `PTR_TO_SLOT` and `SLOT_TO_PTR` (below). |
| `port_heap_alloc`, `port_heap_free` | `src/game_heap.c` | The game's heap on the PC (below). |
| `port_overlay_of`, `port_overlay_load` | `src/game_vars.c` | Which overlay a ROM range holds, and a fresh start of that overlay's variables ([the game's variables](how-the-port-runs-the-game.md#4-the-games-variables), "Loading an overlay"). |
| `port_present` | `src/game_sdk.c` | The frame hand-off (below). |
| `port_gfx_submit` | `src/game_sdk.c` | Receives each graphics task the game builds (below). |
| `port_championship_matches` | `src/game_sdk.c` | How many matches a championship run has, 1 to 9 (the original always has 9). |
| `port_cruiserweight_all_groups` | `src/game_sdk.c` | Whether a wrestler of any group may enter the Cruiserweight title. |
| `port_costume_ramp` | `src/game_sdk.c` | The player's own costume colour as 16 shades, when one is set ([costume colours](f1-menu-and-windows.md#5-the-costume-colours)). |
| `port_anim_started` | `src/game_sdk.c` | The game tells the port each time a wrestler's animation changes ([player console](f1-menu-and-windows.md#4-the-player-console)). |
| `port_song_asked` | `src/game_sdk.c` | The game tells the port which song a screen asks for ([sound](sound.md)). |
| `port_extra_number` | `src/championship_draw.c` | The wrestler number of each extra character on the select pages ([extra characters](moves-and-characters.md#extra-characters)). |
| `port_moves_from`, `port_extra_costumes_changed`, `port_costume_memory_built`, `port_titles_loaded` | `src/extra_characters.c` | The rest of Extra Characters ([extra characters](moves-and-characters.md#extra-characters)). |

`port_render_frame` goes the other way: it is game code (in `func_80002CC4.c`) that the port calls ([Drawing](drawing.md)).

### Reading the ROM and loading resources

1. The program checks the ROM and keeps it in memory. `port_rom_read` copies from that copy.
2. When the program runs from the game's archive, its ROM image lacks the bytes of the packed resources. A read there
   stops the program; only the loader reaches those bytes, through `port_res_read`.
3. After each load, `port_res_loaded`:
   - checks the id (1 to 0x1DE9) and the size;
   - turns the resource into the PC's byte order where the game reads it as numbers (`res_convert`, in
     `src/res_convert.c`);
   - gives the edited move profiles what the Profile Move Editor set (`move_set_loaded`,
     [profile move editor](moves-and-characters.md#the-profile-move-editor));
   - counts the load (`port_res_loaded_count`) and calls the hook that `port_res_hook` set, if any. The developer
     match logs loads through that hook.
4. While `port_res_quiet` is on, it still converts each resource but does not count it or call the hook. The Move
   Viewer's own loads are not the game's.

### The handle table

Some of the game's records keep their N64 layout on the PC, because many game files reach their fields at N64
offsets. Such a record has only 4 bytes for each address it holds, too few for a 64-bit pointer. So the field holds a
32-bit handle, and the table turns it back. The decompilation's `docs/port.md`, "Shared records on PC", says which
fields hold handles. The rules:

- The same address always gets the same handle, for the whole run. A handle is never given back. When the game frees
  a heap block and later gets the same address again, the old handle names the new block, as the N64's old address
  would.
- `NULL` is handle 0, and handle 0 is `NULL`.
- `port_slot_to_ptr` of a number the table never gave out stops the program. So a handle field that holds a raw value
  or a cut pointer stops there instead of being followed.
- The table holds 2^20 handles (`PORT_SLOT_CAP` in `src/game.h`, 0x100000), 0 included. One more stops the program. A
  match is expected to use about 1400. `port_slot_count()` says how many it has given out.
- While the Move Viewer runs game code on memory of its own, it turns on `port_slots_from_top`. New handles then come
  from the top of the table down, so the game's own records still get the same numbers as in a run without the viewer.

Only the game's thread uses the table today. The table is still safe for two threads:

1. Giving out a handle takes a lock (a pthread mutex, or an SRWLOCK on Windows).
2. Reading a handle takes no lock. The array of addresses is one fixed block that never moves, and each entry is
   written before its handle is given out.
3. On ARM64 processors, a handle passed through a plain field can arrive before its entry can be seen. So a reader
   that finds an empty entry takes the lock and looks again before it stops the program.

The tests `slots`, `slots_never_issued` (handle 0x3039), `slots_out_of_range` (handle 0x80123456) and `slots_full`
check these rules.

### The game's heap

The game's own heap cannot run on a 64-bit PC. Its block header grows from 16 to 24 bytes there, while its code counts
in 16-byte units and finds a header 0x10 bytes before each block. So on the PC, `allocateHeap` and `releaseHeapBlock`
(the game's two heap functions) call `port_heap_alloc` and `port_heap_free`:

1. `port_heap_alloc` rounds the size up to whole 16-byte units, as the game does. The menus draw their text pictures
   in strips that read into that rounding: a 10200-byte picture is read up to 8 bytes past its end, inside its
   10208-byte block.
2. It allocates the block with `calloc`, so it starts as zeros, as the N64's heap does the first time.
3. If the PC has no memory left, it stops the program. There is no 2 MiB limit like the N64's.
4. `port_heap_free` frees the block with `free`.
5. The game's counter of blocks in use, `D_8007C430`, still counts.

AddressSanitizer (the `asan` preset) catches an access past the rounded block. The Move Viewer can hand both functions
over to its own memory for a while (`port_heap_divert`).

### The N64 SDK stand-ins

The *SDK* is Nintendo's library of N64 functions. The SDK functions that the game's files call are in
`src/game_sdk.c`. `port.h` renames some of them (`osContGetReadData` becomes `port_osContGetReadData`, and so on),
because LibUltraShip has functions of the same names with bigger records.

| Group | What the port does |
| :-- | :-- |
| Message queues | A *message queue* is how N64 threads pass 4-byte messages. Each queue keeps the N64's 0x18 bytes. A wait on an empty queue, or a send to a full one, stops the program with a message, because nothing else runs to fill or empty it. |
| Controllers | A read returns at once with what the program gives through `game_sdk_set` (`src/game_sdk.h`): the plugged-in controllers and a `read_pad` function. A controller that is not plugged in answers "no response". |
| Controller Pak | None is plugged in: `osPfsInitPak` answers "no pak". |
| Rumble Pak | A controller has one when the program says so (`game_sdk_set_rumble_paks`). `__osMotorAccess` starts and stops its motor through `game_sdk_set_rumble`'s function. |
| Cartridge reads | `osEPiStartDma` copies the bytes from the ROM and posts its message before it returns. |
| Save memory | The cartridge's 32 KiB of SRAM is memory. After the game writes it, the next hand-off writes it to the save file ([the save file](boot-and-menus.md#4-the-save-file)). |
| Video, threads, interrupts, caches | They do nothing, or keep only what the game reads back. The render and audio threads are created but never started. |
| Music library (libmus) | `MusStartSong`, `MusBankStartEffect2`, `MusHandleStop` and the rest go to the port's music player ([Sound](sound.md)). |

### Where the port starts the game's loader

`src/resources.c` is the port code that runs the game's loader, for the program and the tests:

1. `res_init` fills the game's variables of main and of overlay 1 from the ROM (`game_vars_load(0)` and
   `game_vars_load(1)`, [the game's variables](how-the-port-runs-the-game.md#4-the-games-variables)), then runs the game's `initializeAssetSizeTable`.
2. `res_load` checks the id, looks up the size (`lookupResourceDescriptor`), and runs the game's resource loader into a
   buffer of exactly that size. [Compiling](how-the-port-runs-the-game.md#2-how-it-is-compiled) explains the loader step by step. AddressSanitizer then
   reports any write past the resource's end.
3. `res_shutdown` frees the game's two resource tables: `D_800482E0` (where each resource starts in the ROM) and
   `D_800482E4` (each resource's size once unpacked).

## 4. The game's variables

On the N64 the game's variables start with values copied from the cartridge. On the PC the port copies them from your
ROM, turned into the PC's byte order.

### Words used in this part

- *Byte order.* The N64 stores a number's most significant byte first (*big-endian*). A PC stores the least
  significant byte first (*little-endian*). A 2-, 4- or 8-byte value from the ROM must have its bytes reversed before
  PC code reads it as a number. This is called a *swap*.
- *Section.* The N64 program's memory comes in sections. A *data* section starts with values copied from the ROM. A
  *BSS* section starts as zeros.
- *Main and overlays.* Main is the code that is always loaded. An *overlay* is code the game loads into one shared
  memory area only when it needs it: overlay 1 is the menus, overlay 2 the match. Only one is loaded at a time.

The six sections (`tools/game_vars.py`, `SECTIONS`, the same values as the decompilation's `tools/port_data.py`):

| Section | N64 addresses | Starts from |
| :-- | :-- | :-- |
| `main.data` | 0x8002BE30 to 0x8003BAD0 | ROM offset 0x2CA30 |
| `main.bss` | 0x8003BAD0 to 0x8007FCE0 | zeros |
| `ovl1.data` | 0x800C5AD0 to 0x800D6D30 | ROM offset 0x72240 |
| `ovl1.bss` | 0x800D6D30 to 0x800EA350 | zeros |
| `ovl2.data` | 0x800E2B10 to 0x800E77B0 | ROM offset 0xD5FB0 |
| `ovl2.bss` | 0x800E77B0 to 0x800FAFA0 | zeros |

On the N64, overlay 1's BSS lies on top of part of overlay 2's code, data and BSS.

### The map

The decompilation's tool `tools/port_data.py` writes `port/game_vars.tsv` from the game files' own types, and the file
is committed there. Its `docs/port.md`, "The game's variables on PC", says how it works and how to run it (it needs
pyelftools and gcc). Run it after a change to the files the port compiles, to their declarations of game variables,
or to the PC types in `include/`. With `--check` it only says whether the map is out of date.

Each line has six tab-separated columns: name, N64 address, section, storage, bytes, and a last column whose meaning
depends on the storage. The storages, with their number of lines today:

| Storage | Lines | What it is | Bytes column | Last column |
| :-- | :-- | :-- | :-- | :-- |
| `block` | 1504 | A variable that holds no address. | Its extent, up to the next variable. | Its swap pattern (below), or `-` for BSS. |
| `own` | 1194 | A variable, or an array a table reaches, whose type holds an address. 991 of them are unnamed arrays, `td_anon_<address>`. | Its PC size. | For an address table: how to build it (below). `-` otherwise. |
| `data` | 417 | Data that a table points at, outside every block variable (`td_data_<address>`). | Its extent. | Its swap pattern. |
| `gfx` | 24 | A display list in the ROM's data. Lists no file names are `td_gfx_<address>`. | Its PC size, 16 bytes a command. | Its number of commands (hex). |
| `gfxentry` | 0 | An entry point inside another list. | The list it lies in. | Its offset in the PC copy (hex). |
| `entry` | 192 | A function that an address table holds. | Its name. | `-` |
| `function` | 5 | An old name of a function that some file still calls. | The function's name. | `-` |
| `port` | 5 | A name the port provides itself. | Not used: `PORT` in `tools/game_vars.py` gives the size. | `-` |
| `alias` | 2 | A second name at the same address. | The first name. | `-` |

A *swap pattern* `P:o.w,o.w` (hex) means: swap a `w`-byte value at each offset `o`, again every `P` bytes, as long as
it fits in the variable. `4:0.4` is an array of 4-byte values. `1:` is bytes, which need no swap.

### From the map to C

1. When CMake configures, it runs the tool itself. The tool takes four paths: the map, then the three files it writes
   into the build folder (`game_vars.c`, `game_vars_link.txt`, `game_functions.c`). Its usage line:

   ```
   python3 tools/game_vars.py MAP OUT.c LINK.txt FUNCTIONS.c
   ```

2. CMake runs it again whenever the map or the tool changes. If the tool fails, configure stops with its message.
3. `game_vars.c` defines every variable, and the tables that `src/game_vars.c` reads to fill them. It holds no byte of
   the game: the sections start as zeros and are filled from the ROM.
4. `game_functions.c` lists the functions that the address tables hold, by N64 address. It names game functions, so it
   becomes the library `td_game_functions`, which only programs that link every game file use.
5. `game_vars_link.txt` holds linker options (below).
6. The library `td_game_vars` compiles `game_vars.c` with `src/game_vars.c`, which fills the variables.

### Where each variable lives

**Block.** Each section of main is one array of PC memory: `td_main_data` and `td_main_bss`. The overlays' four
sections share one more, `td_overlays`, from 0x800C5AD0 to 0x800FAFA0, by N64 address, as they share the N64's memory.

1. Each block variable is a name for its N64 address inside its array.
2. Its type is laid out the same on both machines, so its neighbours are where they were on the N64.
3. So a record read through a label inside it works as on the N64, and so do arrays read as one. For example,
   `D_8007E228` starts a block of main's BSS that many files read at N64 offsets, and `D_8007E280` is
   `D_8007E228` + 0x58.
4. C cannot give a name to the middle of an array, so `game_vars.c` sets these names in assembly:
   `.set D_8007E280, td_main_bss + 0x...`.
5. A name that both overlays use is one name for one address in `td_overlays`. Each overlay's section has its own swap
   pattern for it.

**Own.** A variable whose type holds an address is bigger on the PC, so it gets its own array, as many bytes as its PC
type. Code reaches it only by its own name (the decompilation's `docs/port.md`, "Shared records on PC").

**Display lists.** A display list is the list of drawing commands the game hands to the graphics chip. A list that
lies ready-made in the ROM's data gets its own array, 16 bytes per command, which holds its PC copy (`GameVarGfx` in
`src/game_vars.h`). One is in main's data (`D_80038D80`); the others are overlay 1's, the menus' frames and boxes. The
tool `game_vars.py` can also name a list that starts inside another (`gfxentry`), at the PC command of the same number;
the current map has none.

**Provided by the port** (`PORT` in `tools/game_vars.py`). These are N64 hardware or boot state, not game data:

| Name | What the port gives |
| :-- | :-- |
| `osTvType` | 1 (NTSC, the only region of the supported ROM). |
| `rspbootTextStart` | 0xD0 bytes. The game only puts its address in each graphics task; the PC runs no RSP code. |
| `D_80147000`, `D_8017F400`, `D_801B7800` | The three framebuffers, 0x38400 + 0x400 bytes each. The extra 0x400 bytes: the monitors read one row and one column past the picture. |

**Old function names** (`function` lines). Some game files still call a function by an old name, which the N64 link
keeps as a second name (`func_800E2400` is `tryStartBarricadeSearch`). Only the linker can give a function a second
name. So `game_vars_link.txt` holds one option per line, `LINKER:--defsym=OLD=NEW`. CMake adds them to the programs
that link every game file. On clang-cl they become `/ALTERNATENAME:OLD=NEW`.

### Alignment

A block variable starts where its N64 address puts it, so it is aligned as on the N64: often to 8 bytes or fewer.

1. Clang assumes any array of 16 bytes or more starts at a multiple of 16, even one it only declares.
2. It then copies such arrays with SSE instructions, which stop the program when that is not so.
3. The game's controller read copies `D_80048320[4]` (this frame's four pad readings) into `D_80048338[4]` (last
   frame's), 24 bytes at 0x80048338, which is not a multiple of 16. Without a fix, a Clang build stops there.
4. So when Clang compiles a game file (clang-cl too), `src/game_extern.h` comes first. It gives every `extern`
   declaration `__attribute__((aligned(1)))`. Clang then assumes nothing and uses the unaligned instructions.
5. A game file defines no variable of its own, so this moves none.

GCC assumes no more than an array's element type needs, and does not read that file.

### The guard before the wrestlers

The wrestler records, `D_800F9D10` (four records of 0x3B8 bytes on the PC), have storage of their own. The game uses
-1 for "no wrestler" and reads fields of `D_800F9D10[-1]` that it then does not use. So `game_vars.py` puts one record
of zeros before them (`GUARD_BEFORE`, 0x3B8 bytes): on the PC those reads find zeros.

`game_vars.c` names the records in its tables by their place after the guard and never declares them. So the debug
information gives them only the type the game's files give them, `Wrestler`, which gdb shows
([the developer match](the-match.md), "Debugging the match").

### Filling the variables: game_vars_load

`game_vars_load(overlay)` (`src/game_vars.c`) starts the variables of main (0) or of overlay 1 or 2. For each section
of that overlay:

1. A data section: copy it from the ROM into its block, then swap each value as its variable's pattern says.
2. A BSS section: fill its block with zeros.
3. Every own variable of the section: fill with zeros.

Then, last, because their addresses may name any section of this overlay, now in place:

4. Build each address table of these sections in its PC layout (below).
5. Build the PC copy of each display list of these sections (below).

Loading an overlay again starts its variables afresh, as on the N64. `game_vars_overlay()` says which overlay was
loaded last.

### Loading an overlay

On the N64, the boot loop loads one overlay at a time with `func_80000700`, from an entry of the overlay table
`D_80036E30`. Each entry holds the ROM range of the overlay's code and data, its address, and the ranges of its code,
data and BSS. The loop then calls the overlay's first function with `func_8000082C`. On the PC:

1. Both overlays' code is compiled into the program, so nothing is copied.
2. `func_80000700` asks `port_overlay_of` which overlay the entry's ROM range holds: the one whose data section's ROM
   offset lies in it (overlay 1: 0x3C770 to 0x834A0, its data at 0x72240). Any other range stops the program.
3. `port_overlay_load` then runs `game_vars_load` for that overlay.
4. `func_8000082C` calls that overlay's first function by its PC name: `func_80090000` for overlay 1,
   `func_80090000_ovl2` for overlay 2. On the N64 both are the code at 0x80090000.

The asset viewer and `rom_loader` only load main and overlay 1 (`res_init` in `src/resources.c`).

### Address tables

40 variables that hold addresses are started by the N64 from the ROM: the handler tables `D_800E2FF0` and
`D_800E3660`, the wrestler name tables, the tables of animation data and others. Many hold addresses of further
tables, down to three levels. The map describes each of them, and each array or record their addresses reach (1031
in all), as a list of fields:

- where the field is in the N64 element and in the PC element;
- its kind: `1`, `2`, `4` or `8` (a value of that many bytes), `p` (an address), `f` (a function's address), `k` (a
  word that holds a number or an address, `port.h`'s `IdOrAddr`) or `z` (an entry the game never reads).

The map's own line reads `count:N:P:o.p.k,...` (hex): `count` elements of `N` bytes on the N64 and `P` on the PC.

For each table, `game_vars_load` reads its N64 bytes from the ROM and builds it field by field:

1. A value: its bytes, swapped into the PC's order.
2. An address: the PC address of what it names (`game_vars_address`). That is another table, a variable the port
   provides (a framebuffer), a display list's PC copy, or the place in a section's block. An address in the overlays'
   area names what lies there for the overlay whose table holds it. 0 gives `NULL`.
3. A `k` word: an N64 address (negative as a 32-bit number) becomes the PC address, which must be 0x80000000 or more;
   any other value stays a number, and -1 stays all ones.
4. A function: the PC function at that address (`game_vars_function`), from the list in `game_functions.c`.
5. A `z` entry: `NULL`.

The data that the addresses point at is swapped like the variables (the map's `data` lines). A program that links every
game file hands the function list over with `game_vars_use_functions` before it loads overlay 2, whose tables hold
functions. Any unknown address or function stops the program.

### Display lists

Last, `game_vars_load` builds the PC copy of each display list of the overlay's sections from its N64 commands in the
ROM (`build_gfx` in `src/game_vars.c`).

1. An N64 command is two 32-bit words, most significant byte first. The PC's is two 64-bit words, LibUltraShip's
   `Gfx`, in the PC's byte order.
2. Each word is widened.
3. Four commands hold an address in their second word: `G_VTX` (vertices), `G_DL` (another list), `G_SETTIMG` (a
   texture or palette) and `G_MOVEMEM` (the viewport). That word becomes the PC address of what it names, so a list
   that calls another calls its PC copy.

The decompilation's tool has checked every command of every list before it wrote the map: it knows each command, and
each address is the N64 address (or its physical form, without the top bit) of data the ROM fills. The vertices and
the viewport are swapped like any variable. Textures and palettes keep the N64's order, which is the order
LibUltraShip reads them in.

### The check

The test `game_vars` runs `game_vars_check` (`tests/game_vars/main.c`). It is linked from every game file of
`td_game_all`, the variables and the SDK stand-ins, so it only builds when no game file uses a name the port lacks.
Then it:

1. fills the variables of main and both overlays, and compares each data section with the ROM: each swapped value,
   read as a PC integer, must equal the ROM's bytes read big-endian, and every other byte must equal the ROM's;
2. loads overlay 2 again and checks that it starts afresh;
3. checks every address and function field of every table against what its N64 word names, found by a plain search of
   its own, so each entry of the handler tables is the function the N64 calls there;
4. checks that `func_800E2400` and `tryStartBarricadeSearch` are the same function;
5. checks every command of every display list's PC copy: the first word, the second unless it is an address, and that
   a `G_DL` leads to a command of a PC copy;
6. checks that `port_overlay_of` finds overlays 1 and 2 from the two entries of the ROM's overlay table.

`game_vars_detects_change` runs it with `--unswap`, which leaves one value in the N64's byte order. It passes only if
the check fails, which shows the comparison really looks at the values. Both need the ROM and are skipped without it.

### Resources in the PC's byte order

Resources come from the ROM in the N64's byte order. Where the game's code reads a resource's 16-, 32- or 64-bit
values as plain numbers, they must be in the PC's order. So `port_res_loaded` (`src/port.c`), which the game's loader
calls once for each resource, runs `res_convert` (`src/res_convert.c`). It swaps each such value once, as the resource
arrives. Meshes, textures and palettes stay in the N64's order, because the game's display-list code and LibUltraShip
read them so.

**The characters.** Each character has three resources, which sit in the resource table as triples from id 0x12B to
0x20E (76 characters):

| Resource | Size and layout | What is swapped |
| :-- | :-- | :-- |
| Profile (0x12B + 3n) | 64 bytes: bytes up to +0x23; five 16-bit animation ids at +0x24; five 16-bit character ids at +0x2E; a 64-bit set of ability bits at +0x38. | The ten 16-bit values and the 64-bit value. |
| Move table (the next id) | Entries of six 32-bit words. | Every 32-bit word. |
| Animation list (the id after) | 16-bit animation ids. | Every 16-bit value. |

Resource 0x126, the move table every wrestler shares, is swapped as 32-bit words too. `src/res_convert.c` says where
each layout was read from. A resource of the wrong size stops the program.

**Packs.** A *pack* is one resource that holds several pictures or pieces of a mesh: a 32-bit count, a 32-bit offset
for each entry, then the entries. Packs stay in the N64's order.

1. The menus reach every entry through one function, `func_800B64EC`. On the PC it reads the offset big-endian.
2. The code that copies a mesh's vertices out of a pack (`func_800936DC`) reads each field big-endian too.
3. The N64 builds a pack's count from its four bytes in reverse order, so 0x28 entries count as 0x28000000. Leaving
   the pack as it is keeps that number the same on the PC.

**Pictures.** The menus' pictures are converted by their content, not their id.

1. A picture starts with a 16-byte header: "TEX" and a zero byte, its width and height (16-bit), its bits per texel (a
   byte, 4 or 8), a byte, its number of colours (16-bit, 16 or 256) and four zero bytes. The palette and texels follow
   and stay as they are.
2. The menus read the three 16-bit numbers as plain numbers in some thirty functions.
3. So `res_convert` swaps those three in a resource that starts with a picture header (the pictures are resources 0x3
   to 0x125), and in each entry of a pack that is a picture. The pack's own count and offsets stay as they are.
4. Read the other way, a picture 128 texels wide counts as 32768, and the menus would build display lists that make
   the renderer read far past the picture.

`tools/res_digest.py` makes the same conversion, so the `rom_loader` test checks it
([the archive and the loader](how-the-port-runs-the-game.md#5-the-games-data-and-the-archive)).

## 5. The game's data and the archive

The developer modes read the ROM itself, unless you give them `--archive FILE`. The player's game runs from the
archive. From the `turnbuckle-dive` folder, this writes the archive from the ROM, then runs the developer match from
the archive alone:

```
./build/debug/turnbuckle-dive --extract revenge.o2r
./build/debug/turnbuckle-dive --archive revenge.o2r --dev-match
```

`--archive FILE` works with the other developer options too. The tests of the loader and of the archive are on
[Testing and debugging](testing-and-debugging.md).

### The resources in the ROM

1. The resources lie one after another, from ROM address 0xDAC50 (`TD_ROM_RES_DATA`).
2. After them, at 0xCE2752 (`TD_ROM_RES_TABLE`), comes the *resource table*. It has one 32-bit word per resource, plus
   one that marks the end of the last. Each word is the resource's start, counted from 0xDAC50.
3. Bit 0 of a word is set when the resource is packed. A packed resource starts with its unpacked size (4 bytes,
   most significant byte first), followed by the packed bytes.
4. At start-up, `initializeAssetSizeTable` copies the table into memory (`D_800482E0`). It also builds the list of
   every resource's unpacked size (`D_800482E4`). For a packed resource it reads that size from the resource's first
   4 bytes.
5. `lookupResourceDescriptor` turns a resource id into its description: start, end, size, and packed length.
6. `func_80003684` loads a resource. It unpacks a packed one with `decompressLzss`, the game's decompressor.

### The game's archive

LibUltraShip ports run from `.o2r` archives: zip files of named files, which LibUltraShip opens and reads by path. The
port writes the game's archive itself, from your ROM. No separate extractor program is needed: the port already checks
the ROM, has the game's own decompressor, and links libzip, the library LibUltraShip reads `.o2r` files with.

**What the archive holds** (`src/archive.h`):

| File in the archive | What it holds |
| :-- | :-- |
| `revenge/res/XXXX` | One resource, as the loader has it once unpacked, in the N64's byte order. `XXXX` is its id in hex. 1589 resources are stored in the ROM twice, byte for byte, so the archive keeps the 6068 different ones once each. |
| `revenge/res/index` | Six bytes per resource id: the id whose file holds its bytes (2 bytes), then the first 4 bytes the ROM has at the resource's start. |
| `revenge/rom/low` | The ROM before the resources: the game's code and its data, which the port fills the game's variables from. |
| `revenge/rom/high` | The ROM after the resources: the resource table and the sound banks. |
| `revenge/extract.txt` | The archive's format number (`format 1`) and the SHA-1 of the ROM it was written from. |

The archive is about 12 MB, against the ROM's 16 MB. It has no LibUltraShip `version` file. LibUltraShip accepts an
archive that has one only through the full resource manager of a running game, and `extract.txt` says more.

**How it is written** (`archive_write` in `src/archive_write.c`):

1. It refuses any ROM but the supported one.
2. It finds resources stored twice: it hashes each resource's stored bytes, and compares the bytes when two hashes
   match. The first copy owns the file.
3. It writes `extract.txt`, the two ROM ranges, one file per owning resource (unpacked with `decompressLzss`), and the
   index.
4. It writes to `revenge.o2r.part` first, then renames it to `revenge.o2r`. An archive is never left half-written.

### How the game reads the archive

`archive_open` (`src/archive_read.cpp`) does this:

1. It mounts the archive with a LibUltraShip `ResourceManager` of its own.
2. It checks `extract.txt`: the format must be 1 (`TD_ARCHIVE_FORMAT`) and the ROM's SHA-1 the supported one. It checks
   the sizes of the ROM ranges and the index.
3. It builds the 16 MB *ROM image* the game reads, as if it ran from the ROM. The image holds the two ROM ranges, each
   resource's first 4 bytes, and the whole of every resource that is stored unpacked. The rest stays zero.
4. It marks the image as *sparse* (`rom->sparse`): parts of it are missing on purpose.
5. It makes the archive the source for `port_res_read`.

From then on, the game's loader `func_80003684` asks the port for each resource first (`port_res_read`, declared in
the decompilation's `include/port.h`). The port copies the resource's file from the archive. It checks that the file has
exactly the size the resource table gives. The rest of the port's code reads the image as before, the sound code
included.

Some of the game's code reads resource bytes without the loader. That is why the image keeps the pieces it does:

- `initializeAssetSizeTable` reads a packed resource's first 4 bytes: its unpacked size.
- `func_80008810` reads the first 4 bytes of each of the 4017 animations: their two counts.
- `initializeResourceStream` streams an animation from the ROM during a match, 0x100 bytes at a time. All 4017
  animations are stored unpacked, so their bytes are in the image.

Any other read of a packed resource's bytes stops the program, with a message that names the ROM address
(`port_rom_read` in `src/rom.c`). So a reader found later cannot get zeros without anyone noticing.

### How the archive is checked

The test `archive_check` (`tests/archive_check/main.c`):

1. writes the archive from the ROM into the build folder, and opens it again;
2. loads all 7657 resources with the game's loader twice, once from the ROM and once from the archive, and compares a
   SHA-1 of each run;
3. compares the archive's image with the ROM wherever the image holds ROM bytes, and checks each packed resource's
   first 4 bytes;
4. deletes the archive, so nothing of the game's data is left.

Two more tests show that the check works. `archive_check_detects_change` changes one byte of resource 0x123 loaded
from the archive, and must fail. `archive_check_guard` reads inside a packed resource in the image, which
`port_rom_read` must refuse. [../TESTING.md](../TESTING.md) lists all the tests.

You can also compare by hand: play [the developer match](the-match.md) with `--wr-log` once from the ROM and once
with `--archive`, then compare the two logs with `tools/wr_log.py diff`. They should be the same, byte for byte.

### The player's launch

The program is started to play when it gets no developer mode: no `--dev-match`, `--dev-boot`, `--res`, `--extract`,
`--archive`, `--sound-dump`, `--music-dump` or `--sound-replay`. Then it finds its data like this
(`src/first_launch.h`):

1. It uses the folder it keeps its files in, LibUltraShip's *app folder*: the folder that holds the program, or on
   Linux `$SHIP_HOME` when it is set. An AppImage's launcher sets `$SHIP_HOME`, because the AppImage's own folder is
   read-only. The log, the settings and the saves live there too.
2. **A ROM was given** as the first argument, or in `$TD_ROM`. The program loads and checks that ROM. If the folder
   has a usable `revenge.o2r`, it runs from that. If not, it writes the archive from the given ROM and runs from it.
   If the given ROM is missing or is not the supported one, the program says so and stops.
3. **No ROM was given.** If the folder has a usable `revenge.o2r`, it runs from it. If the archive is missing,
   damaged, written from another ROM, or in another format, the program looks for the ROM:
   - any file ending in `.z64`, `.n64` or `.v64` (upper or lower case), exactly 16 MiB, under any name;
   - first in the app folder, then in the program's folder, then in the current folder, each in name order;
   - last, the decompilation's `baserom.z64` (for builds made beside the decompilation).

   The first file that is the supported ROM is used. The program writes the archive from it and runs from the archive.
4. **No ROM found.** The program says which folder to put the ROM in, gives the supported ROM's SHA-1, lists every
   file it looked at, and stops. Without `--headless`, it also shows this in a message box, for a player who started
   it by double-clicking.
5. **The archive cannot be written** (a folder it cannot write to, a full disk). The program says why and runs from
   the ROM this time.

Then it starts the game: the same boot as [the developer boot](boot-and-menus.md#1-the-developer-boot), in the window, with sound and saves,
but with no frame limit and no progress lines. Closing the window ends it. The player's game needs a window: without
`--headless`, if no window opens, it prints "The game cannot start without a window." and stops.

The developer modes keep reading the ROM itself unless given `--archive`. So their tests and logs do not depend on
what the player's folder holds.

The test `first_launch` (`tests/first_launch/check.py`) runs the program three times, each with
`--headless --frames 300`. Those options boot the game without a window and stop it after 300 frames; they are only for
such checks, and `--frames` works only for the player's launch. The test gives the program a folder of its own through
`$SHIP_HOME`, so it runs on Linux only.

1. The first launch must write the archive and boot from it.
2. The second must boot from the archive without writing it.
3. After the test cuts the archive in half, the next launch must say it cannot be used and write it again.

At the end the test deletes its folder, archive and all.

## The game's functions on this page

The functions that load overlays (`func_80000700`, `func_8000082C`, `func_80090000`) and set up the menus' scenes
(`func_800936DC`) are explained on [The boot and the menus](boot-and-menus.md). The ones that draw (`func_8000486C`,
`func_80004E08`, `func_8000670C`, `func_80007920`, `func_80096A6C`, `func_80096D8C`) are on [Drawing](drawing.md).

### func_80003684: loads one resource (address 0x80003684)

Loads one resource (a texture, a model, a song...) from the ROM into memory, and unpacks it if it is packed.

```
func_80003684(out, id, buf):
    look up resource number "id" (lookupResourceDescriptor), which reads the resource table D_800482E0
        (each entry says where the resource starts in the ROM, and whether it is packed)
        and the size table D_800482E4 (each resource's size once unpacked)
    if the resource is packed:
        borrow a temporary block of memory (allocateHeap)
        on PC: ask the port for the unpacked bytes first (port_res_read)
        if the port did not have them:
            copy the packed bytes from the ROM into the temporary block (readRomSynchronousChunks)
            unpack them into "buf" (decompressLzss)
        give the temporary block back (releaseHeapBlock)
    else:
        on PC: ask the port for the bytes first (port_res_read)
        if the port did not have them: copy the bytes from the ROM straight into "buf"
    on PC: tell the port the resource is now in memory (port_res_loaded)
    write the resource's description (where it came from, its size) into "out"
```

File: `source/src/main/func_80003684.c`.

### func_80008810: gets the animations ready for a match (address 0x80008810)

Reads every animation's two counts once, loads one more resource, and sets up the four animation streams.

```
func_80008810():
    if D_80030830 is set (a flag: "the animation counts are not read yet"):
        borrow 4 bytes (allocateHeap)
        for each of the 4017 animations, resource ids 0xE39 to 0x1DE9 (n = 0 to 4016):
            find where it starts in the ROM (lookupResourceDescriptor)
            read its first 4 bytes straight from the ROM (readRomSynchronousChunks), not through the loader
            keep its two 16-bit counts in D_8006A2B0[n] (on PC: turned into the PC's byte order)
            then a call to a small helper that reads the count back; its answer is not used
        give the 4 bytes back; clear D_80030830
    load resource 0x20F whole into a new block, D_8007BD38 (func_80003684)
        (what resource 0x20F holds: not traced yet)
    for each of the 4 animation streams i = 0 to 3:
        borrow 0x6200 bytes for its buffer, D_800485A0[i]
        reset its record D_800706A8[i]: no animation, no frame, its message queues made
        clear its rows in D_800485B0 (to -1) and D_800485D0 (to 0)
    make 19 move-only matrices in D_80074EC0 from the pairs of numbers in D_800307C0 (guTranslateF)
        (what they are for: not traced yet)
    get the cartridge's handle for streaming (osCartRomInit) into D_8004859C
    D_8006E440 = 1   (not traced yet)
```

`D_8006A2B0` holds 4 bytes per animation; its second half (`D_8006A2B2`) is the animation's frame count.

File: `source/src/main/func_80008810.c`.

### func_800084AC: reads the animations' counts (address 0x800084AC)

Does the same as the first part of `func_80008810`. Nothing the boot reaches calls it, so the port does not compile it.

```
func_800084AC():
    if D_80030830 is set:
        for each of the 4017 animations, resource ids 0xE39 on:
            read its first 4 bytes straight from the ROM
            keep its two 16-bit counts in D_8006A2B0 and D_8006A2B2
            call the same small helper as func_80008810
        clear D_80030830
```

File: `source/src/main/func_800084AC.c`.

### func_800E2400: old name of tryStartBarricadeSearch (address 0x800E2400, overlay 2)

The same function under its old name. It starts a wrestler's search at the barricade (state 0x7D) when the move fits.

```
func_800E2400 = tryStartBarricadeSearch(arg0, arg1, arg2, arg3):    arg0 is the wrestler's record
    if the record's flags at +0x20 have 0x100,
       and (arg2 & 8) is not 0,
       and arg3 does not have both 0x2000 and 0x800:
        if the direction's entry in the mask table D_800E3CEE shares a bit with (arg1 & arg3):
            pick a reaction value and store it at +0x3E (adding 0x2000 for values 1 and 3 when arg3 has 0x2000)
            start state 0x7D, the search at the barricade
            return 1
    return 0
```

File: `source/src/code_800DE9C0/tryStartBarricadeSearch.c`.

### func_800B64EC: finds an entry of a pack (address 0x800B64EC, overlay 1)

Gives the address of entry `i` of a pack, or the pack itself when `i` is out of range.

```
func_800B64EC(a, i):    a is the pack, i the entry number
    n = the pack's first 4 bytes, put together in reverse order (0x28 entries count as 0x28000000)
    if i < 0 or i >= n: return a
    on PC: offset = the 32-bit word at a + 4 + 4 * i, read big-endian (READ_BE32)
    on N64: offset = the same word, read as a plain number
    return a + offset
```

File: `source/src/code_80090000/func_800B64EC.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `CMakeLists.txt` | `TD_DECOMP_DIR`, the checks that set `TD_GAME_CODE`, `td_game_code`, `td_game`, `td_game_all` and the file list. |
| `CMakePresets.json` | The presets, among them `windows-clang-relwithdebinfo`, `asan`, `order` and `trace`. |
| `src/game_extern.h` | Read before each game file when Clang compiles it. |
| `src/game_check.c` | Stops the build if `src/game.h` and `port.h` disagree. |
| `src/rom.c` | `rom_find`: where the program and the tests look for the ROM. |
| `cmake/patches/libultraship/0009-...` | Fast3D decodes a cached texture again when its bytes change. |
| `source/include/port.h` | The game's side of the PC code. |
| `source/port/game_files.txt` | The boot's file list, for builds without the ROM. |
| `source/tools/port_filelist.py` | Works out the boot's file list. |
| `source/docs/port.md` | How the N64 and PC sides of the decompilation fit together. |
| `src/game.h` | The port's side of the same functions. |
| `src/port.c` | `port_fatal`, `port_res_read`, `port_res_loaded` and their hooks. |
| `src/slots.c` | The handle table. |
| `src/game_heap.c` | The game's heap on the PC. |
| `src/game_sdk.c`, `src/game_sdk.h` | The SDK stand-ins, `port_present`, `port_gfx_submit`, the save memory and the hooks. |
| `src/resources.c` | `res_init`, `res_load`, `res_shutdown`. |
| `src/audio/sound_bank.c`, `src/audio/vadpcm.c` | The sound banks and the ADPCM decoder. |
| `src/audio/synth.c`, `src/audio/synth.h` | The synthesizer. |
| `src/audio/music.c`, `src/audio/music.h` | The music player. |
| `src/audio/sound.c`, `src/audio/sound_output.cpp` | The sound's start-up (reverb, pan gains, filter from the ROM) and its output to the device. |
| `tests/test_slots.c`, `tests/test_sound_bank.c`, `tests/test_synth.c`, `tests/test_music.c` | The tests of these parts. |
| `source/port/game_vars.tsv` | The map of the game's variables. |
| `source/tools/port_data.py` | Writes the map from the game files' types. |
| `tools/game_vars.py` | Turns the map into `game_vars.c`, `game_functions.c` and `game_vars_link.txt` in the build folder. |
| `src/game_vars.h` | The table types (`GameVar`, `GameVarOwn`, `GameVarFill`, `GameVarGfx`) and `game_vars_load`. |
| `src/game_vars.c` | Fills the variables, builds tables and display lists, `port_overlay_of`, `port_overlay_load`. |
| `src/res_convert.c` | Turns loaded resources into the PC's byte order. |
| `tests/game_vars/main.c` | The check. |
| `tools/res_digest.py` | A second reader of the resources, with the same conversion. |
| `src/main.c` | The options `--res`, `--extract` and `--archive`, and the choice of the player's launch. |
| `src/rom.c`, `src/rom.h` | Finds, loads and checks the ROM; `port_rom_read`, the only way the game reads the ROM, with its guard. |
| `src/archive.h` | What the archive holds, and its two functions. |
| `src/archive_write.c` | Writes the archive from the ROM. |
| `src/archive_read.cpp` | Opens the archive and builds the ROM image. |
| `src/first_launch.h`, `src/first_launch.cpp` | The player's launch: finds the archive or the ROM, writes the archive. |
| `tests/rom_loader/main.c` | The tests `rom_loader` and `rom_loader_detects_change`. |
| `tests/archive_check/main.c` | The tests `archive_check`, `archive_check_detects_change` and `archive_check_guard`. |
| `tests/first_launch/check.py` | The test `first_launch`. |
| `source/src/main/func_80003684.c` | The game's loader. |
| `source/src/main/decompressLzss.c` | The game's LZSS decompressor. |
