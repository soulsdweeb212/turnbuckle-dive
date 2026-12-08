# Controllers

This page explains how you play the game with a game pad or the keyboard, how the game reads its controllers on the PC,
and how the tests press buttons without a person.

## In short

- LibUltraShip's *control deck* reads game pads and the keyboard through SDL, and gives the game up to four N64
  controllers, one per game pad, as the N64's four controller ports.
- The keyboard and each game pad have a default layout. F1, Settings, Input Editor changes it; the settings file
  `turnbuckle-dive.cfg.json` keeps it.
- The game reads its controllers once a frame (`func_80003E78`). The port fills in what the control deck says just
  before.
- For tests, a run can save every controller read to a *pad file* and give it back later (`--record-pads`,
  `--replay-pads`), follow a *pad script* (`--pad-script`), or let a *pad bot* press buttons at random (`--pad-bot`).
  The same file gives the same match every time.

## 1. Playing with a game pad or the keyboard

In the game itself, plug in a game pad or use the keyboard: the layout below applies to both, from the title screen
on. To play the developer match ([The match](the-match.md)) yourself, give it `--players 1`.

`--players 1` puts Sting on controller 1, against the CPU's Hogan. From the `turnbuckle-dive` folder:

```
./build/debug/turnbuckle-dive --dev-match --players 1
```

Controller 1 starts with Turnbuckle Dive's own defaults, which replace LibUltraShip's:

| N64 | Keyboard | Gamepad (Xbox names) |
|---|---|---|
| stick | arrow keys | right stick |
| d-pad | W A S D (up, left, down, right) | left stick, and the d-pad |
| A, B | H, Y | A, X |
| C up, down, left, right | I, K, J, L | Y, B, LB, RB |
| L, R, Z | U, O, Z | LT, RT, View |
| Start | space bar | Menu |

- The defaults apply while the settings file (`turnbuckle-dive.cfg.json`, beside the program) holds no mapping of its
  own, and when the Input Editor resets a controller.
- F1, Settings, Input Editor changes the mapping. The settings file then keeps the change.
- Each game pad gets its own controller, in the order the pads were plugged in. The first pad plays controller 1 (with
  the keyboard), the second controller 2, and so on. A pad keeps its controller while it stays plugged in. A pad
  plugged in later takes the lowest free controller. A fifth pad stays on controller 1.
- Controllers 2 to 4 get the game pad defaults the first time the program starts.
- With `--players 1` from the window's controllers, you press A on the results screen yourself.
- In a CPU-against-CPU match the controllers do nothing. The developer match presses A on controller 1 itself when the
  results screen waits for a button.

The pause menu (Start) can restart the match. The developer match then prints `the match started again`. The match
frame `D_800E2FAC` (the match's own frame count) counts on through a restart.

## 2. How the game reads the controllers

The port uses the game's own `osContInit` and the functions after it, in its own versions (`port_osContInit` and the
others in `src/game_sdk.c`). LibUltraShip's versions write past the game's 6-byte pad records, and post no message when
a read is done, which the game waits for. So the port does three things itself:

- **SDL's game pad part.** LibUltraShip would start it in its `osContInit`. So the program starts it itself, before the
  control deck starts (`src/context.cpp`). First it gives SDL the pad list of SDL_GameControllerDB
  (`gamecontrollerdb.txt`), which tells SDL where the buttons are on pads it has no mapping of its own for. The build
  copies the list beside the program; `lib/SDL_GameControllerDB` holds it with its zlib licence, and `CMakeLists.txt`
  names the commit it comes from. A newer list put in the program's folder (beside the settings) is read instead. A pad
  plugged in while the program runs is found then.
- **A controller for each pad** (`src/pad_ports.h`), as described under "Playing the match". The game is told which
  controllers are plugged in, controller 1 always. So in the menus a second player can join by plugging in a pad.
- **The Rumble Pak.** A controller whose pad can rumble has a Rumble Pak for the game. The game looks for one every few
  frames (`func_80003E78` calls `func_800042BC`), then starts and stops the pad's rumble through `osMotorInit` and
  `__osMotorAccess`. The program stops all rumble when it ends. The menus' Controller Pak check (`osPfsInitPak`, in
  `func_800BB360`) still answers "no pak". On the N64 it answers 10 for a Rumble Pak, which takes the menus down
  another branch; that branch is not yet checked on PC.

### Controller 1

When the game reads a controller, the boot asks these sources in order (`src/dev/dev_pads.c`, shared with the
developer match):

1. a pad file to replay (`--replay-pads`). When it ends, the program says so, and the controller reads as released;
2. a pad script (`--pad-script`);
3. the window's controllers, mapped as in the match (F1, Settings, Input Editor changes the mapping).

With none of them, as with `--headless` and no file, the controller reads as released. `--record-pads` saves every
read, whatever the source. In a run whose buttons all come from the window, each game pad plugged in also plugs in one
more controller. A run with a pad file or a script keeps controller 1 alone, so a pad file replays the same way.

The menus read the controllers once more, in their own way: see
[The boot and the menus](boot-and-menus.md#how-the-menus-read-the-controller).

## 3. Recording, replaying and scripting the controllers

### Pad files

A *pad read* is one moment where the game asks a controller for its buttons and stick.

- `--record-pads FILE` saves every pad read, in the order the game makes them, with the frame of each.
- `--replay-pads FILE` gives the game those reads again, so the match plays the same, frame for frame.

The file format, little-endian (the smallest byte first): the 8 letters `TDPADS02`, then 10 bytes per read: u32 frame,
u8 controller (0 to 3), u8 0, u16 buttons, s8 stick x, s8 stick y. A replay that reaches the end of the file before the
game stops reading fails the match. A read of the wrong controller stops the program: the file was recorded with other
options.

### Pad scripts

A pad script presses buttons on controller 1 at given frames. It needs `--players 1`.

- Each line is `FRAME BUTTONS [FRAMES]`.
- BUTTONS are names joined with `+`: `A`, `B`, `Z`, `START`, `L`, `R`, `DUP`, `DDOWN`, `DLEFT`, `DRIGHT`, `CUP`,
  `CDOWN`, `CLEFT`, `CRIGHT`.
- FRAMES is how long they stay held (1 if left out).
- Frames count from the match's first frame hand-off (the moment the game hands a finished frame to the port).
- `#` starts a comment.
- A script also gets the A that the results screen waits for.

`tests/pads/restart.txt` pauses the match and chooses the pause menu's restart:

```
600 START
660 DDOWN
700 A
740 DUP
780 A
```

The *pad bot* (`--pad-bot SEED`) is the other way to play without anyone at the keyboard. It holds the stick in one of
eight directions (or lets go) for 10 to 40 frames at a time. Now and then it presses A, B, R, Z, L or a C button. It
never presses Start, which would pause. It also gets the results screen's A.

Where controller 1's pad comes from, first match wins: a pad file to replay; then the window's controllers (with
`--players 1` and no script or bot); then the script; then the bot. A run with a pad file (to replay or record) or a pad
script keeps controller 1 alone and gives no Rumble Pak, so that it plays the same way every time.

## The game's functions on this page

### func_80003D20: starts the controllers (address 0x80003D20)

Finds the plugged-in controllers and starts the first controller read.

```
func_80003D20():
    point each of the 4 controller records D_8006E178 at its status slot in D_80048310
    find which controllers are plugged in (osContInit); this answer is returned at the end
    make the controller message queue D_800482F0
    for each of the 4 controllers:
        look for a Rumble Pak in it (a helper sets its bit in D_800484F3, one bit per controller with a Rumble Pak)
        if it has one: make sure its motor is off (__osMotorAccess)
        clear its three state bytes (D_800484F4, D_800484F8, D_800484FC)
    ask for the first controller read (osContStartReadData)
```

File: `source/src/main/func_80003D20.c`.

### func_80003E78: reads the controllers (address 0x80003E78)

Takes the latest controller reads, runs the Rumble Paks, and fills each player's buttons for the game.

```
func_80003E78(arg0):
    if D_800484F2 is 1 (reading is off): return
    wait for the last read to finish (a message on D_800482F0)
    keep last frame's pads: D_80048338 = D_80048320 (four 6-byte pad records)
    take the new reads into D_80048320 (osContGetReadData)
    if arg0 is 1 (and no reset is pending, D_8002EEC0 is 0):
        ask which controllers are plugged in (osContStartQuery, osContGetQuery into D_80048310)
    else:
        for each controller with a Rumble Pak (bit in D_800484F3):
            start, keep or stop its motor as D_800484F4 and D_800484FC say (__osMotorAccess)
        on four frames out of five: look at one controller for a Rumble Pak (func_800042BC), in turn
        on the fifth: ask which controllers are plugged in
    start the next read (osContStartReadData)
    for each controller i: fill D_8006E178[i] with the held buttons, the newly pressed and newly released
        buttons, and the stick; all zero when the controller is unplugged or its read failed
```

File: `source/src/main/func_80003E78.c`.

### func_800042BC: looks for a Rumble Pak (address 0x800042BC)

Checks one controller for a Rumble Pak and notes the answer.

```
func_800042BC(i):
    clear controller i's bit in D_800484F3 (the controllers with a Rumble Pak)
    if controller i is plugged in (bit in D_800484F0) and its status (D_80048310) shows something in its slot:
        if osMotorInit finds a Rumble Pak there:
            if it was not known before: switch its motor state off (D_800484F4, D_800484FC)
            set controller i's bit in D_800484F3
```

On PC `port_osMotorInit` answers "found" for a controller whose pad can rumble. File: `source/src/main/func_800042BC.c`.

### func_800BB360: the menus' pak check (address 0x800BB360, overlay 1)

Asks what is plugged into controller 1's slot.

```
func_800BB360():
    D_800DCFBC = osPfsInitPak on controller 1 (0 means a Controller Pak)
    if the answer is 10 (a pak, but not a Controller Pak):
        if osMotorInit finds a Rumble Pak there: D_800DCFBC = 0x40
    return D_800DCFBC   (the menus keep it in D_800E798C and choose screens by it)
```

On PC `osPfsInitPak` always answers 1, "no pak". File: `source/src/code_80090000/func_800BB360.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `src/context.cpp` | The window's start: the controller defaults, the game pad list, SDL's game pad part. |
| `src/pad_ports.h`, `pad_ports.cpp` | One N64 controller for each game pad. |
| `src/game_sdk.c` | What the game gets when it reads its controllers or looks for a Rumble Pak. |
| `src/dev/dev_pads.c`, `dev_pads.h` | Pad files, the pad script and the window's controllers in the developer modes. |
| `src/dev/dev_match.c` | The pad bot. |
| `tests/pads/` | The pad scripts of the tests. |
| `lib/SDL_GameControllerDB` | The game pad list (`gamecontrollerdb.txt`) with its licence. |
