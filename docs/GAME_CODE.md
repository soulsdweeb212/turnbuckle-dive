# Game code

Turnbuckle Dive runs the game's own code: the C of the WCW/nWo Revenge decompilation, compiled for the PC. This page
explains where that C comes from, how it is compiled, what the port provides to it, how it is tested, and how to step
through it in a debugger.

So far the game code in the port is the game's ROM loader, the functions that read resources (textures, models,
animations and the rest of the game's data) out of the ROM and unpack the compressed ones, and the functions that turn
a model, an effect sprite or a picture into display lists, which the asset viewer draws ([VIEWER.md](VIEWER.md)).
Besides those, the build compiles every game file of the match, without linking them yet ("Every file of the developer
program", below).

## Where the game's C comes from

The game's C is in the decompilation, a separate repository whose files also build the original N64 ROM, byte for
byte. This repository keeps no copy of them: CMake compiles them in place, from the decompilation's folder, so a change
made there is in the next build here.

The PC code that the game's C needs is on the decompilation's branch `port-groundwork`, which starts it with the file
`include/port.h`; the decompilation's other branches do not have it. The decompilation's folder is the CMake setting
`TD_DECOMP_DIR`. By default it is the folder `source` next to this repository's folder:

```
projects/
  source/            the decompilation (the build uses its include/ and src/ folders, and its baserom.z64)
  turnbuckle-dive/   this repository
```

To get it there, from the folder that holds `turnbuckle-dive` (`projects` above):

```
git clone --branch port-groundwork https://github.com/soulsdweeb212/wcw-nwo-revenge.git source
```

A decompilation that is already there, on another branch, switches with `git checkout port-groundwork`, run in its
folder. Your ROM goes in that folder as `baserom.z64`: the decompilation's own build reads it there, and
`turnbuckle-dive` and the tests look for it there when they are given no ROM.

For a decompilation somewhere else, give its folder the first time a build folder is configured, from this
repository's folder:

```
cmake --preset debug -DTD_DECOMP_DIR=/path/to/the/decompilation
```

The build folder remembers it, so later configures and builds use it too, and the program and the tests then look for
the ROM as `baserom.z64` in that folder.

Configure prints one line that says whether the build includes game code, for example:

```
-- Game code: compiled from /home/you/projects/source
-- Game code: not built (no decompilation in /home/you/projects/source; set TD_DECOMP_DIR to its folder)
-- Game code: not built (/home/you/projects/source has no include/port.h, the start of the game's PC code: check out the decompilation's port-groundwork branch)
-- Game code: not built (the game's C needs GCC or Clang, and this is Visual Studio's own compiler, cl; the preset windows-clang-relwithdebinfo uses its clang-cl)
-- Game code: not built (/home/you/projects/source has no port/game_vars.tsv, the map of the game's variables: update the decompilation's port-groundwork branch)
-- Game code: not built (no Python 3, which writes the C of the game's variables)
```

A build without game code still works: `turnbuckle-dive` only checks the ROM, and the tests that need game code are
left out. CI builds this way, because it has no copy of the decompilation. So does Visual Studio's own compiler, cl,
because the game's C uses options and extensions of GCC and Clang. On Windows the game is built with clang-cl instead
(the preset `windows-clang-relwithdebinfo`): Clang with Visual Studio's options, libraries and linker. It compiles the
game's C with exactly the settings it gets on Linux, and the C++ too (CMake allows only one of the two compilers in a
build). Visual Studio installs clang-cl with
the component "C++ Clang Compiler for Windows" (Visual Studio Installer, Modify, Individual components); VS Code uses
whichever of the two the preset names.

## How it is compiled

The game's C was written for the N64's compiler, KMC GCC 2.7.2. The function `td_game_code` in `CMakeLists.txt`
gives every game file the same settings, each with a comment that says why. In short:

- `TARGET_PC` selects the PC version of the code. Where the PC needs different code, a decompilation file has it in an
  `#ifdef TARGET_PC` block, and the N64 code stays as it was in the `#else` branch. The decompilation's
  `include/port.h` and `docs/port.md` explain how the two fit together.
- `-std=gnu17`, `-fno-strict-aliasing`, `-fwrapv`, `-fsigned-char` and `-ffp-contract=off` make GCC and Clang treat the
  code the way the N64's compiler did, so that it computes the same results.
- The `-Werror=...` options stop the build on code that would cut a 64-bit pointer down to the N64's 32 bits.
- `-ftrivial-auto-var-init=zero` starts every local variable as zero, so a function that reads one before it sets it
  gives the same result on every run ("The same match every time", below).
- In a Debug build, `-g3` puts the game's macros into the debug information, so a debugger knows names such as
  `WR_FLAG_LEGAL`. In the asan preset, two of UndefinedBehaviorSanitizer's checks are off for game files
  ("The developer match", below, and `td_game_code` say why).

Game files do not get the warnings of `td_strict`, which the port's own code is compiled with: they are the
decompilation's code, written to match the N64 ROM, and the `-Werror=...` options pick out the problems that matter on
a 64-bit PC. A Debug build compiles game files with debug information and no optimisation, like the port's own code,
so a debugger can step through them line by line.

The game files are in the library `td_game`. Every file in it goes into each program that uses game code, even a file
that nothing calls yet (CMake links `td_game` with `WHOLE_ARCHIVE`), so the link names everything that a game file
needs and the build does not have. Today the files are the ROM loader, from the decompilation's `src/main`:

| File | What it does |
|---|---|
| `initializeAssetSizeTable.c` | At boot, reads the resource table from ROM and works out each resource's size. |
| `lookupResourceDescriptor.c` | Gives a resource's place in ROM, its size once loaded, and whether it is compressed. |
| `func_80003684.c` | Loads one resource into memory: unpacks it if it is compressed, else copies it. |
| `decompressLzss.c` | The game's LZSS decompressor, which unpacks a compressed resource. |
| `readRomSynchronousChunks.c` | Reads bytes from ROM: a DMA transfer on the N64, a copy from the ROM in memory here. |

and the functions that build display lists for a model, an effect sprite or a picture, from `src/main` and, the last
two, from overlay 1 (`src/code_80090000`):

| File | What it does |
|---|---|
| `func_8000486C.c` | Turns a mesh's 8-byte vertices into the 16-byte vertices (`Vtx`) the N64 draws. |
| `buildVertexDisplayList.c` | Writes a mesh's triangle list. |
| `buildObjectDisplayListTail.c` | Writes the material list of a mesh without a texture. |
| `buildCiTextureDisplayList.c` | Writes the material list of a mesh with a texture, which loads its texels. |
| `func_80004E08.c` | Loads a texture and its palette into a display record. |
| `convertRgba16ToGrayscale.c` | Turns a palette into grey levels, when the game's grayscale switch is on. |
| `func_8000670C.c` | Loads an effect sprite's texture and palette. |
| `func_80007920.c` | Fills in one vertex (`Vtx`), such as the corners of the effect sprites' square. |
| `buildCi4TextureDisplayList.c` | Writes an effect sprite's render state and the commands that load its texels. |
| `func_80096A6C.c` | Writes the commands that load one tile of a picture. |
| `func_80096D8C.c` | Draws a picture as tiles, each a texture rectangle. |

and the game's two heap functions, `allocateHeap.c` and `releaseHeapBlock.c` from `src/main`, which on PC hand the work
to the port (`port_heap_alloc`, below).

These write 16-byte commands that hold whole pointers, and the record they fill has a 64-bit layout: the
decompilation's `docs/port.md` explains how.

Fast3D, LibUltraShip's renderer, keeps every texture it has decoded, filed under the addresses of its texels and
palette. The game loads new textures and palettes into buffers it already has (`func_80004E08` and `func_8000670C`
keep a buffer when the new resource fits in it) and changes palettes where they are (`convertRgba16ToGrayscale`).
So each cached texture also keeps a fingerprint of the bytes it was decoded from, and Fast3D decodes it again when
they have changed (`cmake/patches/libultraship/0009-…`); the port does not have to tell it. The viewer still drops
the textures after freeing a subject.

## What the port provides to the game

The game's C calls a few functions that the port provides. The decompilation's `include/port.h` declares them for the
game's side; this repository's `src/game.h` declares the same functions for the port's side.

- `port_rom_read` (`src/rom.c`) copies bytes of the user's ROM, which the program has checked and keeps in memory. A
  read that does not lie wholly inside the ROM stops the program with a message.
- `port_fatal` (`src/port.c`) prints a message and stops the program, where the N64 would hang or crash.
- `port_res_loaded` (`src/port.c`) is called by the game's loader each time a whole resource is in memory.
- `port_ptr_to_slot` and `port_slot_to_ptr` (`src/slots.c`), which port.h's `PTR_TO_SLOT` and `SLOT_TO_PTR` call, are
  the handle table. Some of the game's records keep their N64 layout on the PC, because many game files reach their
  fields at N64 offsets, so each address they hold has only 4 bytes, too few for a 64-bit pointer. Such a field holds
  a 32-bit handle instead, a number that the table turns back into the address (the decompilation's `docs/port.md`
  says which fields). The table's rules:
  - The same address always gets the same handle, for the whole run, and a handle is never given back. When the game
    frees a heap block and later gets the same address again, the old handle names the new block, as the N64's old
    address would.
  - `NULL` is handle 0, and handle 0 is `NULL`.
  - `port_slot_to_ptr` of a number the table never gave out stops the program, so a handle field that holds a raw
    value or a cut pointer stops there instead of being followed.
  - The table holds 2^20 handles (`PORT_SLOT_CAP` in `src/game.h`), 0 included; one more stops the program. A match
    is expected to use about 1400. `port_slot_count()` says how many it has given out, for the tests and for checks.
  - The game's main thread and its render thread both use it. Giving out a handle takes a lock; reading one does not,
    because the array of addresses never moves and each entry is written before its handle is given out. A handle that
    one thread stores in a plain field of a game record and another reads there can arrive before its entry can be
    seen (on ARM64 processors), so a reader that finds an empty entry takes the lock and looks again before it stops
    the program.

- `port_heap_alloc` and `port_heap_free` (`src/game_heap.c`) are the game's heap on PC: `allocateHeap` and
  `releaseHeapBlock` call them. The game's own heap cannot run on a 64-bit PC, because its block header grows from 16
  to 24 bytes while its code counts 16-byte units; the file explains it. A block is allocated with `calloc`, so it
  starts as zeros, as the N64's heap does, and its size is rounded up to whole 16-byte units, as the game rounds it:
  the menus draw their text pictures in strips that read a few bytes into that rounding. AddressSanitizer catches an
  access past the rounded block.

The N64 SDK functions that the developer program's files call are in `src/game_sdk.c` (its comment explains each
group). The game runs on one thread, its own: the N64's render thread, audio thread and scheduler do not run. The
game's three frame hand-offs (`func_80002BC0`, `func_80002C0C`, `func_80002C74`), which on the N64 send a message to
the render thread and wait for its answer, call `port_present` instead (the decompilation's `port.h`). The "hardware"
finishes at once: a cartridge read (`osEPiStartDma`) copies the bytes from the ROM and posts its message before it
returns, and a controller read does the same, so a game function that waits for such a message always finds it.
Message queues keep the N64's 0x18 bytes and 4-byte messages; a wait on an empty queue that nothing could fill stops
the program with a message instead of hanging. Controllers read what the program running the game gives through
`game_sdk_set` (`src/game_sdk.h`). Sound is the port's own, in `src/audio/` (docs/DECISIONS.md, D9). It reads the game's
two sound banks from the ROM into PC records (`sound_bank.c`: the music's 54 samples and the effects' 147, each with
its loop, ADPCM codebook and tuning) and decodes the N64's ADPCM samples (`vadpcm.c`); the test `sound_bank` checks
both against the ROM. `turnbuckle-dive --sound-dump DIR` writes every sample to DIR as a WAV file, at the game's output
rate of 28800 Hz, with `samples.txt` listing them; a sample has no pitch of its own (the music library plays it at
each note's pitch), so the files are for checking the decoding by ear, not the music.

The synthesizer (`src/audio/synth.c`) does on the CPU what the N64's audio library and its audio microcode do: 24
voices, each streaming one sample from the ROM a frame at a time and round its loop, at a pitch, with a volume, a pan
and a reverb send. It follows the N64 closely, because the port's sound was compared with the original's, sample by
sample ("Comparing the sound with the original", below), and each difference found was traced to what the N64 does:

- Reading between samples: the microcode's four-point filter, whose 64 rows of weights are in the ROM. Its window
  trails the samples read by four, so a sample is heard about three samples after it is read, and even at the
  sample's own pitch it mixes in the neighbours a little, which softens the highest sounds.
- Volume: the volume a voice is given is squared, and the left and right levels move to new values in straight lines,
  a step every 8 samples, over a ramp of whole sub-frames (a frame's ramp, 480 samples, becomes 552). Changes reach a
  voice in groups at sub-frame boundaries, and a change that follows another in the same group, or that comes at the
  start of an audio frame, finds the levels already at their target: so a note whose pan or pitch changes with its
  volume starts at once rather than fading in. Starting a sample keeps the voice's levels; stopping a voice sets its
  level to almost nothing. (`SynthLevels` in `src/audio/synth.h` says it in full.)
- Timing: a change is heard from the sub-frame boundary nearest to its time. The N64 makes its sound in audio frames
  of 552 or 368 samples, the length chosen at each video frame by how much its audio interface still has to play; the
  synthesizer has a model of that choice (`next_frame_length`).
- Mixing: whole numbers with 15 fractional bits, rounded, each voice added into 16-bit sums that saturate as it is
  added, as the N64's do; the voices from the last to the first.
- The reverb is the game's "big room", read from the ROM: one delay line that the sound sent to the reverb is written
  into, as (left + right) x 0.707, read and written back at two places by each of four sections (two all-pass
  filters, one with output, and a comb with a low-pass filter feeding back into the start). Its output joins both
  sides.

It makes stereo sound at 28800 Hz in sub-frames of 184 samples, and calls the music player (when there is one) at the
sub-frame boundary nearest to its time. At each game frame `port_present` hands the sound device as much as it wants
(`src/audio/sound_output.cpp`, through LibUltraShip's audio player, opened at 28800 Hz). Where a loop starts, the
sample keeps the decoded frame that holds the loop's start, so the stream goes on from inside that frame. The test
`synth` checks it against the decoded samples: through the filter at pitch 1, no seam at a loop, the right length at
other pitches, the pan, the reverb and the player's timing. The F1 menu's Debug, Sound Test window plays any sample at
a note, volume, pan and reverb send. All of it costs about 1% of one CPU core.

The music player (`src/audio/music.c`) does what the game's music library (libmus) does, and the game's calls to that
library (`src/game_sdk.c`: MusStartSong, MusBankStartEffect2, MusHandleStop and the rest) go to it. The synthesizer
calls it 60 times a second. It has 24 channels, channel i playing on voice i; a song takes one for each of its lines, an
effect one (and an effect may start a second half of itself, which answers to the first's handle). Each frame every
channel's clock moves on by its tempo, the channel reads the notes and commands that have come due, and its envelope,
vibrato, wobble, pan sweep, portamento and pitch bend set the voice's pitch, volume and pan. Songs are read where the
game loaded them (big-endian, as in the ROM), and effects from the game's effect table in the ROM. How each part
behaves is written up in the decompilation's notes (`notes/sound_player_sequencer.md`, `notes/sound_player_voices.md`).
In a run without a window, or with a pad script or a replay, sound is off and the library's functions answer as if
nothing played, so that such runs go the same every time (the game asks whether its music still plays before it
starts the next song). The test `music` checks the player; `turnbuckle-dive --music-dump DIR` writes each song, played
by it, to DIR as a WAV file, for listening and for comparing with the original.

`src/game_check.c` keeps the two headers in step: it is compiled with the game's settings and includes both
`include/port.h` and `src/game.h`, so the build stops with an error if they ever declare a function or the resource
descriptor differently. `td_game` depends on it, so this also holds when only one program is built.

`src/resources.c` is the port's code that calls the game's loader, for the program and the tests. `res_init` first
fills the game's variables of main and of overlay 1's data from the ROM (next section).

## The game's variables

The game's files read and write about 1,250 variables of the N64's data and BSS sections (`D_8007E228`, the wrestlers
`D_800F9D10`, the tables of overlay 2, ...). The port defines all of them, and fills those the N64 starts from the ROM
from your ROM when the game starts, so the repository holds none of the game's bytes.

**The map.** The decompilation's `port/game_vars.tsv` lists every variable with its N64 address, its N64 section, its
storage on PC, its size and its byte order. Its tool `tools/port_data.py` writes it from the game files' own types (the
decompilation's `docs/port.md`, "The game's variables", says how), and the file is committed there.

**The C.** When CMake configures, `tools/game_vars.py` turns the map into `game_vars.c` in the build folder (CMake
runs it again when the map or the tool changes). `td_game_vars` compiles it with `src/game_vars.c`, which fills the
variables. Storage on PC is of two kinds:

- *Block.* Each N64 section of main is one array of PC memory (`td_main_data`, `td_main_bss`), and the overlays'
  sections share one more (`td_overlays`), by N64 address: on the N64 overlay 1's BSS lies where overlay 2's code,
  data and BSS lie, only one overlay is loaded at a time, and loading one fills or zeroes its own sections. Each
  variable that holds no address is a name for its N64 address in its array. Such a variable's
  type is laid out the same on both machines, so its neighbours are where they were on the N64: a record read through a
  label inside it (`D_8007E280` is `D_8007E228` + 0x58), arrays read as one, and the buffer that `func_80001260` finds
  by rounding `D_8007FC4F`'s address all work as on the N64. C cannot name the middle of an array, so `game_vars.c`
  sets these names in assembly (`.set D_8007E280, td_main_bss + 0x...`).
- *Own.* A variable whose type holds an address is bigger on PC, so it gets its own array, as many bytes as its PC type.
  Code reaches it only by its own name (the decompilation's `docs/port.md`, "Shared records on PC").
- *Display lists.* A display list that lies ready-made in the ROM's data (most are overlay 1's: the menus' frames and
  boxes) gets its own array too, 16 bytes per command, which holds its PC copy (`GameVarGfx` in `src/game_vars.h`). A
  list that starts inside another (`D_800C5D48`, the last two commands of `D_800C5D10`) is a name for the PC command
  of the same number in that array.

**Alignment.** A block variable starts where its N64 address puts it, so it is aligned as on the N64, often to 8
bytes or fewer. Clang takes any array of 16 bytes or more to start at a multiple of 16, even one it only declares, and
copies such arrays with SSE instructions that stop the program when that is not so: the first Windows test build
stopped in the game's controller read, which copies `D_80048320[4]` into `D_80048338[4]` (24 bytes at 0x80048338).
So when Clang compiles a game file (clang-cl on Windows), `src/game_extern.h` comes before it and gives every `extern`
declaration `__attribute__((aligned(1)))`: Clang then assumes nothing about where a game variable starts and uses
the unaligned forms of those instructions. A game file defines no variable of its own, so this moves none. GCC
assumes no more than an array's element type needs, and does not read that file.

One variable with storage of its own gets zeroed bytes before it (`tools/game_vars.py`, `GUARD_BEFORE`): the
wrestlers, `D_800F9D10`. The game uses -1 for "no wrestler" and reads fields of `D_800F9D10[-1]` where it then does
not use them; on PC those reads find one record of zeros. `game_vars.c` names it in its tables by its place after the
guard and never declares it, so the debug information gives it only the type the game's files give it, `Wrestler`,
which gdb shows ("Debugging the match"). Declared there as bytes too, it was a matter of chance which of the two
types gdb took.

A few names the port provides itself (`tools/game_vars.py`, `PORT`): `osTvType` (1, NTSC), the three framebuffers, and
the address of the RSP's boot code. Some game files still call functions by an old name, which the N64 link keeps as
a second name of the function (`func_800E2400` is `tryStartBarricadeSearch`). Only the linker can give a function a second
name, so `game_vars.py` also writes `game_vars_link.txt`, the linker options (`--defsym`) that do it, which CMake adds
to the programs that link every game file.

**Filling.** `game_vars_load(overlay)` (`src/game_vars.h`) starts the variables of main (0) or of overlay 1 or 2 as the
N64 does when it loads that code: it copies each of its data sections from the ROM, then turns each 2-, 4- or 8-byte
value into the PC's byte order by reversing its bytes, as the map's swap patterns say; its BSS and own storage go back
to zeros. Loading an overlay again starts its variables afresh, as on the N64. The game's own loader,
`func_80000700`, does this on PC: the boot loop hands it an entry of the overlay table `D_80036E30` (the ROM range of
an overlay's code and data), `port_overlay_of` finds which overlay that range holds (the one whose data section's ROM
offset lies in it), and `port_overlay_load` loads its variables. Both overlays' code is compiled into the program, so
`func_8000082C` then calls the entry of that overlay by its PC name (`func_80090000` for overlay 1,
`func_80090000_ovl2` for overlay 2: on the N64 both are the code at 0x80090000).

**Address tables.** 24 variables that hold addresses are started by the N64 from the ROM: the tables of handlers
`D_800E2FF0` and `D_800E3660`, the wrestler name tables, the tables of animation data and others. Many of them hold
addresses of further tables, down to three levels. The map describes each of them, and each array or record their
addresses reach (357 in all), as a list of fields: where each field is in the N64 element and in the PC element, and
whether it is a value, an address or a function. After the sections, `game_vars_load` builds each table in its PC
layout from its N64 bytes in the ROM: a value is turned into the PC's byte order, and an address into the PC address
of what it names (`game_vars_address`): another table, a variable the port provides (the framebuffers), a display
list's PC copy, or the place in a section's block. An address of the overlays' area names what lies there for the
overlay whose table holds it. The data that the addresses point at is turned into the PC's byte order like the variables
(the map's "data" lines). A function address becomes the PC function (`game_vars_function`). The functions the tables
hold are listed in `game_functions.c`, which `tools/game_vars.py` also writes; it names game functions, so it is the
library `td_game_functions`, which only programs that link every game file use, and such a program hands the list
over with `game_vars_use_functions` before it loads overlay 2. The viewer and `rom_loader` never load overlay 2.

**Display lists.** Last, `game_vars_load` builds the PC copy of each display list of the overlay's sections from its
N64 commands in the ROM (`build_gfx` in `src/game_vars.c`). An N64 command is two 32-bit words, most significant byte
first; the PC's is two 64-bit words, LUS's `Gfx`, in the PC's byte order. Each word is widened, and the second word
of the four commands that hold an address (`G_VTX` vertices, `G_DL` another list, `G_SETTIMG` a texture or palette,
`G_MOVEMEM` the viewport) becomes the PC address of what it names, so a list that calls another calls its PC copy.
The decompilation's tool has checked every command of every list before it wrote the map: it knows each command, and
each address is the KSEG0 or physical address of data the ROM fills. The vertices and the viewport are turned into the
PC's byte order like any variable; textures and palettes keep the N64's, which is the order LUS reads them in.

**The check.** The test `game_vars` (`tests/game_vars/main.c`) is linked from every game file of the developer program,
the variables and the SDK stand-ins, so it builds only when no game file uses a name the port lacks. It then fills the
variables and compares each section with the ROM: each value read as a PC integer must equal the ROM's bytes read
big-endian, and every other byte must equal the ROM's. Then every address and function field of every address table:
each must hold what its N64 word names, found by a plain search of its own, so each entry of the handler tables is the
function the N64 calls there. Then every command of every display list's PC copy: its first word must be the
N64 command's, its second too unless it is an address, which must be what the address names, and a `G_DL` must lead to
a command of a PC copy. It checks that `port_overlay_of` finds overlays 1 and 2 from the two entries of the ROM's
overlay table, and that loading overlay 2 again starts it afresh.
`game_vars_detects_change` runs it with one value left in the N64's byte order, and passes only if the check fails,
which shows that the comparison really looks at the values. Both need the ROM and are skipped without it.

## Resources in the PC's byte order

Resources come from the ROM in the N64's byte order, most significant byte first; a PC puts the least significant
byte first. Where the game's code reads a resource's 16-, 32- or 64-bit values as plain integers, they must be in the
PC's order, so `port_res_loaded` (`src/port.c`), which the game's loader calls once for each resource it loads, turns
them around (`res_convert`, `src/res_convert.c`): each value of the kinds of resource that need it, once, as the
resource arrives. Meshes, textures and palettes stay in the N64's order, because the game's display-list code and
LibUltraShip's renderer read them so.

So far that is the three resources of each character, which sit in the resource table as triples from id 0x12B to
0x20E: its profile (64 bytes: bytes, then five 16-bit animation ids, five 16-bit character ids and a 64-bit set of
ability bits), its move table (32-bit words) and its animation list (16-bit ids); and resource 0x126, the move table
every wrestler shares (32-bit words). `src/res_convert.c` says where each layout was read from. `tools/res_digest.py` makes the same conversion, so the `rom_loader` test checks it.

The menus' packs stay in the N64's order too. A pack is one resource that holds several pictures or pieces of a mesh:
a 32-bit count, a 32-bit offset for each entry, then the entries. The menus reach every entry through one function,
`func_800B64EC`, so instead of a conversion by resource id, that function reads the offset big-endian on PC, and so
does the code that copies a mesh's vertices out of a pack (`func_800936DC`), field by field. The N64 builds a pack's
count from its four bytes in reverse order, which makes 0x28 entries count as 0x28000000; leaving the pack as it is
keeps that number the same on PC.

The menus' pictures are converted by their content rather than their id. A picture starts with a 16-byte header:
"TEX" and a zero byte, its width and height (16-bit), its bits per texel (a byte, 4 or 8), a byte, its number of
colours (16-bit, 16 or 256) and four zero bytes; its palette and texels follow and stay as they are. The menus read
the three 16-bit numbers as plain integers in some thirty functions, so `res_convert` turns those three around in a
resource that is a picture (resources 0x3 to 0x125) and in each entry of a pack that is a picture. The pack's own
count and offsets stay in the N64's order. Read the other way, a picture 128 texels wide counts as 32768, and the
menus build display lists that make the renderer read far past the picture.

## The developer match

`turnbuckle-dive --dev-match` starts the game straight into a match, without the menus (`src/dev/dev_match.c`). It does
what the N64 does before a match, in the same order: the game's variables of main start from the ROM and overlay 2's
are loaded; the four calls that open the boot loop (graphics, audio, controllers, the table of resource sizes);
`func_8002B750`, which builds the wrestlers' name table; the settings the menus write for an exhibition match (Sting
against Hollywood Hogan, both played by the CPU, arena 0, a 5-minute limit, run-ins off); then overlay 2's entry,
`func_80090000_ovl2`, which runs the match and returns when it ends. When the results screen waits for a button, it
presses A on controller 1. It needs the build with every game file of the developer program (`td_game_all`, below).

```
./build/debug/turnbuckle-dive --dev-match
```

`--battle-royal` plays a battle royal instead: Sting, Hollywood Hogan, Giant and Ultimo Dragon, each on their own, all
four played by the CPU (with `--players 1`, Sting on controller 1). It writes what a run of the menus to a battle royal
(Special Match, Battle Royal) writes, as the debugger showed it at the match's start: match type 3, the battle royal's
flag (0x400) and no team bits, all four slots in the match, no count-out but the rule that a wrestler thrown over the
top rope is out, run-ins off, and the menus' own records of the four slots. `--time-limit 10` gives it ten minutes.
The frames a match may take before it counts as hung grow with its limit (the game's clock runs at 30 frames a second).

```
./build/debug/turnbuckle-dive --dev-match --headless --battle-royal --time-limit 10
```

### The memory check

Every 300 frames the developer match reads how much memory the program holds (`src/dev/dev_memory.c`): the heap, the
bytes that malloc and new have handed out and not had back (on Linux what the C library says, or AddressSanitizer in
the asan preset; on Windows the busy blocks of the process's heap), and the program's resident memory. In the order
preset the byte-order check's own records are left out (`order_check_own_bytes`): the check takes a record of 320 KiB
for each 64 KiB of memory the game first writes to and keeps it to the end, so a second match that writes to new places
would otherwise look like a leak. A headless run
adds the heap to its line every 300 frames, and at the end says how long its frames took and how the heap went: one
minute into the match, when the match has loaded what it starts with, at the end, and at most. In a headless run the
heap must not hold more than 256 KiB above its value one minute in, or the match fails: memory taken again and again
and never given back is a leak. LeakSanitizer (the asan preset) finds memory that nothing points to any more when the
program ends; this check also finds memory the program still points to but keeps taking, such as a list that grows at
every frame, and it works on Windows too. A match in the window only reports the heap once a minute, since the
window's menus take memory as they open. `--leak-per-frame BYTES` allocates that much at every frame and never frees
it, to show that the check catches a leak (the test `dev_match_detects_leak`).

### The picture

The window shows the match as the game draws it. On the N64 a render thread builds each frame's display lists and
gives them to the graphics chip; on PC nothing runs beside the game, so at each frame's hand-off (`port_present`, in
`src/game_sdk.c`) the port calls `port_render_frame`, the PC version of that thread's loop (in the decompilation's
`func_80002CC4.c`). It builds the frame's lists with the game's own functions, and the game sends each finished list
to `port_gfx_submit`, which copies its commands into one list for the whole frame. The window then has Fast3D,
LibUltraShip's renderer, draw that list (`src/dev/inspector.cpp`). `--dump-frame` writes one frame's list to a file
([TESTING.md](TESTING.md), "Seeing the drawing commands").

Fast3D decodes each texture once and keeps it; a texture whose bytes the game changes is decoded again (see "How it
is compiled" above, and LibUltraShip patch 0009). While the match is paused, the window draws the same
frame's list again at each of its own frames.

### The monitors

Some screens show the game's own picture on a screen inside the picture: the big screen behind the menus from the
arena select to the rules, and the screens of the entrance sets of Souled Out, Bash at the Beach and Halloween Havoc,
which show the wrestlers walking out. The N64 draws each frame into one of three framebuffers in memory, 480 x 240
pixels of RGBA16, in turn (the decompilation's `D_8002EEB0` holds their addresses; `func_80002CC4` takes them in
turn). A monitor is a grid of 6 x 12 squares, each with a texture that `func_80091718` loads from the framebuffer the
frame before was drawn into (the menus keep its address in `D_800E9F80`, from the frame record, in `func_800C5214`);
the squares' texture coordinates run over the whole 480 x 240 picture, so together they show all of it. The menus'
full-screen flash and fade (`emitFullscreenOverlay99908`) load the same framebuffer whole.

Fast3D draws on the graphics card and never writes those framebuffers, so without help the monitors would show what
the game cleared them to. After Fast3D has drawn a frame whose list loads a texture from a framebuffer, the window
(`src/screen_copy.h`, called from `src/dev/inspector.cpp`) copies the picture it drew into the framebuffer that frame
was drawn into, as the N64 keeps it: 480 x 240, RGBA16 with the biggest byte first, and the alpha bit set (on the N64
that bit is the pixel's coverage, full wherever the frame drew; the monitors blend by it). The next frame's monitor
then loads it with the game's own commands, unchanged. With OpenGL, Fast3D shrinks the picture into a framebuffer of
its own of 480 x 240 on the graphics card, and that is read back; with Direct3D 11, the read-back shrinks Fast3D's game
picture itself. These are the renderer's own copy and read-back, the ones behind LibUltraShip's `G_COPYFB` and
`G_READFB` commands. The monitors' last squares load one row (240) and one column (480) more than the picture has, which on the
N64 are the first bytes of what follows the framebuffer in memory: the next framebuffer, or the 0x400 free bytes before
the heap. So the port gives each framebuffer 0x400 more bytes, and the copy puts the picture's first row there, as the
next framebuffer has a picture of a frame or two before. The copy is made while frames read a framebuffer and for two seconds after the
last one did, so a monitor that comes back into view finds a fresh picture; at other times the window reads nothing
back. Only the first frame of a monitor's first appearance shows an older picture. With anti-aliasing, Fast3D's
framebuffer holds several samples a pixel, which cannot be shrunk or read back, so the copy is made from the finished
picture Fast3D makes of it. On Direct3D 11 a picture that ends in the window itself (a window exactly the picture's
shape, at an internal resolution of 100 %) cannot be read back, and the monitors keep their last picture. The test `screen_copy` checks how a frame's list is read for this.

### The Match Inspector

The Match Inspector (`src/dev/inspector.cpp`) is a window over the picture, hidden at first; F5 shows and hides it. It
has a table of the four wrestlers (character, state and its name, step, animation and frame, position, heading,
health, spirit, who holds whom, opponent) and a map of the ring from above, with each wrestler as a dot and a line
where it faces. Above them are the frame, the match frame (`D_800E2FAC`), the phase (setup, intro, fight, ending,
results) and the random seed. The match runs at the N64's speed, 30 frames a second.

Beside the map are the draw groups, one switch each. The game files each object of the scene under a group, and
hiding a group shows what it holds: 0 the arena (crowd, stage, signs), 3 the ring posts and turnbuckles, 4 the
wrestlers and ropes, 5 the HUD, 6 the ring mat. A switch takes effect from the next frame (F7 shows it while paused),
and changes only the picture: while the port builds a frame, the objects of a hidden group have their hide bit set,
and right after it their group is put back, so the game's own code never sees it (the wrestler log stays the same).
Under "Draw order (depth sort)" is the list of the scene's work blocks in the order the game sorts them, farthest
first, with each one's group, kind (a mesh or a display list, 2D or not), sort key and distance. The match draws
without a depth buffer, so that order alone decides which object covers which.

- F6 pauses and resumes the match, F7 runs one frame and pauses, F8 slows it down (each frame shown 1, 2, 4 or 8 times).
  The same buttons are in the window, and the console (F1, Debug, Console) takes `pause`, `step 10` and `slowmo 4`.
- F1 shows the menu bar, with three menus, as Ship of Harkinian has them: the program's own settings, what the port adds
  to the game, and the debugging tools. Its Settings menu opens the Input Editor (the controls), and its Graphics
  submenu holds the graphics settings (below, "The graphics settings"). Its Enhancements menu lists its two submenus
  first, then the windows it opens: the Costume Colours (below, "The Costume Colours"), Extra Characters (below, "Extra
  Characters"), the Profile Move Editor (below, "The Profile Move Editor") and the Sound Player (below, "The Sound
  Player"). Its Boot submenu chooses how the game starts (below, "The splash screen"), and its Championship submenu sets
  the number of matches in a championship run for every title (1 to 9; the original game's 9, saved in the settings file
  as `gChampionshipMatches`): the game reads it when a run starts (`port_championship_matches`, `src/game_sdk.c`), and a
  shorter run leaves out the first contenders and still ends with the title match. Its "Cruiserweight: all groups" box
  (`gCruiserweightAllGroups`; off, as in the original game) lets a wrestler of any group enter the Cruiserweight title:
  its character select shows the 9 pages the other titles show in place of its own two (`docs/CHARACTERS.md`, "The
  groups"), while its 8 contenders are still drawn from its list of 14 cruiserweights (`port_cruiserweight_all_groups`).
  Its "Extended pool" box (`gChampionshipExtendedPool`; off, as in the original game) lets a U.S., World or TV title run
  also draw the EWF and DAW wrestlers (the game's made-up promotions, which every one of those titles leaves out), the
  seven the game unlocks (Curt Hennig, Kidman, Meng, Barbarian, Roddy Piper, Kanyon, Wrath) once unlocked, for a title
  that leaves them out, and the characters in Extra Characters' places that have in-ring wrestling move profiles (not a
  manager or valet that plays its own profile). It lets a Cruiserweight run also draw the EWF and DAW wrestlers, and a
  Tag Team run eight EWF and DAW teams: AKI man & THQ man (AKI man in his second costume), Executioner & Dr. Frank,
  Jekel & Maya Inca Boy, Shogun & Executioner, Shogun & Dr. Frank, Hawk Hana & Han Zo Mon, Dake Ken & Brickowski, Kim
  Chee & Ming Chee. The added get the chances of one group: each run the port picks as many of them as an average group
  of the title's own contenders (or teams) has, and only those can be drawn, so a run has about one of them, as it has
  about one of each group; the picked teams never share a wrestler. The port does it without changing the game's code:
  it points each title at a copy of its list (the U.S., World and TV titles' list of who is left out, less the picked;
  the Cruiserweight's contenders and the Tag Team's teams, with the picked added), hands the picked characters of the
  places to the draw through `port_extra_number`, and puts THQ man's costume on when the draw is done
  (`src/championship_draw.c`; `src/championship_draw.h` explains the game's draw). The game's shuffle (`guRandom`, two
  values a swap, as many swaps as it has to draw from) changes nothing when 8, 16, 32 or 64 are left to draw from:
  `guRandom`'s values, taken modulo such a number, repeat with that period, so it makes the same swaps twice and each
  undoes itself, and the run meets the first 8 in the game's order every time: in a Tag Team run whose player's two
  wrestlers are a team of the list, all unlocked (16 teams left), or a U.S. title run with one of the seven still locked
  and 32 left; and where it does shuffle, some contenders come up more often than others. Its "Fix opponent shuffle" box
  (`gChampionshipShuffleFix`; off, as in the original game) fixes it: when the game has drawn a run's opponents, the
  port draws them again from the same wrestlers or teams, fairly with its own random numbers (from
  `port_championship_matches`, which the draw asks last), and the game's own random numbers go on as without it. The
  Extended pool has the fix on too, since it changes how many there are to draw from: while the pool is on, the box
  shows ticked and greyed, and the player's own choice is kept for when it is off. A run draws its 8 opponents once,
  when it starts, so both boxes, ticked during a run, take effect from the next run. Without a window (`--headless`, the
  tests) a run has 9 matches, the Cruiserweight title keeps its own pages, the pool is the original's and so is the
  draw. Its Debug menu opens the Match Inspector, the Player Console (below, "The Player Console"), the Move Viewer
  (below, "The Move Viewer"), the Sound Test and LibUltraShip's Console, Stats and Gfx Debugger. At the bar's right-hand
  end, Quit closes the window and ends the program, and Reset starts the program again with the same options, so the
  game boots afresh (as the Boot setting says), as after a console's reset button (Ctrl+R and the console's `reset` do
  the same). The game cannot be started over inside the program: its boot loop never returns, and its variables have
  changed since the ROM filled them. While the bar shows, the mouse cursor stays visible; otherwise it hides a few
  seconds after the mouse last moved, except under a debugger, where it always stays visible (stopped at a breakpoint,
  the program runs no frames that could show it again), and under WSL. Under WSL the window opens on WSLg's Wayland
  display: on its X11 display no cursor shows over the window (`src/context.cpp`; setting `SDL_VIDEO_DRIVER=x11` chooses
  X11 anyway). The Gfx Debugger's Debug button holds the match on its current frame and lists the frame's commands as a
  tree; clicking one draws the frame only up to it. Resume Game lets the match go on.
- Closing the window ends the program.

The inspector only reads the game's records, through `src/dev/dev_records.c`, which is compiled with the game's
settings. It runs inside the game's frame hand-off, on the game's thread, while the game waits, so the two never clash.

### The Sound Player

The Sound Player (`src/dev/sound_player.cpp`; F1, Enhancements, Sound Player) plays any of the game's songs, sound
effects and menu sounds while the game runs, each with a Play button in one of three tabs. It plays them with the game's
own sound functions, those its screens call (`src/dev/sound_player_game.c`, compiled with the game's settings), so they
go through the game's code and then the port's music player just as the game's own do:

- Songs, by the game's song number (1 to 21, with the resource each is kept in, from the song table `D_80030D0C`):
  started with `func_8000E55C`, the function the menus and the match call at every frame with the song they want. It
  fades out the song playing (over the frames the Fade slider sets), and once that is quiet the next call loads the new
  song into the game's song buffer and starts it. While it plays, the game's own song calls wait; when the game goes on
  to another screen (another menu, between the menus and the match, or a screen that asks for another song, which the
  game's `func_8000E55C` reports through `port_song_asked`), the player's song fades out and the new screen plays its
  own, as from the main menu into Championship.
- Sound effects, by number in the effect table (those the table has), with `func_800032A4` at a volume (128 plays the
  effect as written), as a match starts them (`playEntitySound`).
- Menu sounds, by the ids the menus use (0x401 to 0x42B, each with the effect it plays), with `func_8000DEE4`, as the
  menus play them.

Songs and effects are listed in the order they are stored in the ROM (the songs are resources 0x210 to 0x224, in that
order; the effects' streams are not quite in the order of their numbers), each with a category, and a filter shows one
category. A song is BGM (a match's, the title screen's idle demo, the ending credits, or a title win's), menu BGM,
entrance music, unused (song 21, which the game never asks for) or misc. (song 18, which plays in a scene after a
championship match that has not been identified); its row says where it plays, and whether that was heard in a run of
the game or only read from the code that asks for songs (`func_800ABE60` for the menus, `func_800BCD30` for the scenes
around a match, `func_800AF978` for the match's song). There are no wrestlers' own themes: every entrance plays song 16
or 17, by the order the wrestlers come out. Outside Championship a match's song is one of 1 to 6, chosen by a match
setting; in Championship, match n of the run plays song n, so the title match plays song 9. An effect is a menu sound
when one of the menus' ids plays it (effects 90 to 132), and a sound otherwise.

The game's screens ask for their own song at every frame, so a song started for the player would be faded out at once.
While the player has a song, the game's own song calls therefore wait (`game_sdk_hold_songs`, `src/game_sdk.c`): its
calls that would start a song or stop the player's are let through and do nothing. When the player's song is stopped
or comes to its end, the songs go back to the game, and the screen starts its own again at its next call. The Music
volume slider is the game's own music volume (`func_80003418`; the game sets 127 at boot).

Sound is on only in the developer boot's window (`--dev-boot`) without a pad script or a pad file to replay (above,
"What the port provides to the game"); in other runs the window says so. The Sound Test beside it plays the sound
banks' raw samples on the synthesizer alone, at a chosen note; the grey "info" box at its top says so when hovered.

### The Player Console

The Player Console (`src/dev/player_console.cpp`; F1, Debug, Player Console) shows each player of the match live, as
the game holds it, and logs what changes. Its table has one row per player:

- the game's own name for the character, from the game's function `buildWrestlerNameRecord` (with the costume the game
  loaded, which is what makes Glacier's alternate costumes "Mortis");
- the character id as the game stores it (`0xBNN`), split into its bank and its entry in the bank;
- where the player stands, from the game's zone flags: in the ring, on the apron or on the floor (two at once while
  climbing in or diving out);
- the position, the side of the ring, the animation id (a resource id) with its frame and length, and the action state.

"Memory" shows where the ids sit: each wrestler record's N64 address (`D_800F9D10` + slot × 0x3B0) and PC address,
the character id's offset in it (+0x002) and its N64 address, and the slot's entry of the game's character table
`D_8006A2A4`.

The log adds a line, with the match frame and the player's position, each time:

- the game's own `func_800D427C` starts an animation: the decompilation calls the port's `port_anim_started` from it
  on PC (its `include/port.h`), with the new and the replaced animation id and the caller's mode;
- an animation id changes without that function (about 20 places in the game set it themselves), found at the end of
  the frame and marked "set directly";
- a player's zone changes (entering or leaving the ring).

Filters pick the kinds of line and the players; Copy puts the shown lines on the clipboard, and Save writes them to
`player_console.txt` beside the program. The log keeps its last 5000 lines, and only the lines in view are drawn. The
console only reads the game's records and functions (`src/dev/dev_records.c`, `dev_players_*`), in the game's frame
hand-off, as the Match Inspector does.

### Where the moves are

A wrestler's moves are not in the game code's read-only data. They are in the ROM's resource archive: each profile (the
set of resources a wrestler fights with; several characters can share one) is three resources in a row, a profile, a
move table and an animation list, from 0x12B to 0x20E (`src/res_convert.c`), and the move table is LZSS-compressed in
the ROM. Unpacked, it holds 279 entries of 0x18 bytes, six 32-bit words each. When a wrestler starts a move, the game
unpacks one entry into the wrestler's `WrMove` (`func_800A7C40` and `unpackMoveRecord` in the decompilation;
`include/wrestler.h` names the fields, and `src/dev/move_fields.h` lists them with what each does where the
decompilation has shown it). Only the small tables that say which entry is which are in the game code's data:
`D_80030570` (ROM 0x31170) gives each entry's first animation in the animation list, and `D_800E3C20` (ROM 0xD70C0)
the entries of the twelve grapple moves (`func_800D00FC` picks one by the grapple's strength, the A button and the
pad's direction bits). The characters that fight with each profile are in `D_80038A64` (a bank, then an entry plus
one: Benoit is profile 0x137, character 0x0009). Resource 0x126 is one more move table, of 60 entries, that is no one
wrestler's: the moves every wrestler shares. The Move Viewer (below) shows the profiles' tables, and the Profile Move
Editor (below) changes one of them.

### The Move Viewer

The Move Viewer (`src/dev/move_viewer.cpp` and `src/dev/move_viewer_game.c`; F1, Debug, Move Viewer) plays the moves of
a wrestler's profile on two stand-in wrestlers, in a small scene of the window's own. It works on any screen of the
game (the title, the menus, a match, the game paused) and changes nothing in the game: the game plays on exactly as it
would with the window closed (see "How it stays apart from the game" below).

The stand-ins are always AKI man (character 0x601) and THQ man (the same character in his second costume), because who
plays a move does not change it: the profile does. A profile is the set of resources that holds a wrestler's moves (see
"Where the moves are"), and several characters can share one. Choose a profile from the list at the top, or step through
the 76 profiles with the two arrows beside it. Each profile in the list shows the characters that fight with it, those
with a name first; one the game has no name for shows its character id (0x1C7 shows 0x20A, a character that no menu
offers). The edited move profiles show as the Profile Move Editor made them, whether they are on or off (below, "The
Profile Move Editor"), loaded again after each change, and the text about an entry copied from another profile says
which one; the viewer only shows them. The entry chosen stays when the profile changes, so one move can be watched profile after profile; when a profile
has no animation for that entry, the window says so and shows no picture.

**The list.** It has the move table's 279 entries, with the kind of move each one is and what it is. Without "All
moves" it lists only the grapples, strikes, turnbuckle moves and dives that the chosen profile has: an entry the
profile's move table leaves empty (six zero words) is left out even where the animation list has animations for it.
"All moves" lists every entry: counters and reversals, taunts, holds, entries the game never starts. There an entry
with no move is grey but can still be chosen, to see its animations, and one with no animation cannot be chosen. Which
entry is which kind (the table `kEntries`) comes from the game code that starts each one, named in the table's
comments: `D_800E3C20` and `func_800D00FC` for the grapples, `func_800C5440` and `func_800C5A28` for the strikes,
`func_800DBB80` for the moves from the top turnbuckle, and so on. Two kinds of profile differ: nine whose B grapples
make a combo (the profile's flag at +0x38, bit 0), where 0x021, 0x026 and 0x02B are combo hits and two entries after
each is the last hit, and thirteen that do not grapple at all (bit 1 or 41: managers, valets and the like), whose
entries 0 to 6 are strikes. A label ending in "?" gives the likely meaning of an entry whose code has not been followed
step by step. The directions are the pad's bits that the game adds to a move (0x800 up, 0x400 down, 0x200 left,
0x100 right).

**Names.** The game has no names for its moves, but it gives each move a number of its own, its move id: the entry's
`nameId` (`src/dev/move_fields.h`), the same in every profile that has the move. The same entry holds different moves in
different profiles, and one move can be in several entries, so a name goes by the move id, not the entry: given once, it
shows wherever the move is. Under the text about the entry, "Move" shows the move id of the entry shown, with a field
for its name. The Profile Move Editor has the same field for each move it lists (below, "The Profile Move Editor"): a
name given in either window shows in both. "Move information", under the controls, has a field for notes, the entries of
every profile that hold the move (choosing one shows it), and the move's values in this profile's table as the game
unpacks them when the move starts (`src/dev/move_fields.h`, which says what each value does where the decompilation has
shown it). The values are shown, not changed. The list shows a move's name before what the entry is, and the filter
finds names too. The names and notes are kept in `td-move-info.json`, beside the settings file
(`src/dev/move_info.cpp`), written when a field is left:

```json
{
  "moves": {
    "0x2BB": { "name": "the name you give it", "notes": "anything you want to keep about it" }
  }
}
```

The file can also be changed by hand while the game runs: the viewer reads it again within a second of a change. It
keeps any other key the file has as it is, and leaves out a move left with nothing in it. When the file cannot be read
(a comma out of place, say), the window says so, shows no names and never writes the file, so that nothing in it is
lost. The file holds only the user's own text; deleting it takes every name away. The test `move_info`
(`tests/move_info/main.cpp`) checks the file's reading and writing.

**What the two play.** An entry's animations are its part of the profile's animation list: `D_80030570` gives each
entry's first value in the list, and the game's animation id is the list's value plus 0x110B. In
a grapple, a counter, a hold (entries 0x0EF to 0x10F), a grapple of an opponent on the turnbuckle (0x078 and 0x079)
and the four entries beside the specials (0x03B, 0x03C, 0x042 and 0x043), the animations come in pairs, one for each
wrestler: the first stand-in plays the first, third, fifth ... and the second stand-in the second, fourth, sixth ...,
a pair at a time (the decompilation's `notes/move_viewer/slots_notes.md`, "The exact rule"). Every other entry (a
strike, a taunt, a dive, a move from the top turnbuckle) is one wrestler's: only the first stand-in is shown, and each
of its animations is one step of the move. Before an entry is chosen, and after Stop, the first stand-in stands in the
profile's pose of the menus (entry 0x0BB).

Two kinds of entry play differently in the game than step after step. In a hold, the steps after the first are its
endings: the holder's code (`func_800CBE28`) plays the hold, then one ending, the second step unless the hold ends
otherwise (the third and fourth come with other signals between the two), and the held one's code (`func_800CA758`)
plays the ending that goes with it; the text about the entry says so. A double team (0x08A to 0x08C) has three animations, one
for each of three wrestlers: the first two play together, the two who team up, side by side; the third (it seems the
one they team up on) plays alone as the next step.

**Where the second one stands.** In a move between two wrestlers the game puts the two in a set place against each
other, and the place belongs to the move: the same move id puts the two in the same place, whichever profile has it,
within a unit or two. The viewer puts the stand-ins where the game does, from a table measured in matches,
`src/dev/move_places.inc`, which `tools/move_places.py` makes:

- It plays 414 matches of up to 10 minutes with the developer match, without a window: the computer plays every
  wrestler profile against others, alone and in battle royals, and in some matches against the random pad bot, which
  tries moves the computer seldom picks. Each match's wrestler log is measured and deleted at once.
- In each log it finds every step of a paired move (one wrestler starts the first, third ... animation of an entry, and
  another starts the one after it within 3 frames) and notes where the second one's root is from the first one's (the
  root is the point the game poses a wrestler from, its position): ahead along the way the first one faces, aside,
  which way the second one faces, and how much higher it stands. It takes them at the last of frames 0, 4, 8 and 14 of
  the step that both still play. The two keep their place through a step, except in a few moves where the game slides
  one of them into place during the first frames (catching a runner, the counters to strikes), and the place they
  slide to is the one their animations are made for.
- The table has, for each move id and step that the matches played, the median of its steps, and for each entry and
  step, the median of its moves.

The viewer takes the place of the move shown in the step shown; for a step the matches did not see, the latest step
before it that they saw; for a move no match played, the median of the entry's moves, then that of another entry of
the same kind (the reversals of one grapple, say); and for an entry no match played at all (among them the grapples of
an opponent on the turnbuckle, 0x078 and 0x079), the older estimates from the hips (`EstimatedPlace`). The matches saw
the second step of most holds and seldom the others, its other endings; that is right for them too, because neither
wrestler's code moves its root (`func_800D427C` with mode 0 and 6) when an ending starts, so every ending starts where
the hold has put the two. The run of 2026-12-04 measured
12,663 steps; its table has 620 steps of moves, and the moves it played are those of 82 % of the profiles' grapple
entries, 94 % of their holds and 69 % of their counters. "Second wrestler's place", under the controls, says where the
place shown comes from, and moves the second one: ahead, aside, which way it faces, how much higher, and whether its
hips or its root go to that place. "As the game places it" puts it back. It is not saved: the next step starts from the
game's place again.

To make the table again, after a change to the game's code that could move the wrestlers, build the debug preset and
run, from the repository folder, `python3 tools/move_places.py ROM build/debug/turnbuckle-dive` (about six minutes; the
tool's first lines say more). It writes `src/dev/move_places.inc`.

**Playing.** The viewer counts the frames itself, one frame of the animation for each frame of the game at the normal
speed (30 a second), so it plays the same on every screen, with the game paused too. Pause and Play stop and go on;
Start goes back to the first frame of the first step; the two arrows go one frame back or on, and pause; Stop goes back
to the pose of the menus. Speed plays at a half, a quarter or an eighth. "Each animation in turn" (on at first) plays
an entry's steps one after another; off, the step shown plays again and again. The Frame slider shows any frame of the
step. "Keep in place" (on at first) keeps the first stand-in's hips over the middle of the picture: many moves carry a
wrestler across the ring and out of the picture, so both stand-ins are moved back by as much as the animation has
carried the first one, which keeps the two where they are to each other. Up and down are left as the animation has
them. An animation is stored so that each frame is worked out from the one before it, so to show frame 20 the game's
`poseEntityAtAnimFrame` goes through frames 0 to 19 first, and going back starts again from frame 0.

**View.** It sets the camera. Turn goes round the two (0 looks from the side, square to the way the first one faces
when the step starts); Tilt is how far above the floor the camera looks down from; Distance is how far away it is;
Height is how high above the floor the point it looks at is (between the two stand-ins' hips at the start of the
step); Field of view is how much it takes in, top to bottom. "As at first" puts them back: from the side, 10 degrees
up, 400 away, a height of 95 and 45 degrees.

The settings file keeps the window's choices, so it comes back as it was: `gMoveViewer.Profile`, `Entry`, `AllMoves`,
`Speed`, `InTurn`, `InPlace`, `ViewTurn`, `ViewTilt`, `ViewDistance`, `ViewHeight` and `ViewFov`, and
`gMoveViewerShown` for whether the window is open.

**How it stays apart from the game.** The stand-ins are built, posed, lit and drawn by the game's own code, the same
functions that build and pose the wrestlers in the menus. That code keeps everything it uses in main's variables (the
decompilation's `src/main`): the wrestler slots, the pool of work blocks, the animation streams, the camera, the
picture's lists and so on. So the viewer keeps a whole copy of main's variables of its own, about 400 KB (the ranges
`game_var_sections` gives for overlay 0; see "The game's variables"). To make a picture, it puts the game's variables
aside, puts its own in their place, calls the game's functions, and then puts its own away and the game's back. The
game is waiting all the while: the viewer runs at the end of a game frame, when the window draws it, on the game's own
thread.

Some of what the game's code touches belongs to the port rather than to main's variables, so while the viewer's copy is
in, these switches of the port are on:

- Memory: the game's heap (`allocateHeap`) gives memory the viewer owns (`port_heap_divert`, `src/game_heap.c`). The
  viewer never gives that memory back to the system, so no address it has used can later be the game's.
- Handles: on PC the game keeps 32-bit numbers where the N64 kept addresses, and the port hands out a number, a
  handle, for each PC address that needs one (`src/slots.c`), counting up from 1 in the order they are asked for. If
  the viewer's handles were counted the same way, the game's next handle would get a different number than without the
  viewer. So the viewer's handles are counted down from the top of the table (`port_slots_from_top`) and kept in an
  index of their own, which only the viewer's code looks in: the game's handles keep their numbers, and the game is
  never given one of the viewer's.
- Graphics: the game's code hands each finished list of drawing commands to the port as a graphics task; the viewer's
  go to the viewer's own list, not into the game's frame (`port_gfx_divert`, `src/game_sdk.c`).
- Loads: the viewer loads the profile's move table and animation list, the stand-ins' models and textures, and once,
  for "Move information", the move tables of all 76 profiles, with the game's loader, but they are not counted as the
  game's loads (`port_res_quiet`, `src/port.c`), so the developer
  match's resource log and load count are what they would be without the viewer.
- The game trace, in the trace build, notes nothing (`game_trace_pause`; `docs/TESTING.md`, "The game trace"). The
  viewer's own file is compiled there without the trace's call at the start of each function (`CMakeLists.txt`), so
  a run's trace holds the same functions, calls and frames with the window open as without it.

**How the copy is made.** The first time the window needs a picture, the viewer makes its copy the way the game makes
its own when it starts: main's variables as the game starts them (`game_vars_load(0)`), with three values taken from
the game's, which the viewer only reads (the resource tables `D_800482E0` and `D_800482E4`, and the segment-1 block
`D_8007E228`). Then come the steps of the game's start-up that the scene needs: the render-list records, the task
buffers and the pool of work blocks, from the viewer's memory; `func_80001260` for the counters; `func_80008810` for the
animations, with their sounds then turned off; `func_8002B750` for the costume records, which the game builds the first
time its menus need them (the viewer's hold the default costumes); and `func_8000C91C` for slots 0 and 1, the two
stand-ins, as the menus start their scene. Each stand-in is given its character as the character select does: the
costume's record (`func_8002B7E0`), `func_8000CFD4`, then the textures (`func_8000C1B8` with 1, then 0).

**A picture.** Each stand-in is posed (`poseEntityAtAnimFrame`), its shadow is laid on the floor (`func_8000CD18`) and
its vertices are lit (`func_800018C4`) by a light high above the camera's side. Then the camera is set
(`setCameraView`), the work blocks are sorted (`func_80001EA8`), and the port builds the picture's lists from the
viewer's frame record, as it does for the game's frame (`port_render_frame`). Fast3D reads the matrices, vertices and
textures a list names from memory only when it draws the list, which is after the viewer has put the game's variables
back. So the viewer goes through the picture's lists first and points every address that names one of main's
variables (the camera's matrix, for one) at the same place in its own copy, which keeps the viewer's values until the
next picture; a list of the game's that holds such an address is copied, and the copy is used. Odd addresses are
segment addresses, which Fast3D works out itself, and are left alone.

**The window.** In each window frame, after the GUI is drawn and before Fast3D runs the game's frame (`DrawWindowFrame`
in `src/dev/inspector.cpp`), the viewer gives Fast3D a short list to run in place of the game's frame: the game's frame
first, as it is, then `G_SETFB` (draw into a framebuffer of the viewer's own, 480 by 240 as the game's picture), the
viewer's picture, and `G_RESETFB` (back to the window). The window shows that framebuffer as an image, at 4:3 as the
game's picture is shown. A new picture is made only when something has changed (the frame, the entry, the profile, the
place or the view). The monitors, the frame dumps and the Gfx Debugger still see the game's frame alone.

**The checks.** A debug build checks after every pass that it changed nothing of the game's: main's variables must come
back byte for byte, and the overlays' (the menus' or the match's) must not change at all; otherwise the program stops
and names the section and the offset that changed. To check a whole run, play the same match twice, once with
`gMoveViewerShown` 1 in the settings file and once with 0 (`turnbuckle-dive --dev-match --seed 7 --time-limit 1
--wr-log on.txt`, then the same with `off.txt`): the two wrestler logs are the same byte for byte, and so are two
`--res-log` files. The order build (`TD_ORDER_CHECK`; `docs/TESTING.md`, "The byte-order check") has no Move Viewer,
and the window says so: its check follows the widths the game's code writes in memory, and the viewer's copying is not
game code, so the check would take the viewer's values for the game's.

### The Costume Colours

The Costume Colours window (`src/dev/costume_colours.cpp`; F1, Enhancements, Costume Colours) gives a wrestler's costume
any colour, picked on a colour wheel, in place of the colours the game's Costume Change menu offers. The game colours a
costume by its palettes: each body part's palette marks some of its colours with a key, green for colour 1 and blue for
colour 2, and `func_8000B884` replaces each marked colour with a shade of the colour the menu chose (one of 15 rows of
16 shades, lightest first, in the game's colour table, resource 0xA51), or leaves it as painted. So colour 1 is not one
piece of the costume but every part the costume's artist marked green, which differs from costume to costume: Sting's
colour 1 is his tights and colour 2 a red trim on two parts, while his face paint is not marked and keeps its colour;
Hollywood Hogan's colour 1 is his tights and colour 2 their white lettering.

On PC, `func_8000B884` first asks the port for the wrestler's own colour (`port_costume_ramp`, `src/game_sdk.c`). The
port turns it into 16 shades shaped as the game's own rows: shade 7 is the colour itself, the lighter shades go toward
white by 7% a step and the darker ones toward black by 1/16 a step (averages of the game's 13 coloured rows). A marked
colour takes the shade of its key, as from the game's row. The palettes hold 15-bit colours (RGBA5551), so a picked
colour is rounded to 5 bits a component.

The window lists the wrestlers the game has loaded, in a match or a menu that shows them, by player and character id.
For each of the costume's two colours (a colour the costume has no marks for is greyed out, as in the game's menu) it
shows the colour as painted and a checkbox: ticked, the wrestler takes your colour, which starts as the painted one;
click its swatch for the colour wheel. A change shows at once: the window has the wrestler's palettes coloured again
(`dev_records_recolour`, as `func_8000BB40` does when the game's menu changes a colour), and Fast3D decodes the textures
again because their palettes changed (LibUltraShip patch 0009). The colour is the wrestler's, in every costume and
every match, and is kept in the settings file as `gCostumeColour1_001` and `gCostumeColour2_001` (for character
0x001), 0xRRGGBB; unticking removes it. The game's own save is left alone, so the original game's Costume Change choice
comes back when you untick.

### Extra Characters

The Extra Characters window (`src/dev/extra_characters_window.cpp`; F1, Enhancements, Extra Characters) puts characters
the game has but never offers on its character select: up to 4 under the wrestlers of nWo Red, 3 under EWF and 3 under
DAW. A page shows nine wrestlers at most, and these three pages have room (5, 6 and 6) and no wrestler to unlock, so a
character there never takes the place of one the player unlocks. The window offers 25 characters
([CHARACTERS.md](CHARACTERS.md)):

- 0x20A, a big wrestler with Sting's white-face head, who has no name in the game: here Giant-Stinger, 6'7", 300 lbs.;
- the eight managers and the five valets;
- eleven wrestlers with no name in the game, who wrestle with Sting's profile, moves and animations (0x006, 0x102,
  0x103, 0x104, 0x109, 0x10A, 0x10C, 0x20B, 0x30A, 0x402 and 0x906). They are called "Unnamed" and their id until you
  name them.

Five managers and valets are stand-ins: their name entries in the game's data name someone they do not show. 0x806
Ted Debisas and 0x807 James Bandenderg wear Vincent's head, 0x903 Jackreen is the intro's Sting in white face paint and a
trench coat, 0x904 Sister Sherri is Sting (his heads, profile, moves and animations), and 0x905 Woman is the intro's
truck driver. The window puts a * after their names wherever it lists them, and says who each one is (in a note under
its name, and when the pointer rests on it in a list): `extra_stand_in` in `src/extra_characters.c`. They keep the
game's names, but for the truck driver, whose default name is Trucker. Turnbuckle Dive 0.2.0 saved its name as the
game's `<Woman>` in `td-extra-characters.json` when the player changed anything about it; when the window reads that
name from the file it gives Trucker instead, with the costume names that came from it (`extra_saved_name`), so the
player never needs to know. A name the player gave a costume stays.

Its checkbox turns the places on or off; off, every page is the original's. Each of the ten places has a list to pick
its character, or none. A character can have one place, and a page's places fill from the top. The settings file keeps
the choices: `gExtraCharacters.Enabled`, and `gExtraCharacters.Place1` to `Place10`, the character id in each place (0
for none): places 1 to 4 are on nWo Red, 5 to 7 on EWF and 8 to 10 on DAW.

For each character in a place the window edits:

- **Name**, as the game writes its names: the long name is the text without its marks, and the short name, which the
  menus show where room is short, is the text between `<` and `>`. "Giant-<Stinger>" gives "Giant-Stinger" and
  "Stinger". Text between `{` and `}` goes into the short name only. A long name holds up to 24 characters and a short
  one up to 10, from the game's font (space to ~).
- **Height** and **Weight**, as the game writes them (`6'7"`, `300lbs.`), up to 8 characters each.
- **Move Profile**, for a manager or valet: the wrestler whose profile, moves and animations it wrestles with. Its own
  profile marks it as a ringside companion (CHARACTERS.md): it starts on the floor, cannot grapple, and the computer
  takes it back out of the ring. By default it borrows from the first wrestler it manages in the game (Jimmy Hart
  borrows Meng's), or from Sting when it manages no one. It keeps its own look, name and sounds. While the edited
  move profiles are on, the list starts with each one you changed (a move given, a name, or another profile to start
  from), by the name given to it (below, "The Profile Move Editor"); one turned off, or left unchanged, is not listed,
  and a character given it goes back to its default moves.
- **Head Model**: the character whose head it wears, any wrestler on the pages, a manager or a valet: the face, the
  hair and the neck, and the skin tone the head gives the body ([CHARACTERS.md](CHARACTERS.md), "The heads"). It wears
  that head wherever the game builds its 3D model while it has a place: the select screen, the Costume Change menu, a
  match, ringside and the intro. The Costume Change menu then offers that character's heads (its "Mask"), so each
  costume can wear any of them. Only the 3D model changes: the select screen's picture stays the character's own. A
  model already on screen keeps its old head until the game builds it again.

A manager in a place wrestles wherever it is a player: picked, drawn as an opponent, or running in. A singles match
also brings each wrestler's manager to ringside (Eric Bischoff with Hollywood Hogan, Jimmy Hart with Meng): one it
brings that way stays a manager, as in the original game.

The game's Costume Change menu works for these characters as for every wrestler: four costumes, each with its names and
colours. The game's save keeps costumes for the first 64 wrestler numbers only, and these characters have higher ones
(the managers 64 to 71, the valets 72 to 76, and the port's 77 to 88 for those with no name), so the port keeps their
costumes in its own file. It puts them back each time the game builds its costume records afresh (`func_8002BAB8`: the
first time the menus need them, and when the game makes a new save).

That file is `td-extra-characters.json`, beside the settings file (`src/dev/extra_file.cpp`; version 0.1.0 and those
before it called it `td-alt-wrestler.json`, and the port renames that file the first time it starts). Its
`characters` section holds an entry for each character you changed, or whose costumes the game changed, under its id
(`"0x20A"`): `name`, `height` and `weight` (left out for the defaults),
`movesFrom` (a character id; `"0x000"` for its own moves), `headFrom` (a character id; `"0x000"` for its own
head), and `costumes`, four of them, each with its long name
(`name`), short name (`short`) and `look`: the four values the save keeps of a costume, as 8 hexadecimal digits. A
name's byte past ~ (a symbol of the menu's keyboard, such as ♂) is written `\xHH`, and a backslash `\x5C`. Deleting
the file gives every character its defaults back. Its `profiles` section is the Profile Move Editor's (below,
"The Profile Move Editor"); each window writes only its own section and keeps the other as it is. The file holds
only your own text and choices, no data from the ROM.

A change takes effect between two of the game's frames while the menus run. During a match it waits until the match
ends, because a match looks the name entries up as it goes.

A character in a place is a wrestler like the others: with the Championship's "Extended pool" on, a U.S., World or TV
title run can draw it as a contender when it has an in-ring wrestling move profile (above, the F1 menu), a battle royal
can bring it in, and it can win a title. When a title is held by a character no page has any more (the setting turned
off, or its place given to another), the title goes back to its original holder, as a new save has it: when the save
loads, and when the setting changes.

How it works (`src/extra_characters.c`): each character in a place gets a name entry of the port's, and the page's name
table points at a list of the port's, the page's own entries followed by the extra ones, its count grown by as many.
With the setting off the table points at the game's own list again. Every game function that goes through the pages
sees them: the select screen and the battle royal's line-up. A character with no name
entry in the game gets a wrestler number of the port's, from 77 up: on PC the game's costume memory has room for 96
numbers instead of 80. The decompilation's `docs/port.md` ("What port.h provides") names the game functions that ask
the port: for a manager's moves, the contenders, costumes past the save's 64, and the titles.

Head Model needs no game function to ask: the character's entry in the game's head lists (`D_80032B44`) holds the other
character's list instead of its own, so every function that looks its heads up finds that one: `buildPlayerBodyParts`
the shapes, `func_8000C1B8` the pictures and palettes, the functions that set a player up the skin tone, and
`func_8000B41C` how many heads the Costume Change menu offers. The lists themselves are shared and stay as they are.
Any head fits any body: every look of every body type has an entry for each of the three skin tones (`func_8000C1B8`
reads it), and the largest head on the largest body takes 641 of the 700 vertices a player's model has room for
(`func_8000C91C`), against 627 for the game's own largest. When the setting changes, a player that wears the character
and whose head number the new list lacks takes the first head, as the game does when it sets a player up.

### The Profile Move Editor

The Profile Move Editor (`src/dev/profile_move_editor.cpp`; F1, Enhancements, Profile Move Editor) edits five of the
game's profiles, the edited move profiles (`src/move_set.h`). Each is played only by a character the original game
never puts in a match, one with no name or with the name of someone it does not show (above, "Extra Characters"), so
no wrestler of the game changes:

| Profile | Played by |
| :-- | :-- |
| 0x1C7 | 0x20A, Giant-Stinger (no name in the game) |
| 0x152 | 0x806, "Ted Debisas", a manager who wears Vincent's head |
| 0x131 | 0x807, "James Bandenderg", a manager who wears Vincent's head |
| 0x182 | 0x903, "Jackreen", the intro's Sting |
| 0x206 | 0x905, Trucker, the intro's truck driver |

The intro shows 0x903 and 0x905 and loads their profiles and animation lists (`func_800C33F4`), but does not take
their animations from them: with all five profiles replaced by another wrestler's whenever they loaded, the intro's
first run (6000 frames, a screenshot every 30) was the same to the pixel as without (checked 2026-12-06). It never
loads their move tables, and the other three profiles not at all. The eleven characters with no name and "Sister
Sherri" share Sting's profile, so they have none of their own to give.

**Use the edited move profiles** says whether the game gets them. It is off at first, so each can be made ready
first, and the settings file keeps it (`gProfileMoveEditor.Enabled`); off, the game plays the five profiles as it has
them.
(In version 0.2 only 0x1C7 could be edited, and its moves were given with no on/off: they now need it on.)
**Profile** picks the one to edit. Each has:

- a **Name**, which Extra Characters shows for it (below);
- **Starts from**: the wrestler's profile it starts from, its base: that profile's values (speed, class, abilities and
  run-ins, [PROFILES.md](PROFILES.md)), move table and animation list, which the moves given then change. All five
  start from Giant-Stinger's, 0x1C7 (0x1C7 from its own), and any other wrestler's can be chosen; choosing another
  keeps the moves given. The four others are managers' and valets' profiles: their own values mark a character that is
  no wrestler (ability mark `0x20000000000`, with `0x2` and a manager's or valet's stance), which keeps it outside the
  ring with no grapples ([PROFILES.md](PROFILES.md)). A base's values take their place, so a character that plays one
  wrestles in the ring as any wrestler, and those profiles are never offered as a base;
- its moves, as below.

Each entry of the move table that starts a move can be given the move another profile has in the same entry, or in
another entry of the same kind (below, "Which entry takes which move"): the window lists the grapples, strikes,
turnbuckle moves and dives, and with "All moves" the taunts, poses and counters as well. Each row shows the entry, what
it is (the Move Viewer's table, `src/dev/move_entries.h`), the move it holds now, with a field for its name and its
move id beside it, and under "From" where that move comes from: "Its own" (the base's), a profile with the characters
that fight with it, or that and the entry it comes from when it is another one. The list under "From" offers only the
moves the entry can take there: when the entry has others of its kind, each has a heading, the row's own entry first,
and the field at the top finds a profile, a move or an entry by what is typed. "Show" plays the entry in the Move
Viewer, which loads the profile again after each change and says which entries are copies; the viewer only shows, it
changes no move, and it shows the edited profiles even while they are off. The names are the Move Viewer's (above,
"Names"), kept by move id in `td-move-info.json`, so a name given in either window shows in both, and in every entry
that holds the move; each window takes its copy of a name again when the other changes it (`MoveInfoChanges`). "Put
every move back" gives every entry the base's move back. A change shows from the next match: the game loads a
wrestler's moves when a match starts (`loadPlayerResourceSet`).

Who plays an edited profile: its owner, wherever the game puts it (an Extra Characters place, or `--wrestlers`), and
any character in an Extra Characters place whose **Move Profile** names it. While the edited profiles are on, that
list starts with each one you changed, by its name (`move_set_offered`); off, or for one left unchanged, a character
given one wrestles with its default moves instead (`port_moves_from`, `src/extra_characters.c`).

Which entry takes which move (`kGroups` in `src/move_set.c`): the entries started in the same place and the same way,
told apart only by strength, button or direction, take each other's moves, from any profile. The game's own profiles
already have the same moves in different entries of most groups (checked in the ROM, 2026-12-05).

- Front grapples with reversals: weak B, strong A and strong B, each with or without up or down (0x003, 0x008, 0x00D,
  0x012, 0x017, 0x01C, 0x021, 0x026, 0x02B). Each comes with its four reversals, so the move's reversals come too.
- Front grapples, weak A (0x000, 0x001, 0x002): they have no reversal entries, so they take only each other's moves.
- Grapples from behind (0x03D to 0x040); catches of a running opponent (0x047, 0x04B, 0x04F, 0x053); grapples off the
  ropes (0x05A, 0x05F, 0x064, 0x069); across the ropes with the opponent on the apron (0x07C, 0x07D), and from the
  apron (0x080, 0x081).
- Strikes close (0x093, 0x094), far (0x095, 0x096), and at an opponent off the ropes (0x097, 0x098); strong strikes
  (0x09D, 0x09F) and running strikes (0x0A1, 0x0A3, 0x0A5), each with the counter done to it; strikes on a downed
  opponent, lying either way (0x0AF, 0x0B0).
- From the top rope onto a standing opponent, in the ring or to the floor (0x0D1, 0x0D8), and onto a downed one (0x0D5,
  0x0D9); running dives to the floor (0x0DA, 0x0DB); from the top rope onto an opponent a partner holds (0x0E8, 0x0E9).
- With "All moves": the reversals of grapples from behind (0x044, 0x045), catching a kick and following up (0x09B,
  0x09C), and the taunts, poses and victory (0x0BC, 0x0BD, 0x0BE, 0x0C3).
- Every other entry takes only the move of the same entry. A special takes only the same special of another profile:
  in front, from behind, catching a runner, off the ropes, off the top rope or from the apron (no move of the game is
  in two of them, and a special gives its move to no other entry). So do the grapples of a downed opponent (by side and
  which way it lies), a turnbuckle grapple in front or from behind, and the entries whose place or way no other shares.
- Two entries trade only when they have the same shape: as many entries in the move, each with as many animations
  (`move_set_fits`, from `D_80030570`).

What comes with a move (`src/move_set.c`):

- A move is a group of entries. After a front grapple come the four entries the receiver reverses it with (the
  receiver's profile picks one, `func_800A8D14`), before a catch comes its reach, after a strong strike the counter
  done to it, and so on. The whole group is copied, each entry with its animations from the source's animation list
  (`D_80030570` says where each entry's animations start, the same in every profile), the source's first entry into the
  first of the entry's own group, and so on.
- A move that leads into a hold names the hold (`unk3A7`: one of the hold entries 0x0EF to 0x10F). The hold comes too:
  into the same hold entry when the base does not need it, else into the first one it does not need, and the move's
  link is changed to name it. The base needs a hold entry that one of its own moves still leads into. Two given moves
  from one profile that lead into one hold share a single copy.
- Refused, with the reason shown in red: a move whose hold finds no free hold entry; any move of a manager's or a
  valet's profile, whose entries hold other moves; a strong B grapple of a profile whose B grapples make a combo, into
  any entry, and any move into a strong B grapple of a profile that starts from such a profile, as the game plays those
  B grapples as a combo; an entry the other profile leaves empty; the base's own move in the same entry, which is the
  move it has; a move of an entry the entry does not take (above), which only a file changed by hand can ask for.
- Nothing else of the move changes: its power, damage and the rest are the other profile's. A move that goes on into
  another one when it ends (`moveCode`) goes on into the base's move in the entry the game names, as it names an entry,
  not a move.

How it reaches the game: the game's loader calls `port_res_loaded` (`src/port.c`) with every resource it loads, and
for an edited profile's three resources (the profile P, its move table P + 1 and its animation list P + 2) the port
copies its own over what was loaded (`move_set_loaded`): the base's values, and the table and list built from the
base and the moves given. It does so only while the edited profiles are on, but for the Move Viewer's own loads,
which always get them. It builds them from the profiles' tables in the game's archive, without
running any of the game's code, so the changes work when the game runs from its archive, as in the player's launch;
the developer modes read the ROM and keep the game's profiles, unless given `--archive`. 0x1C7 with no move given is
not touched, and the game plays exactly as it would without the editor.

The edited profiles are kept in `td-extra-characters.json`, its `profiles` section (above, "Extra Characters"),
written at each change:

```json
{
  "profiles": {
    "0x1C7": { "moves": { "0x012": { "from": "0x137" }, "0x003": { "from": "0x137", "entry": "0x017" } } },
    "0x182": { "name": "Crow", "base": "0x1EE", "moves": { "0x012": { "from": "0x1B2" } } }
  }
}
```

Each key is one of the five profiles, written when it has a name, a base other than 0x1C7, or a move given. `name`
is its name, `base` the profile it starts from (left out for 0x1C7), and each key under `moves` an entry, with
`from` the profile its move comes from and `entry` that profile's entry, written only when it is not the key's. A file
of version 0.2, with only 0x1C7 and no `entry`, keeps its meaning. The port reads it as it starts; a change it cannot
make is left out (the console says why, and the window shows it in red), and that entry keeps the base's move.
Deleting the section puts every profile back to Giant-Stinger's, with no name and no move given. The test `move_set` (`tests/test_move_set.c`) checks the
copies, the holds, the refusals, the on/off and a manager's profile that starts from a wrestler's, with made-up
profiles,
and `extra_file` (`tests/extra_file/main.cpp`) the file and its renaming.

### Playing the match

`--players 1` puts Sting on controller 1, against the CPU's Hogan:

```
./build/debug/turnbuckle-dive --dev-match --players 1
```

The controllers come from LibUltraShip's control deck, read once a frame just before the game reads its pads. They
work as in the other LibUltraShip ports, with three things the port does itself, because it uses the game's own
`osContInit` and the functions after it (`src/game_sdk.c`): LibUltraShip's write past the game's 6-byte pad records and
post no message when a read is done, which the game waits for.

- **SDL's game pad part.** LibUltraShip starts it in its `osContInit`, so the program starts it before the deck
  (`src/context.cpp`). It first gives SDL the game pad list of SDL_GameControllerDB (`gamecontrollerdb.txt`, beside the
  program; `lib/SDL_GameControllerDB` holds it with its zlib licence, and `CMakeLists.txt` names the commit it comes
  from), which tells SDL where the buttons are on pads SDL has no mapping of its own for. A newer list put in the
  program's folder (beside the settings) is read instead. A pad plugged in while the program runs is found then.
- **A controller for each pad** (`src/pad_ports.h`). LibUltraShip gives every pad to controller 1. Here the first pad
  plays controller 1 (with the keyboard), the second controller 2, and so on, in the order they were plugged in; a pad
  keeps its controller while it stays plugged in, and one plugged in later takes the lowest free controller. The game
  is told which controllers are plugged in, controller 1 always, so a second player can join by plugging in a pad.
  Controllers 2 to 4 get the game pad defaults below the first time the program starts. In F1, Settings, Input Editor
  a controller's pads can still be changed.
- **The Rumble Pak.** A controller whose pad can rumble has a Rumble Pak for the game, which finds it as it looks for
  one every few frames (`func_80003E78`), and then starts and stops the pad's rumble through `osMotorInit` and
  `__osMotorAccess`. The program stops all rumble when it ends. The menus' Controller Pak check (`osPfsInitPak`) still
  answers "no pak": on the N64 it answers 10 for a Rumble Pak, which the menus turn into another branch
  (`func_800BB360`, `func_800BCDF4`), not yet checked on PC.

A run with a pad file to replay or record, or a pad script, keeps controller 1 alone and no Rumble Pak, so that it plays
the same way every time (`dev_pads_set_window_ports`, `src/dev/dev_pads.h`).

Controller 1 starts with Turnbuckle Dive's own defaults (`src/context.cpp`), which take the place of LibUltraShip's:

| N64 | Keyboard | Gamepad (Xbox names) |
|---|---|---|
| stick | arrow keys | right stick |
| d-pad | W A S D (up, left, down, right) | left stick, and the d-pad |
| A, B | H, Y | A, X |
| C up, down, left, right | I, K, J, L | Y, B, LB, RB |
| L, R, Z | U, O, Z | LT, RT, View |
| Start | space bar | Menu |

LibUltraShip uses the defaults while the settings file (`turnbuckle-dive.cfg.json` in the build folder) holds no
mapping of its own, and when its input editor resets a controller; F1, Settings, Input Editor changes the mapping, and
the settings file then keeps the change.

The match can also be played without anyone at the keyboard, and the same way every time:

- `--record-pads FILE` saves every pad read, in the order the game makes them, with the frame of each.
  `--replay-pads FILE` gives the game those reads again, so the match plays the same, frame for frame.
- `--pad-script FILE` presses buttons at given frames: lines `FRAME BUTTONS [FRAMES]`, the buttons joined with `+`
  (A, B, Z, START, L, R, DUP, DDOWN, DLEFT, DRIGHT, CUP, CDOWN, CLEFT, CRIGHT), held for FRAMES frames (1 if left out),
  the frames counted from the match's first frame hand-off. `tests/pads/restart.txt` pauses and chooses the pause
  menu's restart.
- `--pad-bot SEED` moves the stick and presses buttons from a seeded random sequence (never Start). A script or the
  bot also gets the A that the results screen waits for, as a CPU-against-CPU match does.
- `--time-limit MINUTES` sets the limit: 5 by default, 10, 15, 30 or 60, or 0 for none, when the match ends only by a
  fall, a submission, a count-out and the like. When it is over, the developer match prints how the wrestlers stand
  (for a pinfall, one of them "pinned").
- `--matches N` plays N matches one after the other. Before each match after the first, overlay 2 is loaded afresh,
  as the N64's boot loop does, the settings are written again (a match writes the end health into them), and the
  random seed and the pads start again from the first match's start. Match n's wrestler log is the `--wr-log` file
  with `.n` after it. Each later match plays as the first, but for the joints in its first entry: the game copies
  them from the scene's objects, which keep the last match's poses, on the N64 too (`tools/wr_log.py diff A B
  --from 1` leaves that entry out).

The pause menu (Start) can restart the match: overlay 2 then runs the match again without being loaded afresh, as on
the N64, and the developer match says so ("the match started again"). The match frame `D_800E2FAC` counts on through
a restart.

### Options

| Option | What it does |
|---|---|
| `--headless` | no window: the match runs as fast as it can and prints a line every 300 frames (the tests use it) |
| `--wr-log FILE` | writes the wrestler log: the four wrestler records at every frame |
| `--res-log FILE` | writes each resource the game loads, with the frame |
| `--seed N` | starts the random seed (`xseed`) at N instead of the ROM's value: a different match |
| `--screenshot FILE` | saves the window at frame 300 (`--screenshot-frame N` for another) as a PNG; OpenGL only |
| `--screenshot-every N` | with `--screenshot PREFIX`: saves the window every N frames, as PREFIX-NNNNN.png |
| `--hide-group N` | does not draw draw group N (as the inspector's switches); may be given more than once |
| `--dump-frame N FILE` | writes every drawing command of frame N to FILE, with the vertices each `G_VTX` loads (position, texture coordinates S and T, colour) |
| `--players 1` | Sting is played on controller 1 ("Playing the match"); 0, the default, is CPU against CPU |
| `--wrestlers ID,ID,...` | the wrestlers by character id (0xBNN: bank, then index + 1; hexadecimal, with or without 0x), in place of Sting and Hollywood Hogan (two) or the battle royal's four; any id the game's character tables hold, also one the menus never offer, such as 0x20A (an unused Sting in Giant's outfit) or 0x905 (the truck driver of the intro); [CHARACTERS.md](CHARACTERS.md) lists them all |
| `--moves-from ID,ID,...` | for each wrestler, in the same order, the character whose profile, moves and animations it takes in place of its own; 0 keeps its own. It keeps its own look, name and sounds. An id that is not one of the game's characters ends the program at once with a message, before the window opens. A manager or valet plays as a ringside companion (no grapples, it starts on the floor); with a wrestler's moves it wrestles: `--wrestlers 0x905,0x20A --moves-from 0x001,0`. The game's table is by character, so a character in two slots takes the same moves for both |
| `--record-pads FILE`, `--replay-pads FILE` | save every pad read, or give the game the reads of such a file |
| `--pad-script FILE`, `--pad-bot SEED` | controller 1 from a script of presses, or from the pad bot |
| `--time-limit MINUTES` | 5 by default; 10, 15, 30, 60, or 0 for none |
| `--matches N` | plays N matches one after the other, each as the first |
| `--no-idle-randoms` | draws no random numbers in place of the N64's idle thread ("Comparing with the original game") |
| `--capture-match-frames N,N,... DIR` | at each of those match frames, saves the window as DIR/port_NNNNN.png and the display list as DIR/port_NNNNN.txt |
| `--no-watchdog` | no watchdog (the VS Code entries use it, so that stepping in the debugger is not taken for a hang) |

The logs and screenshots are made from your ROM: keep them in the build folder, never in the repository.

### The checks

The developer match checks the G6 gate as it runs, and ends with `dev-match: passed after N frames` or with a `FAIL:`
line that says which check failed (exit code 1):

- the match ends: the phase (`D_800EB465`) reaches 4, and never goes past 4 (two end checks in one frame would skip
  phase 3, three push it past 4, where the match never ends);
- it ends within 20000 frames (a 5-minute match takes about 9100);
- its first loads are resources 0x126 to 0x12A, in that order (`resetMatchState`);
- a watchdog thread stops the program when no frame arrives for 3 seconds, which is a hang inside one frame.

The tests `dev_match` to `dev_match_detects_change` run it ([TESTING.md](TESTING.md)).

### The same match every time

A run with the same seed gives the same match, frame for frame, in a Debug build and in the asan preset, and wherever
the system puts the program in memory. Two things make it so:

- On the N64 an idle thread calls `guRandom` whenever the CPU has nothing to do, so the random seed moves on by however
  much idle time each frame leaves. On PC no thread idles; `port_present` (`src/game_sdk.c`) draws one random number at
  each frame and each wait for the retrace instead (`g_idle_randoms`).
- A few game functions read a local variable before they set it, where the N64 reads whatever its stack held. Game
  files are compiled with `-ftrivial-auto-var-init=zero` (`td_game_code`), so such a variable starts as zero on every
  run.

`tools/wr_log.py` reads the wrestler log: `show FILE` prints each wrestler's state, health and position every 300 frames,
and `diff A B` names the first frame, wrestler and field where two logs differ, or says they are the same:

```
./build/debug/turnbuckle-dive --dev-match --headless --wr-log build/debug/a.wrlog
./build/debug/turnbuckle-dive --dev-match --headless --wr-log build/debug/b.wrlog
python3 tools/wr_log.py diff build/debug/a.wrlog build/debug/b.wrlog
```

Other seeds play other matches, which reach other code: running many of them in the asan preset is a quick way to
find bugs (`--seed 1`, `--seed 2` and so on).

### Debugging the match

- In VS Code, Run and Debug: "Debug Turnbuckle Dive: dev match" starts the match with the window under the debugger.
  "Debug Turnbuckle Dive: dev match (asan preset)" does the same in the asan preset's build (choose that preset in
  CMake Tools first): AddressSanitizer and UndefinedBehaviorSanitizer then stop the program at the bad line; it is
  about 11 frames down the call stack, under the C library's and the sanitizers' own.
- "Debug Turnbuckle Dive: dev match, choose the wrestlers" asks for the wrestlers by character id (`--wrestlers`,
  0x905 and 0x20A at first), whose moves each takes (`--moves-from`, 0x001 and 0 at first: the truck driver with
  Sting's moves) and whether you play the first one on controller 1 or the CPU plays both, then starts the match in the
  window under the debugger. Run Without Debugging (Ctrl+F5) starts the same without the debugger.
  [CHARACTERS.md](CHARACTERS.md) lists the ids. VS Code fills each question with what was typed in it last time, not
  the value above, so Enter repeats the last match; to change it, clear the box and type the new ids. A wrong id ends
  the program before the window opens, with a message in the Terminal panel that says which one.
- "Debug Turnbuckle Dive: dev boot" starts `--dev-boot 216000` under the debugger: the game's boot and its menus, so any
  mode and wrestlers can be chosen there and played with your controls (216000 frames is two hours of the game's time;
  the program then ends). Both entries run the program in its build folder, so they use that folder's settings file and
  keys.
- In Watch, `D_800F9D10[0]` shows a wrestler as one line (state name, health, position, who holds it) with its fields
  below: every entry loads `tools/gdb/wrestler.py`. `(enum TdWrState)D_800F9D10[1].state` and
  `(enum TdMatchPhase)D_800EB465` show names (`src/dev/wr_states.h`). In a Debug build the game's macros work too, in a
  game file: `D_800F9D10[0].flags & WR_FLAG_LEGAL`.
- Inside the match, `D_800E2FAC` counts the match's frames and `(int)D_800EB465` is the phase; a breakpoint with a
  condition such as `D_800F9D10[1].health < 100` stops where it happens.
- In gdb in a terminal, `source tools/gdb/wrestler.py` gives the same one-line records.

### Comparing the sound with the original

The port's sound can be checked against the original game's, run in Project64 (the emulator is only a measuring tool,
as for the match, below). A script for Project64, kept out of both repositories in the decompilation's folder at
`notes/gameplay_route/work/reference/out/pj64/Scripts/td_sound.js`, boots the original with no input and writes, to
`C:/n64/out/sound/`:

- `calls.txt`: every call the game makes to its music library (songs, effects, stops, volumes), every call the
  library makes to the synthesizer (start, stop, volume, pitch, pan, send), each with the number of player frames so
  far, and the length of every buffer of sound handed to the audio interface;
- `song_N.bin`: each song as the game loaded it;
- `audio.raw`: the sound itself, as the N64 made it.

The port then plays the same game calls on the same player frames, with the N64's audio frame lengths from the
recording, and writes its own calls and sound beside them:

```
./build/debug/turnbuckle-dive --sound-replay /mnt/c/n64/out/sound
python3 tools/sound_compare.py /mnt/c/n64/out/sound --wav
```

`tools/sound_compare.py` prints how many of the synthesizer calls are the same and the first that differ, then lines
up the two recordings and gives, for every five seconds, the loudness of each and how alike they are (1.000 is the
same sound); `--wav` writes `original.wav` and `port.wav`, lined up, to listen to. On the boot's first 81 seconds (the
intro's sound effects, then a song) every call is the same, and the sound is alike to 1.000 throughout, 0.0 dB apart:
what is left are differences of a few steps in 32768, from the microcode's own rounding.

To run it: put `td_sound.js` in Project64's `Scripts` folder, add `Autorun Scripts=td_sound.js` under `[Debugger]` in
`Config/Project64.cfg` (keep a copy of the file first and put it back afterwards), start Project64 with the ROM, wait
for `done.txt`, and close Project64. The recordings are made from your ROM: keep them out of the repository.

#### A match's sound

The boot shows the player and the synthesizer; a match also shows the game's own calls (crowd, hits, the song, the
volumes it sets as the match goes) and the answers it gets when it asks whether something still plays. The match is
the developer match that is checked against the original below ("Comparing with the original game"), with the same
pad file, and the sound script records it alongside the match script:

1. In Project64's `Scripts` folder, make one script of the two, each wrapped in a function of its own so their names
   stay apart (Project64 runs one autorun script):

   ```
   S=<the decompilation>/notes/gameplay_route/work/reference/out/pj64/Scripts
   { echo '(function () {'; cat $S/td_lockstep.js; echo '})();'
     echo '(function () {'; cat $S/td_sound.js; echo '})();'; } > /mnt/c/n64/pj64/Scripts/td_match_sound.js
   ```

   Put `{"match": true}` in `C:/n64/out/sound/config.json` and the match's `config.json` and pad file in
   `C:/n64/out/lockstep/` as below, autorun `td_match_sound.js`, start Project64 with the ROM and wait for
   `C:/n64/out/sound/done.txt`. The sound script then also writes when the match begins (`m`), each frame hand-off in
   the match with the player frame it came at (`h`), and each answer to the game's questions (`r`), and stops 50
   hand-offs after the match ends.
2. The port plays the same match with `--sound-lockstep`:

   ```
   ./build/debug/turnbuckle-dive --dev-match --headless --no-idle-randoms --players 1 --replay-pads /mnt/c/n64/out/lockstep/lock_bot4.pads --time-limit 0 --sound-lockstep /mnt/c/n64/out/sound
   python3 tools/sound_compare.py /mnt/c/n64/out/sound --wav
   ```

On the N64 the music player runs on its own, once a retrace, whatever the game is doing; on PC it runs when the sound
is made. With `--sound-lockstep` the port makes its sound on demand instead (`src/audio/sound_replay.c`): before each
of the game's calls to its music library, up to the player frame at which the original made the same call, and at
each frame hand-off, up to the original's. The port's own game, not the recording, makes the calls, so the comparison
shows whether they are the same calls, at the same moments, with the same answers. The developer match sets the
master volumes at its start where the original's boot did; those calls stand in for the boot's (`p` lines).

On the bot match (3,603 hand-offs, two minutes): the game's 230 calls and 54 answers in the match are the same, at the
same player frames, and its song is the same to the byte; all 16,937 synthesizer calls are the same; the sound is
alike to 1.000 throughout, 0.0 dB apart. What is left is the microcode's rounding again: on average 9 steps in 32768,
most on the song's drum hits.

### Comparing with the original game

The developer match can be checked against the original game, run in the Project64 emulator on Windows. The emulator
is only a measuring tool: it never becomes part of Turnbuckle Dive, and its script stays out of both repositories, in
the decompilation's folder at `notes/gameplay_route/work/reference/out/pj64/Scripts/td_lockstep.js`.

The two can play the very same match because of one change on each side. On the N64, an idle thread calls the random
number generator (`guRandom`) whenever nothing else runs, so the random seed moves on by however much idle time each
frame leaves, which no two machines share. The script turns that one call (at `0x80000560`) into a no-op, and the port
then runs with `--no-idle-randoms`, which drops its stand-in for it (`g_idle_randoms`, above). Both then draw a random
number only where the game asks for one, the same numbers in the same order, unless the port's code does something
the original does not, which is what the comparison looks for.

The script also starts the match the way the developer match does: when the boot loop is about to run overlay 1 (the
menus), it makes overlay 1's entry jump to `func_8002B750`, which builds the name table, and before overlay 2 runs it
writes the same settings as `write_settings`. Then, at every frame hand-off, it saves the match frame, the seed and
the four wrestler records, and for a list of match frames the display lists and the picture.

1. In Project64 (a 4.0 development build): the debugger on, the interpreter core, "Randomize SI/PI interrupts" off,
   and GLideN64's `frameBufferEmulation\copyToRDRAM=1` in its `GLideN64.ini`, so that each frame's picture is copied
   back to the N64's memory whole. Copy the script into Project64's `Scripts` folder and make it run at start
   (`Autorun Scripts=td_lockstep.js` under `[Debugger]` in `Config/Project64.cfg`), then open the ROM. The script
   writes into `C:/n64/out/lockstep/` and, a little after the match ends, writes `done.txt` and pauses the emulator.
   Take the autorun line out again afterwards: with it, the game always skips its menus. A `config.json` in that
   folder sets the match, `{"players": 1, "timeLimit": 0, "pads": "FILE", "capture": [30, 300]}`: Sting on
   controller 1, the time limit (an index of the game's table: 0 none, 1 five minutes), a pad file of the port's
   `--record-pads` in the same folder, whose controller 1 the script writes into the game's pad buffer at each read
   (just after `osContGetReadData`, at `0x80003F08`), and the match frames to capture. Without it, the match is CPU
   against CPU, with the default capture.
2. The port, the same match, its records and the same frames:

   ```
   ./build/debug/turnbuckle-dive --dev-match --headless --no-idle-randoms --wr-log build/debug/port.wrlog
   ./build/debug/turnbuckle-dive --dev-match --headless --no-idle-randoms --players 1 --pad-bot 4 --time-limit 0 --record-pads build/debug/bot4.pads --wr-log build/debug/port.wrlog
   ./build/debug/turnbuckle-dive --dev-match --no-idle-randoms --capture-match-frames 29,30,31,299,300,301 build/debug/lists
   ./build/debug/turnbuckle-dive --dev-match --no-idle-randoms --hide-group 5 --capture-match-frames 29,30,31,299,300,301 build/debug/pictures
   ```

   Each match frame is taken with its neighbours, because Project64 names a frame by the hand-off before its drawing.
   GLideN64 leaves the HUD out of the picture it copies back, so the pictures come from a run without it.
3. `tools/n64_compare.py` compares them:

   ```
   python3 tools/n64_compare.py records /mnt/c/n64/out/lockstep/lockstep.bin build/debug/port.wrlog
   python3 tools/n64_compare.py frames /mnt/c/n64/out/lockstep build/debug/lists --pictures build/debug/pictures
   ```

   `records` compares every field of every wrestler, and the seed, at every frame, and prints `the same: N frames` or
   the first frame that differs with each field and its two values. `frames` compares each frame's display lists
   command by command (leaving out the words that hold addresses) and its picture (the port's window cut to the 4:3
   picture and averaged down to the N64's 480x240): it passes when the lists agree, but for the clear of the next
   framebuffer that the port leaves out on purpose, and 95% of the pixels are within 32 of 255 in every channel.
   `--out DIR` also writes the two pictures and their difference.

## The developer boot

`turnbuckle-dive --dev-boot FRAMES` starts the game as the N64 does, from its boot loop, and stops after FRAMES frames
(`src/dev/dev_boot.c`). The game's variables of main start from the ROM; then the boot loop (`func_80013108`) starts
the graphics, sound and controllers, loads overlay 1 (the menus) and runs it. On PC the game's loader
(`func_80000700`) starts the loaded overlay's variables afresh and `func_8000082C` calls its entry (above, "The
game's variables"). The Match Inspector's window draws the frames, and takes its screenshots by the boot's frame
count; `--headless` runs without a window:

```
./build/debug/turnbuckle-dive --dev-boot 600 --headless
./build/debug/turnbuckle-dive --dev-boot 360 --screenshot build/debug/boot --screenshot-every 60
```

It ends with exit code 0 at the FRAMES-th frame. The game's boot loop never returns, so the program ends there
(`_Exit`, which leaves out the exit handlers: the game's heap is still in use). Like the developer match's, the
pictures are made from the user's ROM: keep them out of the repository.

Controller 1 is plugged in. Its pads come from the same sources as the developer match's (`src/dev/dev_pads.c`,
which both use): a pad file to replay (`--replay-pads`), else a pad script (`--pad-script`, whose frames count from
the boot's first frame), else the window's controllers, mapped as in the match (F1, Settings, Input Editor changes the
mapping); with none of them, as with `--headless` and no file, the controller reads as released. `--record-pads`
saves every read. `tests/pads/boot_menu.txt` presses Start on the title screen, again for the Rumble Pak notice and
once more at the main menu, and the `dev_boot_menu` test runs it:

```
./build/debug/turnbuckle-dive --dev-boot 1100 --pad-script tests/pads/boot_menu.txt
```

`--no-idle-randoms` works as in the developer match: the menus' stage lights take random numbers, so a comparison
with the original game in Project64, whose idle thread's random calls are turned off the same way, needs it. With
the same presses the title screen, the Rumble Pak notice and the main menu then have the original's display lists,
command for command.

### A match from the menus, against the original

The menus lead to a match by seven routes: Championship (U.S. Heavyweight, Cruiserweight, Tag Team title),
Exhibition (Single Match, Tag Match) and Special Match (Battle Royal, Handicap Match). A pad script that presses
Start through the title screens, picks the route and then presses A every 200 frames takes the default at each
screen (character select, the rules) and reaches the match.

Such a run can be played on the original in Project64 and compared, frame by frame, from the boot to the match. Two
options of the developer boot make that possible:

- `--wr-log FILE` writes the wrestler log (the developer match's, `src/dev/dev_records.h`) at every frame while
  overlay 2, the match, is loaded.
- `--sound-lockstep DIR` makes the sound in step with a recording of the original's (above, "A match's sound").
  Without it, a scripted run has no sound, so every question the game asks its music library ("does a song still
  play?") is answered no, where the original's answers depend on what plays, and the two runs could go apart. With
  it, the port's own boot makes its calls and the comparison shows whether they are the original's.

In Project64, `td_route.js` (in the decompilation's `notes/gameplay_route/work/reference/out/pj64/Scripts/`) plays
the boot with the pads of a pad file, from the boot's first frame, turns off the idle thread's random calls, and
writes the match's frames to `route.bin`, in the format of the developer match's comparison; run it together with
`td_sound.js`, wrapped as for the match:

1. The pads: run the route in the port and keep its reads, `--dev-boot 7000 --headless --pad-script ROUTE.txt
   --no-idle-randoms --record-pads ROUTE.pads`.
2. In `C:/n64/out/route/`: the pad file and `config.json`, `{"pads": "ROUTE.pads", "last": 7000}`; in
   `C:/n64/out/sound/`: `{"last": 7000}`. Make `td_route_sound.js` from `td_route.js` and `td_sound.js` as
   `td_match_sound.js` is made from `td_lockstep.js` and `td_sound.js`, autorun it, start Project64 with the ROM and
   wait for `C:/n64/out/sound/done.txt`; close Project64 and take the autorun line out again.
3. The port, the same route, and the two comparisons:

   ```
   ./build/debug/turnbuckle-dive --dev-boot 7000 --headless --replay-pads /mnt/c/n64/out/route/ROUTE.pads --no-idle-randoms --wr-log build/debug/route.wrlog --sound-lockstep /mnt/c/n64/out/sound
   python3 tools/n64_compare.py records /mnt/c/n64/out/route/route.bin build/debug/route.wrlog
   python3 tools/sound_compare.py /mnt/c/n64/out/sound
   ```

Five routes have been compared this way: Exhibition's Single Match and Tag Match, and the U.S. Heavyweight,
Cruiserweight and Tag Team title runs of Championship (6,000 or 7,000 frames from the boot, 2,040 to 4,229 of them in
the match). In each, every field of every wrestler and the seed are the same at every match frame; the game's calls to
its music library and the answers it got are the same, at the same player frames (164 to 252 a run); every
synthesizer call is the same (24,244 to 34,079 a run); and the sound is alike to 1.000 throughout.

### The save file

The cartridge keeps the game's saves in 32 KiB of battery-backed SRAM: the records, the score rankings, the title
holders, the costume choices. The program keeps it in `turnbuckle-dive.sram`, beside the settings file in the build
folder (`game_sdk_sram_file`, `src/game_sdk.c`). When the window opens the program reads the file, if there is one, and
the game finds its saves there as on a cartridge; with none, the game starts with an empty save memory and writes a
fresh save, as a new cartridge does. Each time the game writes to the save memory, the program writes the whole of it
to the file at the next frame hand-off, once per save however many writes the save takes, through a second file
(`turnbuckle-dive.sram.new`) that then takes the save file's place, so a program stopped while writing never leaves
half a save. Delete the file to start from an empty save.

The file holds the save memory as the PC's game writes it: the values in the game's save buffer (`D_800DCFB8`) are
in the PC's byte order, so the file is not an emulator's `.sra` and cannot be swapped with one (docs/DECISIONS.md,
D8). A run with `--headless`, a pad script or a pad file to replay uses no save file and starts with an empty save
memory, so that it goes the same on every run; so does the developer match.

### The graphics settings

F1, Settings, Graphics changes what the window does with the game's picture (`src/graphics_settings.cpp`).
LibUltraShip does the work; the port draws the items and keeps the values in range. Each is saved in the settings file
under the name in the table. Left alone, they keep their starting values, the first in each row.

| Setting | Name | Choices | Takes effect |
|---|---|---|---|
| Fullscreen (F11) | `Window.Fullscreen.Enabled` | off, on | at once |
| Borderless fullscreen | `gSdlWindowedFullscreen` | off, on; OpenGL only, DirectX 11's fullscreen is always borderless | the next time fullscreen is turned on |
| VSync | `gVsyncEnabled` | on, off; the game keeps its speed either way | at once |
| Frame rate | `gFrameRate` | 30 (the game's), 60 (below, "60 pictures a second") | at once |
| Internal resolution | `gInternalResolution` | 100 %, from 50 % to 200 % of the picture's size in the window | at once |
| Anti-aliasing (MSAA) | `gMSAAValue` | off, 2, 4 or 8 samples a pixel, or as many as the graphics card can | at once |
| Texture filter | `gTextureFilter` | three-point (the N64's), linear, none | from the next start or Reset |
| Renderer | `Window.Backend.Id` | OpenGL, DirectX 11; on Windows only, where there are two | from the next start or Reset |

The picture keeps its 4:3 shape. `CheckGraphicsSettings` corrects values that someone edited out of range before the
window starts (test `graphics_settings`).

### 60 pictures a second

The game makes 30 frames a second, and everything in it is timed by them: its moves, its clock, its sound. With the
frame rate at 60, the game still makes 30, and the window draws each frame's display list twice: first with every 3D
thing halfway between where the frame before had it and where this frame has it, then as the game made it
(`src/frame_blend.h`). The game's own picture is shown when it would be at 30, so the picture is not later than at 30;
the halfway one comes a sixtieth of a second before it.

Every 3D thing in the game is placed with one matrix: a work block's (`Nw2SceneWork`), which the frame's list loads
with `gSPForceMatrix` (`func_80002454`), the block's object's place in the world times the camera (`func_80001EA8`).
After each frame, `src/frame_scene.c` reads the camera (`D_80048288`) and every block of the scene's list
(`D_80046860`) with its object, and the objects these hang from (a wrestler's 33 parts from its body, its hat from its
head), all in full precision. For the halfway picture, `FrameBlender` puts each object halfway along the straight line
from its place before to its place now, turned halfway round the shorter way and sized halfway; an object that hangs
from another is blended on it, so the parts of a body that turns go round with it. Fast3D then draws the frame's list
with these matrices in place of the blocks' own (the second argument of `Interpreter::Run`). Only the matrices change:
the vertices, textures, colours, the HUD and the fades are the frame's own.

What is not in both frames, or moved too far to have got there in between, is drawn as the frame has it. The limits
come from measuring 21000 frames of the intro, the menus, the entrances and matches:

- The camera cuts: it turns by more than 13 degrees or moves by more than 118 in one frame (the camera that follows the
  action turns by up to 11.4 and moves by up to 108). Then nothing is blended.
- An object moves by more than 190 (the fastest moving things, menu panels, move by up to 172), or one without a parent
  turns by more than 90 degrees. What hangs from it stays too.
- A body takes another pose: a fifth or more of its parts move that far or turn by more than 60 degrees (a strike or a
  throw turns up to 6 of a wrestler's 33 parts that far, a change of pose 7 or more). One part alone may turn as far as
  it likes: a kicking leg is on its way round.
- A mesh whose triangles join parts of several blocks (one chain of blocks) is blended whole or not at all.

Each picture is drawn in full, so 60 costs about twice the drawing of 30, and nothing more of the game. 60 is not used
on a screen that shows fewer than 60 pictures a second, which would hold the game up, nor while the computer cannot
draw them in time: after half a second of late frames it rests at 30 for ten seconds, then twice as long each time, up
to five minutes (`FrameRate`). Screenshots, frame dumps and the monitors' copy (below) are taken from the game's own
picture only. The test `frame_blend` checks the blending and the rests with frames it makes up.

### The splash screen

F1, Enhancements, Boot chooses how the game starts; the settings file keeps the choice as `gBootScreen`, and it applies
from the next start or Reset:

- **Original** (0): as on the N64, the game's legal screen first.
- **Turnbuckle Dive** (the default, 1): the port's splash screen in place of the legal screen and the THQ logo, for about four
  seconds: a cube turning above the port's name and "A NATIVE PORT". Pressing any button on any controller ends it early (a button already held when it starts counts once it has been let go). It is not part of the game. The
  boot's frames start after it, and the window leaves out the first 220 (`dev_inspector_skip_frames`): the legal screen
  (to frame 92), its cross-fade into the THQ logo (to 124), the THQ logo (to 188) and its cross-fade into the Asmik Ace
  logo (to 220), the same on every run. The game runs them at once, so the Asmik Ace logo follows the splash.

The cube's six sides carry Sting's three painted faces, two sides each. They are made from the user's ROM when the
program starts (`src/splash_faces.c`): the game's loader reads the face and hair textures of Sting's three head
records (docs/VIEWER.md, "Where a model's texture comes from") and their palettes, and each face is put in the middle
of a 64x64 picture with its own hair down both sides. `src/splash.cpp` draws each frame as a display list that
LibUltraShip's renderer runs, as it runs the game's: a background in bands, the cube in perspective with a depth buffer
and each side shaded by how much it faces a light, and the text in a 5x7 pixel font of the port's own, one filled
rectangle per dot. It fades in from black and out to black.

The boot is the original when the run cannot be watched or must be the same every time: with `--headless`, a pad
script or file to replay, `--screenshot` or `--dump-frame`; `--no-splash` makes it the original in any run. If the
textures are not what the splash expects, it prints why and the boot is the original.

## Every file of the game: td_game_all

The game's files are the ones its boot reaches: the boot loop, the menus (overlay 1) and the match (overlay 2), which
the decompilation's tool `tools/port_filelist.py` works out by following the game's calls from its starting functions
(`--set boot`; the decompilation's `docs/port.md` says how). Today they are 1201 files. The developer match uses the
857 of them that the match reaches.

The target `td_game_all` compiles every one of them, with the same settings as `td_game`. `turnbuckle-dive` links them
all, with the game's variables and the SDK functions, for the developer match (above) and the developer boot (below),
and so does the test program `game_vars_check`; so a build stops on a game file that no longer compiles or uses a name
the port lacks. Without `td_game_all` (no Python 3, or no list of the files), `turnbuckle-dive` links
only the ROM loader's files (`td_game`) and has no `--dev-match` or `--dev-boot`.

Configure runs `port_filelist.py` and prints how many files it found:

```
-- Game code: td_game_all compiles the game's 1201 files
```

The tool writes two text files into the build folder: the list (`game_match_files.txt`), and the paths of every file it
read to make it (`game_match_depends.txt`). When one of those files changes, CMake configures again, so the list
follows the decompilation.

The tool needs the data files that the decompilation's own build extracts from your ROM on its first run
(its `asm/data` and `assets` folders): it follows the game's calls through the tables of function addresses in the
game's data, and that data is in the ROM. So the decompilation also keeps the list in a file of its own,
`port/game_files.txt`, which holds nothing but paths of its C files. A build with no ROM, as on CI or for a release,
compiles the files that list names, and configure says so:

```
-- Game code: the file list is port/game_files.txt, not checked (the decompilation's build has not extracted the ROM's data, which tools/port_filelist.py needs)
```

Where the tool can run, the build compiles the list the tool works out, and configure warns when
`port/game_files.txt` says otherwise, because a build without the ROM would then compile another set. That happens
after a change in the decompilation adds or drops a file of the boot. To update the file, run this in the
decompilation's folder, then commit it there:

```
python3 tools/port_filelist.py --set boot > port/game_files.txt
```

To run the tool, once, in the decompilation's folder, run its build as its README says (`python3 build.py`, which
needs decompdecomp). The tool also stops when the decompilation's list is not complete: a game file calls a name that
no file defines, or the decompilation's `build/game.ld` no longer matches its `build.json` (after a pull, until its
build runs again). In each of these cases configure prints a warning that quotes the tool's message (a "README" in it
means the decompilation's), and the build compiles `port/game_files.txt`, unchecked; without that file it goes on
without `td_game_all`. Once the cause is fixed, the next build configures again by itself.

Every record of these files that holds addresses has its PC layout, which the files follow (the decompilation's
`docs/port.md`, "Shared records on PC", lists them). A few functions stop the program with a message where the N64
would go wrong on bad input (`port_fatal`).

## Adding a game file

1. In `CMakeLists.txt`, add the file's path to `add_library(td_game ...)`, written like the others:
   `${TD_DECOMP}/src/main/...`.
2. Build. The link names every function or variable that the new file uses and the build does not have yet, even
   while nothing calls the new file. Add the game file that defines each one the same way. When that file cannot run
   on the PC yet, write a stand-in in `src/` instead, like those in `src/game_sdk.c`, with a comment that says why it
   is needed and what replaces it. A game variable the link lacks is missing from the decompilation's
   `port/game_vars.tsv`: run its `tools/port_data.py` (its `docs/port.md` says how).
3. If port code calls a function of the new file, declare the function in `src/game.h`.
4. A game file that needs PC code gets it in the decompilation, in an `#ifdef TARGET_PC` block. After such a change,
   the decompilation must still build the original ROM: in its folder, `python3 build.py` must end with "identical"
   and `python3 tools/check_rodata.py` must report 0 not found (its `docs/port.md` explains both).

## The ROM loader test

The test `rom_loader` (`tests/rom_loader/main.c`) runs the game's loader on your ROM. It is built only with game code.

1. It loads all 7657 resources with the game's own functions and compares them with one known digest: a SHA-1 over
   every resource's place in the ROM, its size and its bytes. The digest is a fingerprint, like the ROM's SHA-1 in
   `src/rom.h`: the repository holds no game data.
2. It makes copies of the ROM in the `.v64` and `.n64` byte orders and checks that they give the same digest, then a
   copy with one byte of a resource changed, which the ROM check must refuse; it prints that copy's SHA-1 and the
   supported one, as the program does when it refuses a ROM. The copies stay in memory: the test writes no ROM data to
   disk.

A second test, `rom_loader_detects_change`, runs the same program with one byte of one resource changed after it is
loaded. It passes only if the program reports that the digest does not match, which shows that the comparison really
looks at the resources.

The test finds the ROM the way the program does: the file named by the environment variable `TD_ROM`, else
`baserom.z64` in the current folder, else `baserom.z64` in the decompilation's folder. When there is none, CTest lists
both tests as skipped. To run only these two, from this repository's folder:

```
ctest --preset debug -R rom_loader
```

When the digest does not match, the test prints the one it got.

### A second reader of the resources

`tools/res_digest.py` reads every resource of your ROM without any of the game's code: it is written in Python from
the format of the game's resource table and of its compression. The digest in the test is the one that both it and
the game's loader compute. From this repository's folder:

```
python3 tools/res_digest.py ../source/baserom.z64
```

It prints the number of resources, the digest, and whether the digest is the one in the test. With `--manifest FILE`
it also writes a manifest, a text file with one line per resource: its id, ROM start and ROM end, 1 if it is
compressed, its size, and the SHA-1 of its bytes. When the test's digest does not match, the environment variable
`TD_MANIFEST` makes the test print the first resources that differ from the manifest:

```
python3 tools/res_digest.py ../source/baserom.z64 --manifest build/debug/manifest.txt
TD_MANIFEST=build/debug/manifest.txt ./build/debug/rom_loader
```

A manifest lists hashes of game data, so it stays in the build folder, which git ignores, and is never committed.

When a change is meant to change what the game's loader loads, for example once resources are converted to the PC's
byte order, `tools/res_digest.py` gets the same change. The digest that both then compute goes into `RES_DIGEST` in
`tests/rom_loader/main.c`.

## The game's archive

A LibUltraShip port runs from `.o2r` archives: zip files of named files, which LibUltraShip opens and reads by path.
The port writes the game's archive itself, once, from your ROM, so that from then on it can run without the ROM. No
separate extractor is needed: the port already checks the ROM, has the game's own decompressor (compiled from the
decompilation) and links libzip, the library LibUltraShip reads `.o2r` files with. `src/archive.h` describes it.

```
./build/debug/turnbuckle-dive --extract revenge.o2r
./build/debug/turnbuckle-dive --archive revenge.o2r --dev-match
```

The first command writes the archive from the ROM (in under two seconds); the second runs the developer match from
the archive alone. `--archive` works with every other option.

**What the archive holds.** The ROM keeps the game's 7657 resources (textures, models, animations, songs and the rest)
one after another, 2429 of them packed with the game's LZSS; a table after them gives each resource's start. The
archive holds:

- `revenge/res/XXXX`: each resource, as the game's loader has it once unpacked, in the N64's byte order; `XXXX` is its
  id in hex. 1589 resources are stored in the ROM twice, byte for byte; the archive keeps the 6068 different ones once.
- `revenge/res/index`: for every resource id, the id whose file holds its bytes, and the first 4 bytes the ROM has at
  the resource's start.
- `revenge/rom/low` and `revenge/rom/high`: the ROM before the resources (the game's code and its data, which the
  port reads the game's variables from) and after them (the resource table and the sound banks), as they are.
- `revenge/extract.txt`: the archive's format number and the SHA-1 of the ROM it was written from. The port checks
  both when it opens the archive.

The archive is 12 MB, against the ROM's 16 MB. It holds the game's data, so it is made on each player's machine from
their own ROM and never shipped or committed. It has no LibUltraShip `version` file: LibUltraShip accepts an archive
that has one only through the full resource manager of a running game, and `extract.txt` says more.

**How the game reads it.** `archive_open` (`src/archive_read.cpp`) mounts the archive with a LibUltraShip
`ResourceManager` of its own and builds the 16 MB ROM image the game reads, as when it runs from the ROM: the two ROM
ranges, every resource stored unpacked, and of each packed resource only its first 4 bytes. The port's code reads that
image as before, the sound code included. A packed resource comes from the archive instead: the game's loader,
`func_80003684`, asks the port first (`port_res_read`, in the decompilation's `include/port.h`), and the port copies
the resource's file.

Two things in the game read resource bytes without the loader, which is why the image keeps the pieces it does:
`initializeAssetSizeTable`, `func_80008810` and `func_800084AC` read the first 4 bytes of resources by themselves (a
packed resource's size, or an animation's two counts), and during a match `initializeResourceStream` streams the
animations from the ROM 0x100 bytes at a time. All 4017 animations are stored unpacked, so their bytes are in the
image. Any other read of a packed resource's bytes stops the program with a message that names the address
(`port_rom_read`, `src/rom.c`), so a reader found later cannot get zeros without anyone noticing.

**How it is checked.** The test `archive_check` (`tests/archive_check/main.c`) writes the archive, loads all 7657
resources from it and from the ROM with the game's loader, and compares the two runs; it also compares the image with
the ROM wherever the image holds ROM bytes. Two more tests show that the check notices a changed byte and that the
guard stops a stray read (docs/TESTING.md lists all three). Beyond the tests, the developer match played from the
archive writes the same wrestler log, byte for byte, as the same match played from the ROM, and the boot to the menus
gives the same screenshot.

**The player's launch.** Started with no developer mode (no `--dev-match`, `--dev-boot`, `--res`, `--extract` or
the sound and music options), the port starts the game: the same boot as `--dev-boot` (below, "The developer boot"),
in the same window with its sound and saves, but with no frame limit and no progress lines; closing the window ends
it. It runs from the archive and writes it itself the first time (`src/first_launch.h`):

1. It looks for `revenge.o2r` in the folder it keeps its files in, the same folder as its log, settings and saves:
   LibUltraShip's app folder. That is the folder holding the program, or on Linux `$SHIP_HOME` when it is set. An
   AppImage's launcher sets `$SHIP_HOME`, because the AppImage's own folder is read-only.
2. When there is no archive, or one it cannot use (damaged, written from another ROM, or in an older format), it looks
   for the ROM: any 16 MB file ending in `.z64`, `.n64` or `.v64`, whatever its name, in that folder, in the program's
   folder and in the current folder, and last the decompilation's `baserom.z64`. The first one that is the supported
   ROM is used. A ROM given as the first argument, or in `$TD_ROM`, is used instead of searching.
3. It writes the archive from that ROM, which takes under two seconds, and runs from it. From then on it starts from the
   archive and the ROM is no longer needed.

When it finds no ROM, it says which folder to put the ROM in and stops. When it cannot write the archive (a folder it
cannot write to, a full disk), it says why and runs from the ROM that time. The developer modes keep reading the ROM
itself unless given `--archive`, so their tests and logs do not depend on what the player's folder holds. The test
`first_launch` (`tests/first_launch/check.py`) runs the program three times with a folder of its own, each time with
`--headless --frames 300`, which boot the game without a window and stop it after 300 frames: the first launch must
write the archive, the second must boot from it without writing, and after the archive is cut in half, the next
launch must write it again. `--frames` and `--headless` are only for such checks; `--screenshot` works as with
`--dev-boot`.

## Stepping through game code

In VS Code (see the README for the setup), with a Debug build that includes game code:

1. Open a file of the game's C with File, Open File. For example, the decompilation's `src/main/decompressLzss.c` is
   the game's decompressor.
2. Click left of a line number inside the function, for example on the line `size = READ_BE32(arg0);`. A red dot marks
   the breakpoint.
3. In the Run and Debug view, choose "Debug Turnbuckle Dive" and press F5. The program checks the ROM and starts
   loading resources, and it stops at the breakpoint when it unpacks the first compressed one. F10 runs one line:
   after it, the Variables view shows `size`, the number of bytes the function is about to unpack. The Call Stack view
   shows which resource is being loaded (`id` in `func_80003684`). F11 steps into a call, and F5 runs on to the next
   stop.
4. "Debug Turnbuckle Dive: one resource" asks for a resource id (for example `0x3`) and loads only that resource.

The same from a terminal, with gdb, from this repository's folder. This command starts the program under gdb and
stops where the function starts; `next 2` runs on by two lines, past the one that sets `size`, then gdb prints `size`
and, with `backtrace`, the calls that led there:

```
gdb -ex 'break decompressLzss' -ex run -ex 'next 2' -ex 'print size' -ex backtrace \
    --args ./build/debug/turnbuckle-dive --res 0x3
```

gdb then waits at its `(gdb)` prompt: `next` runs one more line, `step` goes into a call, `continue` runs on to the
next stop, and `quit` ends.
