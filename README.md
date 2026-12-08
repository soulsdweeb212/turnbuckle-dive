# Turnbuckle Dive

[![CI](https://github.com/soulsdweeb212/turnbuckle-dive/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/soulsdweeb212/turnbuckle-dive/actions/workflows/ci.yml)

Turnbuckle Dive is a PC port of WCW/nWo Revenge (Nintendo 64), built on
[LibUltraShip](https://github.com/Kenix3/libultraship) and the matching decompilation of the game.

It was primarily vibe coded, as a test of how to port an N64 game using Claude.

**Status:** playable, but not release ready yet.

## No game assets included

This repository contains no ROM data, graphics, models, sounds or music from the game, and it never will. To use it you
must supply your own legally obtained copy of the game's ROM; on its first launch the port builds the game's archive
(`revenge.o2r`) from it, on your machine. Do not open issues or pull requests that contain game data.

Turnbuckle Dive is a fan project. It is not affiliated with or endorsed by THQ, AKI Corporation, Nintendo, WWE or
any rights holder of WCW or nWo. All trademarks belong to their owners.

## Building

These steps take you from an empty folder to the game running in a window. They are for Linux, or for WSL on Windows
(the Windows Subsystem for Linux, which runs Ubuntu inside Windows), and they were written on Ubuntu 24.04. To build a
Windows `.exe` instead, see [Building on Windows](#building-on-windows) further down.

### What you need

- A terminal on Linux, or the Ubuntu terminal of WSL.
- An internet connection the first time you build: the build downloads SDL3 and a few small libraries.
- Your own copy of the game as a `.z64` ROM file. Only one version of the game is supported: its SHA-1 checksum is
  `e1711a2511394b9357b5f1ac8ca5cc17bd674836`. To see your file's checksum, run `sha1sum yourgame.z64`.

### Step 1: install the tools

```
sudo apt update
sudo apt install git python3 build-essential gdb cmake ninja-build pkg-config libpng-dev libglew-dev libgl-dev \
    libegl-dev libgles-dev libzip-dev zipcmp zipmerge ziptool nlohmann-json3-dev libtinyxml2-dev libspdlog-dev \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
    libxkbcommon-dev libwayland-dev libdecor-0-dev libpulse-dev libasound2-dev libudev-dev libdbus-1-dev
```

This installs git, the C and C++ compiler (GCC), the build tools (CMake and Ninja), the debugger (gdb), and the
libraries the program uses for its window, graphics, sound and game pads. Python 3 writes part of the game's C during
the build.

### Step 2: get the code

The port is built from two repositories, side by side in one folder:

- **turnbuckle-dive** (this repository): the port. It brings in [LibUltraShip](https://github.com/Kenix3/libultraship)
  as a *git submodule*, a repository inside this one, in `lib/libultraship`.
- **source**: the game's own C code, from the decompilation, on its branch `port-groundwork`. The build compiles the
  game's C straight from this folder, so this repository keeps no copy of it.

Make a folder for both, go into it, and clone them:

```
mkdir revenge-port
cd revenge-port
git clone --recursive https://github.com/soulsdweeb212/turnbuckle-dive.git
git clone --branch port-groundwork https://github.com/soulsdweeb212/wcw-nwo-revenge.git source
```

`--recursive` downloads the submodule as well. If you cloned without it, run `git submodule update --init` in the
`turnbuckle-dive` folder.

The decompilation must be named `source` and sit next to `turnbuckle-dive`, because that is where the build looks for
it. You now have:

```
revenge-port/
├── source/            the decompilation: the game's C code
└── turnbuckle-dive/   the port: this repository
```

To keep the decompilation somewhere else, add `-DTD_DECOMP_DIR=/path/to/it` to the `cmake --preset` command in step 4.

### Step 3: put your ROM in place

Still in `revenge-port`, copy your ROM into the decompilation's folder under the name `baserom.z64`:

```
cp /path/to/yourgame.z64 source/baserom.z64
```

The program and the tests look for it there. The decompilation's `.gitignore` lists it, so git never adds it to a
commit.

### Step 4: build

From here on, every command runs in the `turnbuckle-dive` folder:

```
cd turnbuckle-dive
cmake --preset debug
cmake --build --preset debug
```

The first command, *configure*, sets up the build folder `build/debug`. On the first run it downloads the libraries,
then applies the port's fixes to LibUltraShip (the files in `cmake/patches/libultraship`; `git status` does not list
the files they change). After that it works offline. Among its messages, look for the lines that start with
`Game code:`. This one means the game's code is part of the build:

```
-- Game code: compiled from /home/you/revenge-port/source
```

If a line says `Game code: not built (...)` instead, the text in brackets says what is missing. Without the game's
code, the program can only check your ROM.

The second command compiles everything and puts the programs in `build/debug`.

### Step 5: play

```
./build/debug/turnbuckle-dive
```

On its first start the program finds your ROM in `source/baserom.z64`, checks it, and writes the game's *archive*,
`revenge.o2r`, into `build/debug`. From then on it starts from the archive and no longer needs the ROM
([How the port runs the game](docs/game-code/how-the-port-runs-the-game.md), "The game's archive"). It keeps all its
files in that folder: the archive, its settings, the save file and its logs. A ROM somewhere else can be given as the
first argument (`./build/debug/turnbuckle-dive /path/to/yourgame.z64`) or with the `TD_ROM` environment variable.

Under WSL, the program draws with your graphics card through Direct3D 12 when WSL can reach it, and prints a line
that starts `WSL:`. To draw with the processor instead, start it with `GALLIUM_DRIVER=llvmpipe` in front of the command.

Press F1 for the menu bar: the settings, the controls and the developer tools.

### Step 6: run the tests

```
ctest --preset debug
```

This runs every test. Tests that need the ROM are listed as skipped when there is none. [docs/TESTING.md](docs/TESTING.md)
explains what each test checks, what the programs should show, and what happens inside a program from its start to
its end.

### Build presets

A *preset* is a named set of build settings, kept in `CMakePresets.json`. Each one builds into its own folder,
`build/<preset>`, so they never get in each other's way. Use the same name in all three commands:
`cmake --preset NAME`, `cmake --build --preset NAME` and `ctest --preset NAME`.

| Preset | What it builds |
| :-- | :-- |
| `debug` | No optimisation and full debug information. Use this one while working on the code. |
| `relwithdebinfo` | Optimised and still debuggable. The releases are built with it. |
| `asan` | `debug` with AddressSanitizer and UndefinedBehaviorSanitizer, which report memory errors and undefined behaviour as the program runs. |
| `order` | `debug` with the byte-order check ([docs/TESTING.md](docs/TESTING.md), "The byte-order check"). |
| `trace` | `debug` with the game trace ([docs/TESTING.md](docs/TESTING.md), "The game trace"). |

### The programs

The build makes three programs:

| Program | What it does |
| :-- | :-- |
| `turnbuckle-dive` | The game. |
| `hello` | Opens a LibUltraShip window and draws a test picture made of N64 drawing commands, at the game's 480x240 resolution shown at 4:3. `hello --check` checks that picture ([docs/TESTING.md](docs/TESTING.md)); `hello --frames 600` draws 600 frames and prints how long they took. |
| `viewer` | The asset viewer: draws a wrestler's head, an effect sprite and a 2D picture from your ROM with the game's own drawing code ([docs/VIEWER.md](docs/VIEWER.md)). |

`turnbuckle-dive` also has developer options. These four are the ones to know first:

| Command | What it does |
| :-- | :-- |
| `turnbuckle-dive --dev-match` | Plays a CPU-against-CPU match with the game's own code, straight away, without the menus. F5 shows the Match Inspector: a live table of the wrestlers and a map of the ring ([The match](docs/game-code/the-match.md)). |
| `turnbuckle-dive --extract revenge.o2r` | Writes the game's archive from your ROM, then stops. |
| `turnbuckle-dive --archive revenge.o2r` | Starts from that archive instead of the ROM. It works with every other option. |
| `turnbuckle-dive --res 0x3` | Loads only resource 3 (the id can also be written in decimal) and prints its size and first 16 bytes. |

### Debugging in an editor

**VS Code** (connected to WSL):

1. Open the `turnbuckle-dive` folder, and install the C/C++ and CMake Tools extensions it suggests.
2. In the Run and Debug view, pick an entry from the list below and press F5. VS Code builds that program and starts it
   under the debugger. The first time, CMake Tools asks for a configure preset: pick Debug. F7 only builds.

| Entry | What it starts |
| :-- | :-- |
| Debug Turnbuckle Dive | The game, as a player starts it. |
| Debug Turnbuckle Dive: one resource | Asks for a resource id and loads only that resource. |
| Debug Turnbuckle Dive: dev match | The developer match. |
| Debug Turnbuckle Dive: dev match, choose the wrestlers | The developer match, after asking for the wrestlers, whose moves each one uses, and who plays the first one. |
| Debug Turnbuckle Dive: dev boot | The game from its start up to its menus, so that a match chosen there runs under the debugger. |
| Debug Turnbuckle Dive: dev match (asan preset) | The developer match, built with the `asan` preset. |
| Debug hello window | `hello`. |
| Debug asset viewer | `viewer`. |

To stop inside the game's own code, open one of its files with File, Open File (for example
`source/src/main/decompressLzss.c`, the game's decompressor), click left of a line number to set a breakpoint, and
start "Debug Turnbuckle Dive: one resource" with the id `0x3`, a packed resource, so the loader unpacks it. It stops
there, with the game's variables in the Variables view. "Debug Turnbuckle Dive" itself starts from the archive, which
holds every resource already unpacked, so it never reaches the decompressor.

**Visual Studio 2022**: install the "Linux and embedded development with C++" workload, and in WSL run
`sudo apt install rsync zip` as well (Visual Studio copies files with them). Open the `turnbuckle-dive` folder and
pick the WSL target in the toolbar. Visual Studio uses the same presets, and debugs with gdb inside WSL.

### Getting the latest code

To update later, run these in the `turnbuckle-dive` folder:

```
git -C lib/libultraship checkout -- .
git pull
git submodule update --init
git -C ../source pull
cmake --preset debug
cmake --build --preset debug
```

The first line takes the port's fixes back out of LibUltraShip, so that git can move the submodule to the version the
new code expects. The `cmake --preset` line applies them again.

### More documentation

| Page | What it explains |
| :-- | :-- |
| [docs/GAME_CODE.md](docs/GAME_CODE.md) | Start here: how the port runs the game's own code, with a page for each part (drawing, the boot and menus, sound, controllers, the match, the F1 windows, testing). |
| [docs/TESTING.md](docs/TESTING.md) | Each test and check, and what happens inside a program from its start to its end. |
| [docs/CHARACTERS.md](docs/CHARACTERS.md) | The game's 88 characters by id (`0xBNN`), with their names. |
| [docs/PROFILES.md](docs/PROFILES.md) | The profiles that decide how the characters fight, all 76 of them. |
| [docs/VIEWER.md](docs/VIEWER.md) | The asset viewer. |
| [docs/CI.md](docs/CI.md) | The automatic builds on GitHub, and the releases. |

### Building on Windows

The game's C is written in GNU C, which Visual Studio's own compiler (cl) cannot compile. So on Windows it is built
with clang-cl, the Clang compiler that Visual Studio can install. This is how the releases build the Windows `.exe`.

1. Install Visual Studio 2022 with the "Desktop development with C++" workload, and in that workload tick the
   "C++ Clang Compiler for Windows" component. Install Git for Windows and Python 3 too.
2. Open the "x64 Native Tools Command Prompt for VS 2022" (Start menu, Visual Studio 2022 folder). It sets up the
   64-bit compilers; the "Developer PowerShell" does not.
3. Clone both repositories on the Windows side, as in step 2 above (a copy inside WSL cannot be built from Windows),
   and put your ROM in as `source\baserom.z64`.
4. In the `turnbuckle-dive` folder, build and test:

```
cmake --preset windows-clang-relwithdebinfo
cmake --build --preset windows-clang-relwithdebinfo
ctest --preset windows-clang-relwithdebinfo
build\windows-clang-relwithdebinfo\turnbuckle-dive.exe
```

The first configure downloads vcpkg into `build\_vcpkg` and builds the libraries with it. The presets
`windows-debug` and `windows-relwithdebinfo` use Visual Studio's own compiler, which cannot compile the game's C, so
they build the program without the game. [docs/CI.md](docs/CI.md) explains how each build works.

## Continuous integration

After every push, GitHub builds and tests the project on Linux and on Windows. [docs/CI.md](docs/CI.md) explains how it
works, what each step does, how to run the same steps on your own computer (including a native Windows build), and how
to add to it.

## Licence

The code in this repository is MIT licensed (see [LICENSE](LICENSE)). It builds on LibUltraShip and its Fast3D renderer
(MIT), SDL3 (zlib licence), Dear ImGui (MIT), and the other libraries LibUltraShip uses, each licensed by its
authors. Every release carries their notices in `THIRD-PARTY-NOTICES.txt`, beside the program
(`tools/third_party_notices.py` collects them from the build).

## Thanks

A shout-out to the [LibUltraShip](https://github.com/Kenix3/libultraship) developers and contributors: Turnbuckle Dive
runs on their work.
