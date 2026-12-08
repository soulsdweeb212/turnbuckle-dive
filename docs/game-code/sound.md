# Sound

This page explains how the game's music and sound effects play on the PC, the two sound windows, and how to check the
port's sound against the original game.

## In short

- The game's own code asks for songs and effects, as it did on the N64. The port's *music player* (the code that reads
  a song's notes) and *synthesizer* (the code that turns notes into sound) answer.
- Sound plays in the game's window: when the game is started normally, and with `--dev-boot`. There is none with
  `--headless`, with a pad script or a pad file to replay, or in the developer match (`--dev-match`).
- **Sound Player** (F1, Enhancements, Sound Player) plays any song, effect or menu sound through the game's own
  functions.
- **Sound Test** (F1, Debug, Sound Test) plays the sound banks' raw samples on the synthesizer alone.
- `--sound-replay` and `--sound-lockstep` compare the port's sound with a recording of the original game made in
  Project64. Project64 is an emulator used only as a measuring tool on the developer's computer; it is never part of
  the port.

## How to use the Sound Player

1. Start the game normally, or with `--dev-boot`. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive
   ```

2. Press F1 to show the menu bar. Open **Enhancements**, then **Sound Player**. If the run has no sound, the window
   says so and shows nothing else.
3. Pick a tab: **Songs**, **Sound effects** or **Menu sounds**. Each row has a **Play** button. While the sound plays,
   the button reads **Stop**.
4. Play a song. The song playing fades out first, then yours starts. While yours plays, the game's own songs wait.
5. Stop your song with **Stop the song** (or its row's **Stop**). The game's current screen then starts its own song
   again. Going to another screen does the same.

The window has no saved settings, except `gSoundPlayerShown` in `turnbuckle-dive.cfg.json` (whether it is open).

### The controls

| Control | What it does |
| :-- | :-- |
| Top line | "Song N is playing" (yours), "Starting song N", "Ingame is playing Song N" (the game's), "A song is fading out" or "No song is playing". |
| **Stop the song** | Stops the song you started; the game then plays its own again. |
| **Stop the effects** | Stops every sound effect. |
| **Fade** | 1 to 255 frames, 16 at first: how long the song playing fades out before the next starts. The game's menus use 1 to 16. |
| **Music volume** | 0 to 127: the game's own music volume, set with the game's [func_80003418][f-3418]. The game sets 127 at boot. |
| Songs: **Category** | Shows one kind of song: BGM, Menu BGM, Entrance, Unused or Misc. |
| Sound effects: **Volume** | 0 to 255, 128 at first. 128 plays the effect as written. A match scales some by distance. |
| Sound effects: **Category** | "Menu sound" (one of the menus' ids plays it, effects 90 to 132) or "Sound" (any other). |

- **Songs** lists songs 1 to 21 in the order the ROM stores them, with the resource each is kept in. The song table
  [below](#which-song-plays-where) says where each plays. Hover over "Where it plays" to see whether that was heard
  in a run of the game or only read from the code.
- **Sound effects** lists every effect that the game's effect table has, in the order the ROM stores them (not quite
  the order of their numbers), with each one's *priority* (which effect wins when all voices are busy).
- **Menu sounds** lists the menus' sound ids 0x401 to 0x42B, each with the effect number it plays.

## The Sound Test

F1, then **Debug**, then **Sound Test** opens a window that skips the game's code. It plays one raw sample of a sound
bank straight on the synthesizer, on its last voice.

1. Pick the **Bank** (Music or Sound effects) and the **Sample**. The window then sets the note that plays the sample
   as recorded (note 48 for most).
2. Set the **Note**, **Volume**, **Pan** (0 left, 64 middle, 127 right) and **Reverb** (how much goes to the game's
   reverb), each 0 to 127.
3. Press **Play**, and **Stop** to end it. Changes are heard at once while the sample plays.

Hover over the grey "info" box at the top for a reminder of what the window is for. The window remembers whether it is
open in `gSoundTestShown`.

## How it works

### Where the sound comes from

1. When sound is on, `sound_start` (`src/audio/sound.c`) reads from the ROM the game's two *sound banks* (its
   recorded instrument and effect samples), the pan gains and the game's reverb.
2. The game calls its music library: `MusStartSong`, `MusBankStartEffect2`, `MusAsk`, `MusHandleStop` and the others.
   On PC these are the port's own functions (`src/game_sdk.c`). They pass each call to the music player.
3. The music player (`src/audio/music.c`) reads each song's or effect's stream of notes and commands, 60 times a
   second. Each of these steps is a *player frame*. It tells the synthesizer what to play on each of its 24 voices.
4. The synthesizer (`src/audio/synth.c`) mixes the voices from the banks' samples, adds the reverb, and makes 16-bit
   stereo sound at 28,800 samples a second, the rate the game asks for.
5. `src/audio/sound_output.cpp` hands that sound to the window's sound device, through LibUltraShip.

Without sound, every song or effect gets handle 0 (nothing), and every question about what plays is answered 0 (no).
That is why scripted and replayed runs have no sound: the answer must not depend on the sound device's timing, or the
run would not go the same way each time. (See also [What the port provides](#sound).)

### How the game asks for a song

The menus and the match call [func_8000E55C][f-e55c] at every frame with the song they want.

1. If the song asked for is the one asked for last (`D_80036748`), nothing happens.
2. If another song still plays, the function fades it out over the given number of frames. It also sets `D_80036748`
   to 0, so the next call tries again.
3. Once nothing plays, the next call loads the new song's resource into the game's one song buffer, `D_800487F0`, and
   starts it.

### How the Sound Player borrows the songs

The game's screens ask for their own song at every frame. A song started by the window would be faded out at once. So
the window *holds* the songs while it has one (`game_sdk_hold_songs` in `src/game_sdk.c`):

1. **Play** takes the songs from the game and fades out the song playing (`sp_take_songs`).
2. Each frame, the window asks for its song with the game's own [func_8000E55C][f-e55c] (`sp_request_song`), until
   it has started. It gives up after 600 frames.
3. While the hold lasts, the game's calls that would start a song do nothing (`MusStartSong` gives handle 0). Its
   calls that would stop the window's song do nothing either.
4. On PC, [func_8000E55C][f-e55c] tells the port which song the screen asks for (`port_song_asked`).
5. The window gives the songs back (`sp_give_songs`) when you stop its song, when the song ends, or when the game moves
   on: another menu (`D_80038A90`, the menu on screen), the other overlay (menus or match), or a screen asking for a
   different song (`game_sdk_scene_changed`).
6. The screen then starts its own song again at its next call.

Effects need no hold. **Play** starts an effect with the game's [func_800032A4][f-32a4], as a match starts its
effects (`playEntitySound`). It plays a menu sound with [func_8000DEE4][f-dee4], as the menus do.

### Which song plays where

Three functions of the menus' code choose the songs: [func_800ABE60][f-be60] for the menus, [func_800BCD30][f-cd30]
for the scenes around a match, and [func_800AF978][f-f978] for the match's own song, which the match's main loop
[func_80090030][f-0030] then asks for.

- There are no wrestlers' own themes. Every entrance plays song 16 or 17, by the order the wrestlers come out.
- Outside Championship, the arena picks the match's song: arenas 0 to 4 play songs 1 to 5, any other arena song 6.
- In Championship, round n plays song n. The title match is always round 9, so it plays song 9. A shorter run (the
  port's `gChampionshipMatches` setting) starts at a later round.

| Song | Resource | Kind | Where it plays | Heard in a run |
| :-- | :-- | :-- | :-- | :-- |
| 1 | 0x218 | BGM | A match in arena 0 (the default); Championship round 1 | yes |
| 2 | 0x219 | BGM | A match in arena 1; Championship round 2 | |
| 3 | 0x21A | BGM | A match in arena 2; Championship round 3 | |
| 4 | 0x21B | BGM | A match in arena 3; Championship round 4 | |
| 5 | 0x21C | BGM | A match in arena 4; Championship round 5 | |
| 6 | 0x21D | BGM | A match in any other arena; Championship round 6 | |
| 7 | 0x21E | BGM | Championship round 7 | |
| 8 | 0x21F | BGM | Championship round 8 | |
| 9 | 0x221 | BGM | Championship title match (round 9) | |
| 10 | 0x223 | BGM | The demo when the title screen sits idle | yes |
| 11 | 0x224 | BGM | Ending credits | |
| 12 | 0x210 | Menu BGM | Main menu, mode menus, character select | yes |
| 13 | 0x211 | Menu BGM | Costume Change | yes |
| 14 | 0x212 | Menu BGM | Option | yes |
| 15 | 0x213 | Menu BGM | The screen after a match | |
| 16 | 0x214 | Entrance | The first wrestler's walk-out (and the third in a battle royal) | yes |
| 17 | 0x215 | Entrance | The second wrestler's walk-out (and the fourth in a battle royal) | yes |
| 18 | 0x216 | Misc. | An after-match scene that shows the opponents | |
| 19 | 0x220 | BGM | Winning a title: the ceremony and the screen after it | |
| 20 | 0x217 | Menu BGM | The screen after a Championship match | |
| 21 | 0x222 | Unused | The game never asks for it | |

The resource numbers come from the game's song table, `D_80030D0C` (one resource id for each song number).

### How the port makes the sound

The port's sound is its own code, in `src/audio/`. It does not run the N64's audio library or microcode. It does on
the CPU what they did, and was compared with the original sample by sample ([sound](sound.md)).

**The sound banks** (`src/audio/sound_bank.c`). The game has two banks of samples in the ROM: the music's 54 samples
and the effects' 147. The port reads each bank once into PC records: for each sample its loop, its *ADPCM* codebook
(ADPCM is the N64's way of packing sound samples) and its tuning. The sample data stays in the ROM and is decoded as it
plays (`src/audio/vadpcm.c`). The test `sound_bank` checks both against the ROM.

To listen to the samples, `turnbuckle-dive --sound-dump DIR` writes every sample to DIR as a WAV file, at the game's
output rate of 28800 Hz, with `samples.txt` listing them. A sample has no pitch of its own (the music plays it at each
note's pitch), so these files check the decoding, not the music.

**The synthesizer** (`src/audio/synth.c`) plays 24 *voices*. Each voice streams one sample from the ROM, a frame at a
time, going round its loop, at a pitch, with a volume, a pan and a reverb send. It makes stereo sound at 28800 Hz in
*sub-frames* of 184 samples. It copies the N64 in these ways:

- **Reading between samples.** It uses the microcode's four-point filter, whose 64 rows of weights are in the ROM. The
  filter trails the samples read by four, so a sample is heard about three samples after it is read. Even at the
  sample's own pitch it mixes in the neighbours a little, which softens the highest sounds.
- **Volume.** The volume a voice gets is squared. The left and right levels move to new values in straight lines, a
  step every 8 samples, over a ramp of whole sub-frames (a ramp of 480 samples becomes 552).
- **When changes arrive.** Changes reach a voice in groups, at sub-frame boundaries. A change that follows another in
  the same group, or comes at the start of an audio frame, finds the levels already at their target. So a note whose
  pan or pitch changes with its volume starts at once, without a fade. Starting a sample keeps the voice's levels;
  stopping a voice sets its level to almost nothing. (`SynthLevels` in `src/audio/synth.h` says it in full.)
- **Timing.** A change is heard from the sub-frame boundary nearest to its time. The N64 makes sound in audio frames
  of 552 or 368 samples, chosen at each video frame by how much its audio interface still has to play. The synthesizer
  models that choice (`next_frame_length`).
- **Mixing.** Whole numbers with 15 fractional bits, rounded. Each voice is added into 16-bit sums that saturate as it
  is added, as on the N64, from the last voice to the first.
- **Reverb.** The game's "big room", read from the ROM: one delay line of 4000 samples. The sound sent to the reverb is
  written into it as (left + right) x 0.707. Four sections each read and write the line at two places: an all-pass
  filter, two all-pass filters whose output is heard, and a comb filter with a low-pass filter that feeds back into the
  line's start. The output joins both sides.

The synthesizer calls the music player at the sub-frame boundary nearest to the time it asked for. At each game frame,
`port_present` hands the sound device as much as it wants (`src/audio/sound_output.cpp`, through LibUltraShip's audio
player, opened at 28800 Hz). The test `synth` checks it: the filter at pitch 1, no seam at a loop, the right length at
other pitches, the pan, the reverb and the player's timing. The F1 menu's Debug, Sound Test window plays any sample at a
note, volume, pan and reverb send.

**The music player** (`src/audio/music.c`) does what the game's music library, libmus, does. The game's calls to
libmus go to it (`src/game_sdk.c`).

1. The synthesizer calls it 60 times a second.
2. It has 24 channels; channel i always plays on voice i. A song takes one channel for each of its lines, an effect
   one. An effect may start a second effect, which answers to the first one's handle.
3. Each frame, every channel's clock moves on by its tempo, and the channel reads the notes and commands that are due.
4. Its envelope, vibrato, wobble, pan sweep, portamento and pitch bend then set the voice's pitch, volume and pan.
5. Songs are read where the game loaded them, in the ROM's byte order. Effects come from the game's effect table in
   the ROM.

The decompilation's notes `notes/sound_player_sequencer.md` and `notes/sound_player_voices.md` describe how each part
behaves. The test `music` checks the player. `turnbuckle-dive --music-dump DIR` writes each song, played by it, to DIR
as a WAV file.

The sound reaches the sound device only in the game's window: the player's game, or `--dev-boot` without
`--headless`, and only when the run has no pad script (`--pad-script`) and no recorded pads (`--replay-pads`). In any
other run, unless `--sound-lockstep` drives the sound in step with a recording ([sound](sound.md)), libmus's functions
answer as if nothing played. The game asks whether its music still plays before it starts the next song. With sound
on, that answer would depend on the sound device's timing, and a scripted run would not repeat.

## Comparing the sound with the original

These recipes play the original game in Project64 with a script that writes down everything its sound does. The port
then makes the same sound, and `tools/sound_compare.py` compares the two. Project64 is only a measuring tool on your
own computer: it never becomes part of Turnbuckle Dive.

The scripts are kept out of both repositories, in the decompilation's folder
`notes/gameplay_route/work/reference/out/pj64/Scripts/`. The recordings are made from your ROM: keep them out of the
repository.

The commands below assume the decompilation sits beside `turnbuckle-dive` (as `../source`), and Project64 in
`C:\n64\pj64`. Change the paths if yours differ.

### Recording the boot's sound

1. Set up Project64 once, as in [Setting up Project64](testing-and-debugging.md#setting-up-project64-once).
2. Copy the sound script into Project64's `Scripts` folder. From the `turnbuckle-dive` folder:

   ```
   cp ../source/notes/gameplay_route/work/reference/out/pj64/Scripts/td_sound.js /mnt/c/n64/pj64/Scripts/
   ```

3. Keep a copy of Project64's `Config/Project64.cfg`. Then add this line under `[Debugger]` in it:

   ```
   Autorun Scripts=td_sound.js
   ```

4. Remove any `config.json` left in `C:\n64\out\sound\` from a match recording. Optional: write `{"last": N}` there
   to stop at frame hand-off N instead of 2400. (A *frame hand-off* is the moment the game hands a finished frame
   over to be drawn.)
5. Start Project64 with the ROM. Give no input. Wait for `C:\n64\out\sound\done.txt`; the script then pauses the
   emulator. Close Project64.
6. Put your copy of `Project64.cfg` back.
7. Let the port play the same calls, and compare. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --sound-replay /mnt/c/n64/out/sound
   python3 tools/sound_compare.py /mnt/c/n64/out/sound --wav
   ```

`--sound-replay` runs no game code. It reads the game's calls from the recording and makes them on the port's music
player at the same player frames. It uses the N64's audio buffer lengths from the recording, so changes land at the
same moments.

### What the files hold

The script writes into `C:\n64\out\sound\`:

| File | What it holds |
| :-- | :-- |
| `calls.txt` | One line per event, each with the player frames so far. `a`: a call from the game to its music library. `r`: the answer to the game's last question (`MusAsk`, `MusHandleAsk`). `s`: a call from the library to the synthesizer, for one voice (start, stop, vol, pitch, pan, fx). `b`: the length of a sound buffer handed to the N64's audio output. `h`: a frame hand-off, with the match frame. `m`: the match begins (match recordings only). |
| `song_F.bin` | Each song as the game loaded it (0x8000 bytes), named by the player frame F it started at. |
| `audio.raw` | The sound itself: 16-bit stereo, big-endian, 28,800 samples a second. |
| `done.txt`, `sound_log.txt` | Written at the end; progress and errors. |

The port writes beside them: `port_calls.txt` (its own lines in the same form), `port_audio.raw` (16-bit stereo,
little-endian) and, with `--sound-lockstep`, `port_song_F.bin`.

### Reading the result

`tools/sound_compare.py DIR` prints, in order:

1. With `--sound-lockstep` only: the game's calls and answers, side by side, "N of M the same". Songs are compared
   byte for byte.
2. The synthesizer calls: "N of M the same", then the first that differ, with the frame, the voice and both lines.
   `--show N` sets how many differences it prints (20 at first).
3. The sound: how far apart the two recordings start, then one line for every five seconds. Each line gives the
   loudness of each, their difference in dB, and how alike they are (1.000 means the same sound).

`--wav` also writes `original.wav` and `port.wav` into DIR, lined up, to listen to.

A good run shows every call the same and the sound alike to 1.000 throughout, 0.0 dB apart. The differences left are
a few steps in 32,768. They come from rounding in the N64's audio *microcode* (the small program its signal processor
runs to mix sound).

### Recording a match's sound

A match also shows the game's own calls (crowd, hits, the song, the volumes it sets), and the answers it gets when it
asks whether something still plays. This recipe records the developer match that
[Comparing with the original game](testing-and-debugging.md#1-comparing-with-the-original-game) plays, with the same pad file.

1. Prepare `C:\n64\out\lockstep\` as in steps 2 and 3 of
   [Comparing the developer match](testing-and-debugging.md#comparing-the-developer-match): the match's pad
   file and `config.json`.
2. Project64 runs only one autorun script. So make one script of the two, each wrapped in its own function so their
   names stay apart. From the `turnbuckle-dive` folder:

   ```
   S=../source/notes/gameplay_route/work/reference/out/pj64/Scripts
   { echo '(function () {'; cat $S/td_lockstep.js; echo '})();'
     echo '(function () {'; cat $S/td_sound.js; echo '})();'; } > /mnt/c/n64/pj64/Scripts/td_match_sound.js
   ```

3. Write `{"match": true}` into `C:\n64\out\sound\config.json`.
4. Set `Autorun Scripts=td_match_sound.js` under `[Debugger]` in `Config/Project64.cfg` (keep a copy first).
5. Start Project64 with the ROM. Wait for `C:\n64\out\sound\done.txt`, then close Project64. Put `Project64.cfg` back.
6. Play the same match in the port, in step with the recording, and compare. From the `turnbuckle-dive` folder:

   ```
   ./build/debug/turnbuckle-dive --dev-match --headless --no-idle-randoms --players 1 --time-limit 0 \
       --replay-pads /mnt/c/n64/out/lockstep/bot4.pads --sound-lockstep /mnt/c/n64/out/sound
   python3 tools/sound_compare.py /mnt/c/n64/out/sound --wav
   ```

With `"match": true`, the sound script writes `m` and `h` lines for the match only. It stops 50 frame hand-offs after
the match reaches its end (phase 4), before `td_lockstep.js` would stop (60).

A good run shows every game call and answer the same, at the same player frames, and the song the same to the byte.
Every synthesizer call is the same, and the sound is alike to 1.000 throughout. What is left is the microcode's
rounding again, mostly on the song's drum hits.

To record a run from the boot through the menus instead, see
[A match from the menus](testing-and-debugging.md#comparing-a-match-from-the-menus).

### How the lockstep works

On the N64, the music player runs on its own, once per screen refresh, whatever the game is doing. On PC it runs only
when sound is made. With `--sound-lockstep DIR`, the port makes its sound on demand instead
(`src/audio/sound_replay.c`), so its game meets its music player at the same moments as the original's did:

1. It reads `calls.txt` and starts the sound with no sound device. The sound goes to `port_audio.raw`, cut into the
   N64's audio buffer lengths from the recording.
2. For a match, it first plays the original's calls from before the match (the boot's), which the developer match
   leaves out. A boot recording (no `m` line) skips this: the port's own boot makes those calls.
3. Then it watches the port's own game. Before each of the game's calls to its music library, it makes sound up to the
   player frame at which the original made the same call.
4. At each frame hand-off, it makes sound up to the player frame of the original's hand-off.
5. So each question ("does this still play?") is asked at the same moment as on the N64. The port's game, not the
   recording, makes the calls: the comparison shows whether they are the same calls, at the same moments, with the
   same answers.
6. The developer match sets the master volumes at its start, where the original's boot did. Such a call stands in for
   the boot's and is written as a `p` line.
7. Calls after the recording's last hand-off are written as `x` lines; there is nothing to compare them with.
8. At the end it prints how many of the original's calls the port's game made in the same order, how many questions
   got the same answer, and how many hand-offs it followed.

## Other sound options

Each runs from the `turnbuckle-dive` folder, for example `./build/debug/turnbuckle-dive --music-dump build/debug/songs`.

| Option | What it does |
| :-- | :-- |
| `--sound-dump DIR` | Writes every sample of the two sound banks as a WAV file (`music_NNN.wav`, `effect_NNN.wav`), and `samples.txt` with each one's ROM address, size, type, loop and tuning. The folder must exist. Then it stops. |
| `--music-dump DIR` | Plays each song 1 to 21 on the port's music player and writes `song_NN.wav` (90 seconds, or until the song ends) and `songs.txt`. Then it stops. Needs a build with the game's code. |
| `--sound-replay DIR` | Replays a recording of the original's sound calls (above). Then it stops. |
| `--sound-lockstep DIR` | With `--dev-match` or `--dev-boot`: makes the sound in step with a recording (above). |

## The game's functions on this page

`func_800AF978`, which turns the menus' choices into the match's settings (among them the arena, which picks the
song), is explained on [The boot and the menus](boot-and-menus.md); `func_80090030`, the match's main loop, on
[The match](the-match.md).

### func_80003120: starts the sound (address 0x80003120)

Sets the starting volumes. On the N64 it also loads the sound banks.

```
func_80003120():
    on N64: copy the sound banks from the ROM into memory and start the music library (MusInitialize)
    on PC: the port's own music player reads the banks itself (src/audio/), so this part is left out
    set the songs' volume to full (a small helper stores it in D_800482D8)
    set D_800482DA, the sound effects' volume, to 0x7FFF, and pass it on (MusSetMasterVolume)
```

File: `source/src/main/func_80003120.c`.

### func_8000E55C: asks for a song (address 0x8000E55C)

The menus and the match call it at every frame with the song they want.

```
func_8000E55C(song, fade, on):
    if song is 22 or more: do nothing
    if "on" is 0: ask for song 0 (no song)
    on PC: tell the port which song the screen asks for (port_song_asked)
    make "fade" at least 2 frames
    if song is not D_80036748 (the song asked for last):
        if no song plays now (func_800033F8):
            D_80036748 = song
            find the song's resource in the song table D_80030D0C
            if it has one:
                load it into the song buffer D_800487F0 with the game's resource loader
                start it (func_8000337C)
        else:
            D_80036748 = 0, so a later call tries again
            fade out the song playing over "fade" frames (func_800033C0)
```

File: `source/src/main/func_8000E55C.c`.

### func_800033F8: says whether a song plays (address 0x800033F8)

Tells the game whether a song is still playing.

```
func_800033F8():
    ask the music library whether anything of class 2, the songs, still plays (MusAsk(2))
    return 1 if so, else 0
```

File: `source/src/main/func_800033F8.c`.

### func_8000337C: starts the loaded song (address 0x8000337C)

Starts the song that func_8000E55C has just loaded into the song buffer.

```
func_8000337C(song):
    if "song" is given (on PC: the song buffer's address):
        stop the game's song at once (func_800033C0 with a fade of 0)
        start "song" with the music library (MusStartSong)
        keep its handle in D_8002EED0 (the handle of the game's song)
    return D_8002EED0
```

File: `source/src/main/func_8000337C.c`.

### func_800033C0: fades out the game's song (address 0x800033C0)

Fades out the song the game started, if there is one.

```
func_800033C0(fade):
    if D_8002EED0 (the handle of the game's song) is not 0:
        stop that song, fading over "fade" frames (MusHandleStop)
        D_8002EED0 = 0
```

File: `source/src/main/func_800033C0.c`.

### func_800032A4: starts a sound effect (address 0x800032A4)

Starts one sound effect. A match's sounds (`playEntitySound`) and the menu sounds go through it.

```
func_800032A4(number, volume, pan, restart, priority):
    start effect "number" of the effects bank D_800482D4 (MusBankStartEffect2), with those values
        (volume 128 plays it as written; the Sound Player passes pan 128, restart 0, priority -1)
    on PC: return the effect's handle (the N64 code leaves it in a register for the caller)
        and D_800482D4 is 0: the port's music player already has the bank
```

File: `source/src/main/func_800032A4.c`.

### func_8000DEE4: plays a menu sound (address 0x8000DEE4)

Plays a menu sound by the id the menus use, or an effect by its number.

```
func_8000DEE4(id):
    if id is a menu sound id (0x401 to 0x42B):
        look up its effect number in the menus' table (on PC: D_80030EA2[id - 0x401]; the N64 reads the same
            bytes as D_800306A0[id])
    else:
        the id is the effect number itself
    if the effect number is 0 to 0x96:
        start it at volume 128 and pan 128 (func_800032A4)
        switch its reverb off (MusHandleSetReverb)
    return the effect's handle (0 when none played)
```

File: `source/src/main/func_8000DEE4.c`.

### func_80003418: sets the music volume (address 0x80003418)

Sets the game's music volume.

```
func_80003418(volume):
    if volume is 0 or more:
        D_800482D8 (the music volume the game keeps) = volume x 256, plus 0xFF when it is not 0
        give it to the music library as the songs' master volume (MusSetMasterVolume(2, D_800482D8))
```

File: `source/src/main/func_80003418.c`.

### func_800ABE60: picks the menus' song (overlay 1, address 0x800ABE60)

Asks for the song of the menu or scene on screen. Overlay 1 is the menus' code: an *overlay* is code the game loads
into one shared memory area only when it needs it.

```
func_800ABE60():
    fade = 8 frames
    if D_800E7C90 (the scene around a match on screen; 0 for none) is set:
        song = the scene's song (func_800BCD30)
    else, by D_80038A90 (the menu on screen):
        menus 0 and 0x17: no song asked for
        menu 0x16: song 0 (silence)
        menu 0xF: song 19 when bit 0x800 of the match mode (D_8007EF30 + 8) is set
                  else song 20 in Championship (bit 0x8000), unless D_8007E228 + 0x620 has bit 0x200 or 0x1
                      (not traced yet)
                  else song 15
        menus 0x10 and 0x11: song 14 in one case (a value in D_800E7B67; not traced yet),
                  else song 19 when bit 0x800 of the match mode is set, else song 15
        menus 9 and 0xA: song 14, fade 32
        menus 0x12 and 0x13: song 13, fade 32
        menus 0xD and 0xE: song 12, or song 13 with fade 32 when the match mode's low 4 bits are 8
        any other menu: song 12
    keep the choice in D_800E7530
    if there is a song: ask for it (func_8000E55C(song, fade, 0x50))
```

File: `source/src/code_80090000/func_800ABE60.c`.

### func_800BCD30: picks the song of a scene around a match (overlay 1, address 0x800BCD30)

Picks the song of a scene before or after a match: the walk-outs, a title win, the ending credits.

```
func_800BCD30():
    by D_800E7C90 (the scene):
        scenes 0x1D to 0x21: song 19
        scenes 0x24 to 0x28: song 18
        scenes 0x38 to 0x3A: song 11
        scenes 2 and 3: song 16
        scenes 6 and 7: song 17 when bits 0x60 of the match mode (D_8007EF30 + 8) are set, else song 16
        scenes 4, 5, 8 and 9: song 17
        scenes 0xD to 0x14: no song (-1)
        scenes 0xA to 0xC, 0x15, 0x2F to 0x31 and 0x3C to 0x3E: song 0 (silence)
        scene 0x3B: fade the song out over 16 frames (func_8000E55C(0, 0x10, 0x50)); no song
        any other scene: fade the song out over 1 frame; no song
    return the song
```

File: `source/src/code_80090000/func_800BCD30.c`.

## Where the code is

| File | What it does |
| :-- | :-- |
| `src/dev/sound_player.cpp`, `.h` | The Sound Player window, and the song table (`kSongs`). |
| `src/dev/sound_player_game.c`, `.h` | The window's calls into the game's functions. It is compiled with the game's settings. |
| `src/dev/sound_test.cpp`, `.h` | The Sound Test window. |
| `src/game_sdk.c` | The game's music library calls on PC, and the hold on the songs. |
| `src/audio/sound.c`, `.h` | Starts the sound from the ROM; lets `--sound-lockstep` watch the game's calls. |
| `src/audio/music.c`, `.h` | The music player. |
| `src/audio/synth.c`, `.h` | The synthesizer. |
| `src/audio/sound_bank.c`, `.h` | Reads the two sound banks from the ROM. |
| `src/audio/vadpcm.c`, `.h` | Decodes the N64's compressed sample format (ADPCM). |
| `src/audio/sound_output.cpp`, `.h` | Hands the sound to the window's sound device. |
| `src/audio/sound_replay.c`, `.h` | `--sound-replay` and `--sound-lockstep`. |
| `src/audio/sound_dump.c`, `src/audio/music_dump.c` | `--sound-dump` and `--music-dump`. |
| `src/main.c` | The options, and when sound is on. |
| `tools/sound_compare.py` | Compares the port's sound with a recording. |
| `tests/test_sound_bank.c`, `tests/test_synth.c`, `tests/test_music.c` | Tests `sound_bank`, `synth` and `music` (skipped without the ROM). |

[f-0030]: the-match.md#func_80090030-the-match-loop-address-0x80090030-overlay-2
[f-32a4]: #func_800032a4-starts-a-sound-effect-address-0x800032a4
[f-3418]: #func_80003418-sets-the-music-volume-address-0x80003418
[f-be60]: #func_800abe60-picks-the-menus-song-overlay-1-address-0x800abe60
[f-cd30]: #func_800bcd30-picks-the-song-of-a-scene-around-a-match-overlay-1-address-0x800bcd30
[f-dee4]: #func_8000dee4-plays-a-menu-sound-address-0x8000dee4
[f-e55c]: #func_8000e55c-asks-for-a-song-address-0x8000e55c
[f-f978]: boot-and-menus.md#func_800af978-turns-the-menus-choices-into-the-matchs-settings-overlay-1-address-0x800af978
