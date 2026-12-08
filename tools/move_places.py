#!/usr/bin/env python3
"""Measures where the game puts the second wrestler of a paired move, and writes the table the Move Viewer starts its
second wrestler from, src/dev/move_places.inc (docs/game-code/moves-and-characters.md, "The Move Viewer", "Where the
second one stands").

How it measures. It plays matches with the developer match (turnbuckle-dive --dev-match --headless), the computer
playing every wrestler profile against others, alone and in battle royals, and some with the random pad bot, which
tries moves the computer seldom picks. Each match writes a wrestler log (--wr-log), which is measured and deleted at
once. In a log it finds every step of a paired move: a wrestler starts animation +0, +2, ... of an entry of its move
owner's table (the game's func_800D5438 picks them so), and another wrestler starts the animation after it (+1, +3,
...) within 3 frames. For each step it notes where the second one's root (its position, the point the game poses a
wrestler from) is from the first one's root, in the first one's terms: ahead along the way it faces, aside across it,
the second one's facing less the first one's, and how much higher it stands. It takes them at the last of frames 0, 4,
8 and 14 of the step that both still play, because in a few moves (catching a runner, the counters to strikes) the
game slides one of the two into place during the first frames; in the others the two stay as they started.

What the table holds. A step's place is a property of the move: the same move (the same move id, the game's own
number for a move) starts the two at the same place, whichever profile has it, within a unit or two. So the table
keeps, for each move id and step that the matches played, the median of its steps; and for each entry and step, the
median of its moves, for a move no match played. The numbers are measured from the game's play and hold no bytes of
the ROM, so the table is committed with the code.

Usage, from the repository folder:
    python3 tools/move_places.py ROM BINARY [--jobs N] [--keep FILE] [--out FILE]
    python3 tools/move_places.py ROM --steps FILE [--out FILE]

ROM is your ROM. BINARY is a build of turnbuckle-dive with the developer match (the debug preset's). The 414 matches
take about six minutes with 4 jobs (--jobs, the default 4); each job writes one log of about 70 MB at a time, in a
temporary folder, and deletes it once measured. --keep FILE also writes the measured steps, one line each, and
--steps FILE makes the table from such a file without playing. --out names the table (src/dev/move_places.inc).
"""
import argparse
import concurrent.futures
import math
import os
import pathlib
import statistics
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import res_digest  # noqa: E402
import wr_log  # noqa: E402

REPO = pathlib.Path(__file__).resolve().parent.parent
OUT = REPO / 'src' / 'dev' / 'move_places.inc'

PROFILE_FIRST = 0x12B  # the wrestlers' profiles: 0x12B, 0x12E, ... 0x20C; the move table after each, then the list
PROFILE_LAST = 0x20C
ENTRIES = 279  # entries of a move table
ROM_ENTRY_ANIMATIONS = 0x31170  # D_80030570: u16 [279], each entry's first value in a profile's animation list
ROM_BANKS = 0x39664  # D_80038A64: the addresses of the 10 character banks, lists of u16 profiles
BANKS = 10
MAIN_RAM_TO_ROM = 0x7FFFF400  # a main-segment address less this is its ROM address
ANIMATION_BASE = 0x110B  # an animation list's value plus this is the animation (func_800D5438)
FRAMES = (0, 4, 8, 14)  # the frames of a step that are looked at
NEAR = 3  # frames between the two starts of one step, at most
FULL_TURN = 0x1000


class Game:
    """What the measuring needs of the ROM: each entry's first value in an animation list, each profile's animation
    list and move ids, each character's profile, and which profiles are wrestlers'."""

    def __init__(self, rom_path):
        rom = res_digest.to_z64(pathlib.Path(rom_path).read_bytes())
        if rom is None:
            sys.exit('%s: not an N64 ROM' % rom_path)
        self.first = struct.unpack_from('>%dH' % ENTRIES, rom, ROM_ENTRY_ANIMATIONS)
        self.lists = {}
        self.move_ids = {}
        self.wrestler = {}
        for rid, _start, _end, _size, _packed, data in res_digest.resources(rom):
            if not PROFILE_FIRST <= rid <= PROFILE_LAST + 2:
                continue
            profile = PROFILE_FIRST + (rid - PROFILE_FIRST) // 3 * 3
            kind = (rid - PROFILE_FIRST) % 3
            if kind == 0:
                # Profile + 0x38, a 64-bit value: bit 1 or bit 41 makes the character a manager, valet or the like,
                # with no grapples (setUpWrestlerRecord).
                flags = struct.unpack_from('<Q', data, 0x38)[0]
                self.wrestler[profile] = not flags & (1 << 1 | 1 << 41)
            elif kind == 1:
                words = struct.unpack('<%dI' % (len(data) // 4), data)
                self.move_ids[profile] = [(words[e * 6 + 5] >> 5) & 0xFFF if any(words[e * 6:e * 6 + 6]) else None
                                          for e in range(len(words) // 6)]
            else:
                self.lists[profile] = struct.unpack('<%dh' % (len(data) // 2), data)
        self.profile_of = {}
        starts = [struct.unpack_from('>I', rom, ROM_BANKS + 4 * b)[0] - MAIN_RAM_TO_ROM for b in range(BANKS)]
        starts.append(ROM_BANKS)
        for b in range(BANKS):
            for e, at in enumerate(range(starts[b], starts[b + 1] - 1, 2)):
                profile = struct.unpack_from('>H', rom, at)[0]
                if PROFILE_FIRST <= profile <= PROFILE_LAST and (profile - PROFILE_FIRST) % 3 == 0:
                    self.profile_of[b << 8 | (e + 1)] = profile

    def entry_animations(self, profile, entry):
        values = self.lists[profile]
        end = self.first[entry + 1] if entry + 1 < ENTRIES else len(values)
        return values[self.first[entry]:end]


def matches(game):
    """The matches to play: (name, arguments). Every wrestler profile that a character of the first 7 banks plays
    with, against others in five rounds, in battle royals of four, and against the pad bot in two rounds."""
    firsts = {}
    for character in sorted(game.profile_of):
        profile = game.profile_of[character]
        if character >> 8 < 7 and game.wrestler.get(profile):
            firsts.setdefault(profile, character)
    ids = [firsts[p] for p in sorted(firsts)]
    out = []

    def add(args):
        out.append(('m%03d' % (len(out) + 1), ['--seed', str(1001 + len(out)), '--time-limit', '10'] + args))

    def other(q, b, step):
        if b == ids[q]:
            b = ids[(q + step) % len(ids)]
        return b

    for s in range(5):
        for q, a in enumerate(ids):
            add(['--wrestlers', '0x%03X,0x%03X' % (a, other(q, ids[(q * 7 + s * 11 + 1) % len(ids)], 1))])
    for q in range(0, len(ids), 4):
        add(['--battle-royal', '--wrestlers', ','.join('0x%03X' % ids[(q + t) % len(ids)] for t in range(4))])
    for s in range(2):
        for q, a in enumerate(ids):
            b = other(q, ids[(q * 5 + s * 13 + 3) % len(ids)], 2)
            add(['--players', '1', '--pad-bot', str(51 + len(out)), '--wrestlers', '0x%03X,0x%03X' % (a, b)])
    return out


def measure(game, path):
    """The paired steps of one wrestler log: (entry, step, profile, move id, ahead, aside, turn, rise) each."""
    log = wr_log.Log(path)
    fields = {name: offset for name, offset, _size in log.fields}
    data = log.data

    def at(i, k):
        return log.start + i * log.entry + 16 + k * log.record_size

    def get(i, k, name, fmt):
        return struct.unpack_from('<' + fmt, data, at(i, k) + fields[name])[0]

    n, records = log.frames, log.records
    anim = [[get(i, k, 'animId', 'h') for k in range(records)] for i in range(n)]
    started = [[i > 0 and anim[i][k] != anim[i - 1][k] for k in range(records)] for i in range(n)]
    steps = []
    for i in range(1, n):
        for a in range(records):
            if not started[i][a]:
                continue
            entry = get(i, a, 'moveId', 'h')
            owner = get(i, a, 'moveOwnerId', 'b')
            if not 0 <= entry < ENTRIES or not 0 <= owner < records:
                continue
            profile = game.profile_of.get(get(i, owner, 'characterId', 'H'))
            if profile is None or profile not in game.lists:
                continue
            values = game.entry_animations(profile, entry)
            index = [q for q, v in enumerate(values) if v + ANIMATION_BASE == anim[i][a]]
            if not index or index[0] % 2 or index[0] + 1 >= len(values):
                continue
            want = values[index[0] + 1] + ANIMATION_BASE
            for b in range(records):
                hit = None
                for j in range(max(1, i - NEAR), min(n, i + NEAR + 1)):
                    if b != a and started[j][b] and anim[j][b] == want:
                        hit = j
                        break
                if hit is None:
                    continue
                last = None
                for d in FRAMES:
                    f = max(i, hit) + d
                    if f >= n or anim[f][a] != anim[i][a] or anim[f][b] != want:
                        break
                    last = f
                if last is None:
                    break
                heading = get(last, a, 'heading', 'i')
                angle = heading * 2 * math.pi / FULL_TURN
                dx = get(last, b, 'x', 'f') - get(last, a, 'x', 'f')
                dz = get(last, b, 'z', 'f') - get(last, a, 'z', 'f')
                move = game.move_ids[profile][entry]
                steps.append((entry, index[0] // 2, profile, move if move is not None else -1,
                              dx * math.sin(angle) + dz * math.cos(angle), dx * math.cos(angle) - dz * math.sin(angle),
                              (get(last, b, 'heading', 'i') - heading) % FULL_TURN,
                              get(last, b, 'y', 'f') - get(last, a, 'y', 'f')))
                break
    return steps


def play(game, binary, rom, name, args):
    """Plays one match into a log of its own, measures it and deletes it."""
    with tempfile.TemporaryDirectory(prefix='td-move-places-') as home:
        log = os.path.join(home, name + '.wrlog')
        env = dict(os.environ, SHIP_HOME=home, SDL_AUDIO_DRIVER='dummy')
        run = subprocess.run([binary, '--dev-match', '--headless', '--no-watchdog', '--wr-log', log] + args + [rom],
                             env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if run.returncode != 0 or not os.path.exists(log):
            sys.exit('match %s (%s) failed:\n%s' % (name, ' '.join(args), run.stdout[-2000:]))
        return measure(game, log)


def turn_median(turns):
    """The median of facings (0x1000 a full turn), taken round the quarter that keeps them closest together."""
    best = None
    for centre in (0, 0x400, 0x800, 0xC00):
        near = [(t - centre + 0x800) % FULL_TURN - 0x800 for t in turns]
        spread = max(near) - min(near)
        if best is None or spread < best[0]:
            best = (spread, int(round(statistics.median(near) + centre)) % FULL_TURN)
    return best[1]


def place(steps):
    return (statistics.median(s[4] for s in steps), statistics.median(s[5] for s in steps),
            turn_median([s[6] for s in steps]), statistics.median(s[7] for s in steps), len(steps))


def table(steps, out, matches_played):
    by_move = {}
    for s in steps:
        if s[3] >= 0:
            by_move.setdefault((s[3], s[1]), []).append(s)
    moves = {key: place(group) for key, group in by_move.items()}
    by_entry = {}
    for s in steps:
        if s[3] >= 0:
            by_entry.setdefault((s[0], s[1]), {})[s[3]] = moves[(s[3], s[1])]
    entries = {}
    for key, places in by_entry.items():
        p = list(places.values())
        entries[key] = (statistics.median(x[0] for x in p), statistics.median(x[1] for x in p),
                        turn_median([x[2] for x in p]), statistics.median(x[3] for x in p), len(p))

    def tenth(x):
        return round(x, 1) + 0.0  # + 0.0: no "-0.0"

    def rows(items):
        return ''.join('    { 0x%03X, %d, %.1ff, %.1ff, 0x%03X, %.1ff }, // %d\n'
                       % (k[0], k[1], tenth(v[0]), tenth(v[1]), v[2], tenth(v[3]), v[4]) for k, v in sorted(items.items()))

    text = ('// Made by tools/move_places.py from %d matches (%d steps of paired moves): where the game puts the second\n'
            '// wrestler of a paired move, from the first one\'s root, in the first one\'s terms\n'
            '// (docs/game-code/moves-and-characters.md, "The Move Viewer"). '
            'Do not change it by hand: run the tool again.\n'
            '//   { move id or entry, step, ahead, aside, the second one\'s facing less the first one\'s (0x1000 a full turn),\n'
            '//     how much higher the second one stands }, // the steps measured, or the moves\n'
            '\n'
            '// By move id and step: the median of the steps the matches played.\n'
            'constexpr MovePlace kMovePlaces[] = {\n%s};\n'
            '\n'
            '// By entry and step: the median of its moves\' places, for a move no match played.\n'
            'constexpr MovePlace kEntryPlaces[] = {\n%s};\n') % (matches_played, len(steps), rows(moves), rows(entries))
    pathlib.Path(out).write_text(text)
    print('%s: %d moves\' steps, %d entries\' steps, from %d steps' % (out, len(moves), len(entries), len(steps)))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('rom')
    parser.add_argument('binary', nargs='?')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--keep')
    parser.add_argument('--steps')
    parser.add_argument('--out', default=str(OUT))
    args = parser.parse_args()
    game = Game(args.rom)
    if args.steps:
        with open(args.steps) as f:
            head = f.readline().split()
            played = int(head[1]) if len(head) == 2 and head[0] == 'matches' else 0
            steps = [tuple(int(v, 0) if q < 4 or q == 6 else float(v) for q, v in enumerate(line.split()))
                     for line in f]
        table(steps, args.out, played)
        return
    if not args.binary:
        parser.error('give the turnbuckle-dive binary, or --steps FILE')
    plan = matches(game)
    steps = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = [pool.submit(play, game, args.binary, args.rom, name, a) for name, a in plan]
        for done, future in enumerate(concurrent.futures.as_completed(futures), 1):
            steps += future.result()
            if done % 50 == 0 or done == len(plan):
                print('%d of %d matches, %d steps' % (done, len(plan), len(steps)), flush=True)
    steps.sort()
    if args.keep:
        with open(args.keep, 'w') as f:
            f.write('matches %d\n' % len(plan))
            for s in steps:
                f.write('0x%03X %d 0x%03X %d %.6f %.6f 0x%03X %.6f\n' % s)
    table(steps, args.out, len(plan))


if __name__ == '__main__':
    main()
