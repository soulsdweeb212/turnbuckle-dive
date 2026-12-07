# The profiles

A profile is 64 bytes that tell the game how a character fights: how fast it walks, how hard it hits, how much a hit
hurts it, how fast its health comes back, which dives and special moves it may do, and what the computer likes to do
with it. The ROM holds 76 of them. Each is a resource, the first of three in a row: the profile, then the character's
move table, then its animation list (resources `0x12B` to `0x20C`, every third one a profile). Characters that share a
profile fight exactly alike; [CHARACTERS.md](CHARACTERS.md) says which character uses which.

## How it works

1. Before a match, `loadPlayerResourceSet` copies each wrestler's profile from the ROM into memory, 64 bytes for each
   player at `D_80070494 + 0x10C`.
2. `setUpWrestlerRecord` points the wrestler's match record at that copy (`profile`, at `+0x364`) and turns two of its marks
   into wrestler flags: "not a wrestler" (flag `0x1`) and "takes double damage" (flag `0x8`).
3. From then on, the match's code looks up what it needs in the profile at the moment it needs it: the walking speed
   when the wrestler walks, attack and defence when a move lands, the dive marks when a dive is asked for, and so on.
4. Nothing changes a profile during the match. Only a run-in, a wrestler coming down to the ring, loads the newcomer's
   profile into its slot (`func_800C0354`).

The profile belongs to the fighting half of a character, not to its look, so every costume of a character fights the
same.

`--moves-from` ([CHARACTERS.md](CHARACTERS.md)) gives a wrestler another character's profile, with its move table and
animations.

## What a profile holds

Most are small numbers, 0 to 11. Byte `0x00` is the first. A tick is one step of the match's game logic: 30 a
second. Sure? says how certain the meaning is: *proven*, the code shows it; *likely*, it fits every use but the gameplay
meaning is worked out; *guess*, plausible only.

| Bytes | What it holds | How the game uses it | Code | Sure? |
| :-- | :-- | :-- | :-- | :-- |
| `0x00` | how easily it is stunned | A hit can daze the wrestler: the bigger this number, the likelier. | `func_800B71F8` | likely |
| `0x01` | health it gets back | Every 60 ticks (2 seconds) while it stands, this much health comes back, up to its current maximum. | `func_800BF548` | proven |
| `0x02` | health back after a daze | The same every 90 ticks, once the wrestler has been dazed (wrestler flag `0x400000000`, which a daze sets). | `func_800BF548` | proven |
| `0x03` | spirit bonus after a daze | Added to the spirit it gains for each move it lands, once it has been dazed. | `func_800B68A0` | proven |
| `0x04` | walking speed, 1 to 3 | 1 is slowest, 3 fastest; hurt legs take it down. Running is twice as fast. | `func_800D63F0` | proven |
| `0x05`–`0x09` | attack, for five body parts | How hard a move made with that part hits: the damage grows with this attack minus the other's defence. | `func_800B68A0` | proven |
| `0x0A`–`0x0E` | defence, for five body parts | Taken from the attacker's attack for the part that is hit. | `func_800B68A0` | proven |
| `0x0F` | how it gets out of the way of a running opponent | Picks the dodge or leapfrog animation. | `updateActionStateA110C` | proven (meaning a guess) |
| `0x10` | luck finding a weapon under the ring | 0, 1 or 2: a third of the time, half, or every time. | `func_800B71F8` | likely |
| `0x11`–`0x17` | how it climbs the turnbuckle, one byte for each of seven top-rope moves | Picks the climbing animation and whether it faces in or out. | `func_800DBB80` | proven |
| `0x18` | class, 0 to 3: the value divided by 3. Roughly size: the luchadores are 0, the cruiserweights 1, most heavyweights 2 and the biggest 3, though Alex Wright and a few others are 3 too. | A defender of a higher class reverses moves more easily, a rear hold on someone of a higher class rarely holds, and the computer's choices (going up top, how long it waits) change with it. | `func_800B71F8` and the computer's | proven (meaning likely) |
| `0x1B` | how far it leaps in a dive | Caps the length of the jump. | `func_800DACE4` | proven |
| `0x1C` | KO recovery, 0 to 3 | When knocked out, each button press has a chance to bring it round; higher is better. | `func_800B71F8` | likely |
| `0x1E` | its own hurt animation, 1 to 6 | 0 gives the shared one. | `func_800C778C` | proven (meaning a guess) |
| `0x20` | reversal set, 0 to 3 | When it reverses a move, which of four tables (resources `0x127` to `0x12A`) picks the reversal. | `func_800A8D14` | proven |
| `0x24`–`0x25` | the computer's favourite move against a healthy opponent | A move-table entry plus 1, which the computer tries now and then when the opponent's health is 65 or more. | `aiTryProfileMove` | proven |
| `0x26`–`0x27` | the same against a hurt opponent | When the opponent's health is below 65. | `aiTryProfileMove` | proven |
| `0x2E`–`0x37` | five characters who run in against it | In a match with run-ins, the wrestler who comes down to help its opponent is drawn from this list. | `func_800BFCF0` | proven |
| `0x38`–`0x3F` | the ability marks, one bit each | Below. | many | |
| `0x19`, `0x1A`, `0x1D`, `0x1F`, `0x21`–`0x23`, `0x28`–`0x2D` | nothing | No code reads them. | | proven |

## The ability marks

Bytes `0x38` to `0x3F` are one 64-bit number; each mark is one bit of it. A dive or special move needs its mark: without
it, the button does something else. "Special" means the wrestler's special is ready (the SPECIAL! state).

| Mark | What it gives | Code | Sure? |
| :-- | :-- | :-- | :-- |
| `0x1` | a chain of moves with B from a strong front grapple | `func_800D00FC` | proven |
| `0x2` | takes double damage; it also keeps the wrestler out of reversals, lock-ups and double teams | `setUpWrestlerRecord` | proven |
| `0x4` to `0x100` | its stance and basic animations: the highest of these marks counts. Managers have `0x80`, valets `0x100`. | `pickStanceAnimation` | proven |
| `0x400` | an Irish whip does not swing it | `func_800BCA10` | guess |
| `0x800`, `0x1000` | a dive over the ropes to an opponent on the floor; with `0x1000` from further away | `func_800B5730` | likely |
| `0x2000`, `0x8000`, `0x10000` | its own way of climbing into the ring from the apron while its health is good (another animation) | `runRingClimb` | proven |
| `0x4000` | another way into the ring | `runRingClimb` | guess |
| `0x20000` | a high flyer: may climb the turnbuckle and do its top-rope move without its special ready | `func_800DF924` | likely |
| `0x40000` | the dive of state `0x64` (move-table entry `0xDD`) | `updateActionStateDC798` | proven |
| `0x80000` | a dive onto an opponent lying in the ring | `func_800DE9C0` | proven |
| `0x100000`, `0x200000` | two dives from the apron to an opponent on the floor | `func_800DE9C0`, `func_800B5730` | proven |
| `0x400000` | a move from the corner onto an opponent lying in the ring | `func_800DF5C4` | proven |
| `0x1000000` | a running move off the ropes | `func_800B5730` | proven |
| `0x2000000` | a springboard from the apron into the ring | `func_800DE9C0` | proven |
| `0x40000000` | its own top-rope move onto a lying opponent, and a special one | `func_800DA9C0` | proven |
| `0x80000000` | another running dive | `func_800DD6B4` | proven |
| `0x400000000` | the lock-up, when both wrestlers have it and both are healthy | `updateEntityPairInteraction` | proven |
| `0x4000000000`, `0x8000000000` | comes to the ring holding an object | `func_800E1920` | likely |
| `0x20000000000` | not a wrestler: a manager or valet (wrestler flag `0x1`) | `setUpWrestlerRecord` | proven |
| `0x100000000000` to `0x800000000000` | special grapples: on an opponent walking up, on the move, after catching one off the ropes, across the ropes | `isEntityActionEligible` | proven |
| `0x4000000000000`, `0x8000000000000` | special top-rope move, special springboard | `isEntityActionEligible` | proven |

Other marks are tested without effect (`0x1000000000`) or only change an animation (`0x200`, `0x800000`, `0x4000000`,
`0x8000000`); the rest are never tested.

## Every profile

Speed is byte `0x04`, Health back `0x01`, Class `0x18` divided by 3, Attack and Defence `0x05`–`0x09` and `0x0A`–`0x0E`
(five body parts each, in order), Stun `0x00`, KO `0x1C`. Run-ins are the five characters who may run in against it, by
short name (a name twice is twice as likely). Abilities are its marks, from the table above.

| Profile | Used by | Speed | Health back | Class | Attack | Defence | Stun | KO | Run-ins against it | Abilities |
| :-- | :-- | :-- | :-- | :-- | :-- | :-- | :-- | :-- | :-- | :-- |
| `0x12B` | `0x10F` Alex Wright | 3 | 4 | 3 | 2 2 1 3 4 | 2 3 2 2 3 | 2 | 1 | K-Dawg, Eddy, Jericho, La Parka, Norton | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; dive 0xDD; lock-up; own ring entry |
| `0x12E` | `0x205` Buff Bagwell | 3 | 4 | 2 | 2 2 3 2 5 | 2 3 2 2 3 | 2 | 1 | R. Steiner, K-Dawg, Riggs, Luger, Sting | high flyer; dives to the floor; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; special: off the ropes |
| `0x131` | `0x807` James Bandenderg | 2 | 4 | 1 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | double damage; not a wrestler |
| `0x134` | `0x106` Barbarian | 2 | 4 | 2 | 2 3 3 4 1 | 2 4 3 2 1 | 2 | 3 | Benoit, Booker, Meng, Bulldog, Neidhart | high flyer; dives to the floor; apron dive; lock-up |
| `0x137` | `0x009` Chris Benoit | 3 | 4 | 1 | 3 5 4 2 2 | 4 4 3 2 2 | 1 | 3 | Booker, S. Ray, Finley, Raven, DDP | high flyer; dives to the floor; apron dive; second apron dive; dive 0xDD; lock-up; special: approaching, off the ropes, top rope |
| `0x13A` | `0x20D` Eric Bischoff | 2 | 4 | 1 | 1 1 2 2 1 | 1 2 2 1 1 | 2 | 1 | Zbysko, Macho, Nash, Sting, Luger | double damage; dives to the floor |
| `0x13D` | `0x801` Eric Bischoff | 2 | 4 | 0 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x140` | `0x00B` Booker T | 3 | 4 | 3 | 2 3 3 5 4 | 2 4 3 3 3 | 2 | 3 | Benoit, Finley, Disco, La Parka, S. Ray | high flyer; dives to the floor; apron dive; springboard; lock-up |
| `0x143` | `0x008` Bret Hart | 2 | 4 | 2 | 2 4 3 4 2 | 2 4 3 3 2 | 1 | 2 | Macho, Nash, Sting, Luger, Booker | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; lock-up |
| `0x146` | `0x20C` Brian Adams | 2 | 4 | 3 | 2 3 4 2 2 | 3 4 3 2 2 | 1 | 1 | K-Dawg, Luger, Macho, Nash, Sting | dives to the floor; apron dive; corner move; lock-up |
| `0x149` | `0x10B` British Bulldog | 2 | 4 | 2 | 2 3 3 1 2 | 1 3 2 2 2 | 2 | 1 | Hennig, Finley, Bagwell, Norton, Adams | dives to the floor; apron dive; lock-up |
| `0x14C` | `0x307` Chavo Guerrero Jr. | 3 | 4 | 1 | 1 2 2 2 3 | 2 2 1 2 2 | 2 | 1 | Eddy, Jericho, Ultimo, Eddy, Eddy | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; own ring entry |
| `0x14F` | `0x004` Diamond Dallas Page | 2 | 4 | 2 | 3 4 4 2 3 | 3 4 3 2 2 | 2 | 2 | Macho, Hollywood, Nash, Raven, Benoit | high flyer; dives to the floor; apron dive; dive 0xDD; lock-up; special: approaching, off the ropes |
| `0x152` | `0x806` Ted Debisas | 2 | 4 | 1 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | double damage; not a wrestler |
| `0x155` | `0x00C` Disco Inferno | 2 | 4 | 2 | 2 3 3 3 3 | 2 3 3 3 3 | 2 | 1 | La Parka, Jericho, Malenko, Raven, Benoit | dives to the floor; dive onto a downed opponent; apron dive; corner move; dive 0xDD; lock-up |
| `0x158` | `0x301` Ultimo Dragon | 3 | 4 | 1 | 2 3 2 5 3 | 2 2 4 3 4 | 1 | 1 | Chavo, Eddy, Nagata, Jericho, Malenko | grapple chain; high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; own ring entry; special: off the ropes, top rope |
| `0x15B` | `0x302` Eddy Guerrero | 3 | 4 | 1 | 2 3 3 2 5 | 3 3 3 2 4 | 1 | 2 | Chavo, Ultimo, Malenko, Benoit, Rey | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; special: off the ropes, top rope |
| `0x15E` | `0x901` Elizabeth | 1 | 4 | 0 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x161` | `0x101` Fit Finley | 2 | 4 | 2 | 2 4 4 3 2 | 2 3 4 2 1 | 2 | 1 | Benoit, Booker, Bulldog, Neidhart, Disco | high flyer; dives to the floor; apron dive; corner move; lock-up |
| `0x164` | `0x704` Brickowski | 2 | 4 | 2 | 4 2 3 1 2 | 3 2 1 1 1 | 3 | 1 | Hana, Kim, Ken, Ming Chee, Han Zo Mon | high flyer; dives to the floor; apron dive; lock-up |
| `0x167` | `0x002` Giant | 1 | 6 | 3 | 4 5 5 2 4 | 3 4 3 1 3 | 1 | 2 | Nash, Sting, Luger, Sting, K-Dawg | dives to the floor; apron dive; lock-up |
| `0x16A` | `0x401` Glacier | 2 | 4 | 3 | 1 2 3 5 2 | 2 2 2 3 2 | 2 | 1 | Nagata, Goldberg, Goldberg, Saturn, Saturn | grapple chain; dives to the floor; apron dive; corner move; dive 0xDD; lock-up |
| `0x16D` | `0x00A` Goldberg | 3 | 5 | 2 | 3 5 5 2 2 | 3 4 4 3 1 | 2 | 3 | Hollywood, Hall, Giant, Hennig, Glacier | grapple chain; dives to the floor; apron dive; lock-up; special: approaching |
| `0x170` | `0x705` Ming Chee | 1 | 3 | 2 | 4 3 2 1 1 | 3 3 2 1 1 | 3 | 3 | Hana, Kim, Ken, Brickowski, Han Zo Mon | high flyer; dives to the floor; apron dive; lock-up |
| `0x173` | `0x204` Scott Hall | 2 | 4 | 2 | 2 4 4 3 2 | 2 3 3 3 2 | 1 | 0 | Nash, Macho, Sting, Luger, K-Dawg | high flyer; dives to the floor; apron dive; corner move; lock-up; special: off the ropes |
| `0x176` | `0x505` Van Hammer | 2 | 4 | 2 | 2 2 3 2 2 | 1 2 2 2 2 | 2 | 2 | Reese, Kidman, Raven, Riggs, Sick Boy | high flyer; dives to the floor; apron dive; second apron dive; springboard; dive 0xDD; own top-rope move; lock-up |
| `0x179` | `0x706` Han Zo Mon | 3 | 3 | 2 | 1 3 2 2 4 | 1 2 2 1 4 | 2 | 3 | Hana, Kim, Ken, Ultimo, AKI man | grapple chain; high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; own ring entry; special: top rope, springboard |
| `0x17C` | `0x207` Curt Hennig | 2 | 4 | 2 | 3 3 5 2 2 | 2 3 3 3 2 | 1 | 1 | K-Dawg, Bulldog, Neidhart, Luger, Nash | dives to the floor; apron dive; lock-up |
| `0x17F` | `0x201` Hollywood Hogan | 2 | 4 | 2 | 2 4 5 3 3 | 2 4 3 1 4 | 2 | 2 | Piper, Nash, Macho, Sting, Luger | high flyer; dives to the floor; apron dive; lock-up |
| `0x182` | `0x903` Jackreen | 3 | 4 | 1 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | double damage; not a wrestler |
| `0x185` | `0x303` Chris Jericho | 2 | 4 | 1 | 2 4 4 3 2 | 2 3 3 4 3 | 1 | 1 | Malenko, Juvi, Rey, Malenko, Benoit | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; special: top rope |
| `0x188` | `0x803` Jimmy Hart | 3 | 4 | 0 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x18B` | `0x604` Dr. Frank | 2 | 7 | 3 | 2 4 3 3 1 | 1 4 1 1 2 | 1 | 3 | AKI man, Shogun, Execution, Jekel, Sting | high flyer; dives to the floor; apron dive; lock-up |
| `0x18E` | `0x305` Juventud Guerrera | 3 | 4 | 0 | 2 3 2 4 5 | 2 3 2 3 4 | 1 | 1 | Reese, Lodi, Kidman, Riggs, Jericho | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; own ring entry; special: approaching, off the ropes, top rope, springboard |
| `0x191` | `0x602` Shogun | 2 | 5 | 2 | 1 4 2 3 2 | 1 3 2 1 1 | 1 | 3 | AKI man, Execution, Dr. Frank, Jekel, Giant | grapple chain; high flyer; dives to the floor; apron dive; dive 0xDD; lock-up |
| `0x194` | `0x503` Kidman | 3 | 4 | 1 | 1 2 1 2 3 | 1 2 1 2 2 | 2 | 1 | Kanyon, Saturn, Hammer, Juvi, DDP | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; own ring entry; special: top rope, springboard |
| `0x197` | `0x902` Kimberly | 1 | 4 | 0 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x19A` | `0x702` Kim Chee | 1 | 4 | 3 | 1 3 3 4 1 | 1 2 2 3 2 | 1 | 1 | Hana, Ken, Brickowski, Ming Chee, Han Zo Mon | grapple chain; dives to the floor; apron dive; lock-up |
| `0x19D` | `0x603` Executioner | 2 | 4 | 3 | 1 3 4 1 3 | 1 3 1 1 1 | 1 | 3 | AKI man, Shogun, Dr. Frank, Jekel, Sting | high flyer; dives to the floor; apron dive; dive 0xDD; own top-rope move; lock-up |
| `0x1A0` | `0x208` Konnan | 3 | 4 | 1 | 2 4 3 2 2 | 2 4 2 2 2 | 1 | 1 | Hennig, Hennig, Hennig, Adams, Adams | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; lock-up; special: off the ropes |
| `0x1A3` | `0x308` La Parka | 3 | 4 | 2 | 4 3 2 2 4 | 2 4 2 2 4 | 1 | 1 | Disco, Psychosis, Rey, Juvi, Nagata | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; dive 0xDD; lock-up; own ring entry; enters with an object; special: off the ropes |
| `0x1A6` | `0x507` Lodi | 2 | 4 | 0 | 1 2 3 2 1 | 1 2 2 2 1 | 2 | 1 | Kanyon, Saturn, Hammer, Juvi, Bagwell | high flyer; dives to the floor; apron dive; lock-up |
| `0x1A9` | `0x003` Lex Luger | 2 | 4 | 2 | 3 5 5 2 2 | 2 4 3 2 2 | 2 | 2 | Giant, Hollywood, Hart, Hall, Adams | dives to the floor; apron dive; lock-up |
| `0x1AC` | `0x306` Dean Malenko | 3 | 4 | 1 | 3 4 3 3 3 | 3 4 3 2 2 | 2 | 1 | Jericho, Eddy, Benoit, Jericho, Jericho | high flyer; dives to the floor; apron dive; second apron dive; corner move; dive 0xDD; lock-up |
| `0x1AF` | `0x105` Meng | 2 | 4 | 2 | 3 3 4 3 2 | 2 4 3 2 1 | 2 | 3 | Benoit, Booker, Barbarian, Bulldog, Neidhart | high flyer; dives to the floor; apron dive; lock-up; special: top rope |
| `0x1B2` | `0x601` AKI man | 3 | 7 | 2 | 1 3 4 1 3 | 1 4 2 3 3 | 1 | 3 | Shogun, Execution, Dr. Frank, Jekel, Hollywood | grapple chain; high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; own ring entry; special: top rope |
| `0x1B5` | `0x404` Kanyon | 2 | 4 | 3 | 1 2 2 4 3 | 2 3 2 3 3 | 2 | 1 | Raven, Reese, Kidman, Riggs, Sick Boy | grapple chain; high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; dive 0xDD; own top-rope move; lock-up; special: top rope |
| `0x1B8` | `0x304` Rey Mysterio Jr. | 3 | 4 | 0 | 2 3 3 3 5 | 2 3 1 1 3 | 1 | 1 | Jericho, Psychosis, Ultimo, Eddy, La Parka | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; own top-rope move; lock-up; own ring entry; special: approaching, off the ropes, top rope, springboard |
| `0x1BB` | `0x10D` Yugi Nagata | 2 | 4 | 2 | 2 3 2 4 2 | 2 3 2 3 2 | 2 | 2 | Ultimo, Disco, Norton, Goldberg, DDP | grapple chain; high flyer; dives to the floor; apron dive; lock-up |
| `0x1BE` | `0x203` Kevin Nash | 1 | 4 | 3 | 3 5 4 3 2 | 1 4 3 1 2 | 2 | 2 | Giant, Hollywood, Hall, Adams, Bischoff | dives to the floor; apron dive; dive 0xDD; lock-up |
| `0x1C1` | `0x10E` Jim Neidhart | 2 | 4 | 2 | 2 3 4 2 1 | 2 4 3 2 1 | 2 | 2 | Hennig, Norton, Bagwell, Giant, Adams | high flyer; dives to the floor; apron dive; springboard; lock-up |
| `0x1C4` | `0x209` Scott Norton | 2 | 4 | 2 | 3 5 5 1 2 | 3 4 4 2 4 | 1 | 2 | K-Dawg, Luger, Goldberg, Sting, Nagata | high flyer; dives to the floor; apron dive; corner move; lock-up |
| `0x1C7` | `0x20A` | 2 | 4 | 1 | 3 3 4 4 4 | 3 4 2 4 3 | 1 | 3 | Hollywood, Macho, Nash, Hall, Bagwell | high flyer; dives to the floor; apron dive; second apron dive; corner move; dive 0xDD; own top-rope move; lock-up; enters with an object; special: on the move |
| `0x1CA` | `0x703` Dake Ken | 1 | 3 | 2 | 4 2 1 1 1 | 4 3 1 1 1 | 3 | 3 | Hana, Giant, AKI man, Sting, Hollywood | high flyer; dives to the floor; apron dive; dive 0xDD; lock-up |
| `0x1CD` | `0x802` Onoo | 3 | 4 | 0 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x1D0` | `0x007` Roddy Piper | 2 | 4 | 2 | 4 3 4 2 1 | 3 3 3 3 3 | 2 | 3 | Macho, Hollywood, DDP, Hart, Nash | high flyer; dives to the floor; apron dive; lock-up |
| `0x1D3` | `0x309` Psychosis | 3 | 4 | 1 | 2 2 2 4 4 | 2 3 2 3 4 | 1 | 1 | La Parka, Rey, Juvi, Saturn, Saturn | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; lock-up; own ring entry; special: off the ropes, top rope |
| `0x1D6` | `0x501` Raven | 2 | 4 | 2 | 2 4 3 2 3 | 3 3 3 2 3 | 2 | 2 | Kanyon, Saturn, Hammer, DDP, Benoit | dives to the floor; apron dive; second apron dive; dive 0xDD; lock-up |
| `0x1D9` | `0x508` Reese | 1 | 4 | 3 | 2 3 4 2 1 | 2 3 3 2 2 | 2 | 2 | Kanyon, Saturn, Hammer, Juvi, DDP | dives to the floor; apron dive; lock-up |
| `0x1DC` | `0x005` Rick Steiner | 2 | 4 | 2 | 3 5 4 2 3 | 4 5 3 3 4 | 1 | 3 | S. Steiner, Bagwell, Norton, Hall, S. Steiner | high flyer; apron dive; lock-up |
| `0x1DF` | `0x504` Riggs | 2 | 4 | 2 | 1 2 3 2 1 | 1 2 2 2 1 | 2 | 1 | Kanyon, Saturn, Hammer, Juvi, Bagwell | high flyer; dives to the floor; apron dive; own top-rope move; lock-up |
| `0x1E2` | `0x805` Dusty Rhodes | 1 | 4 | 1 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x1E5` | `0x804` Rick Rude | 2 | 4 | 3 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x1E8` | `0x502` Saturn | 2 | 4 | 2 | 2 4 4 3 3 | 3 3 3 3 2 | 2 | 3 | Reese, Kidman, Raven, Riggs, Sick Boy | high flyer; dives to the floor; dive onto a downed opponent; apron dive; second apron dive; corner move; running move off the ropes; springboard; dive 0xDD; lock-up; special: top rope |
| `0x1EB` | `0x202` Macho Man Randy Savage | 2 | 4 | 2 | 3 4 3 2 4 | 2 4 2 1 3 | 2 | 2 | Hollywood, Piper, Hart, Bischoff, Adams | high flyer; dives to the floor; apron dive; dive 0xDD; lock-up |
| `0x1EE` | `0x206` Scott Steiner | 2 | 4 | 2 | 3 5 4 2 2 | 3 4 2 2 3 | 1 | 3 | R. Steiner, Luger, Sting, R. Steiner, R. Steiner | high flyer; dives to the floor; apron dive; lock-up; special: off the ropes |
| `0x1F1` | `0x506` Sick Boy | 2 | 4 | 2 | 2 2 2 2 2 | 2 2 2 2 2 | 2 | 1 | Kanyon, Saturn, Hammer, Juvi, DDP | high flyer; dives to the floor; apron dive; second apron dive; running move off the ropes; springboard; dive 0xDD; lock-up |
| `0x1F4` | `0x108` Stevie Ray | 2 | 4 | 3 | 1 2 2 3 2 | 2 2 1 3 2 | 2 | 2 | Benoit, Finley, Booker, Bulldog, Neidhart | high flyer; dives to the floor; apron dive; lock-up |
| `0x1F7` | `0x001` Sting, `0x904` Sister Sherri, and `0x006`, `0x102`, `0x103`, `0x104`, `0x109`, `0x10A`, `0x10C`, `0x20B`, `0x30A`, `0x402`, `0x906` | 2 | 4 | 2 | 3 3 4 4 4 | 3 4 2 4 3 | 1 | 3 | Hollywood, Giant, Hart, Hall, Adams | high flyer; dives to the floor; apron dive; second apron dive; corner move; dive 0xDD; lock-up; enters with an object |
| `0x1FA` | `0x606` Maya Inca Boy | 1 | 5 | 3 | 1 3 2 2 1 | 2 3 2 2 2 | 1 | 2 | AKI man, Shogun, Execution, Dr. Frank, Sting | high flyer; dives to the floor; apron dive; lock-up |
| `0x1FD` | `0x701` Hawk Hana | 1 | 5 | 3 | 1 4 3 2 1 | 1 4 1 1 1 | 2 | 2 | Kim, Ken, Brickowski, Hollywood, Giant | high flyer; dives to the floor; apron dive; lock-up |
| `0x200` | `0x808` Vincent | 2 | 4 | 2 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | not a wrestler |
| `0x203` | `0x605` Jekel | 2 | 4 | 3 | 1 4 2 1 1 | 3 3 1 1 1 | 1 | 2 | AKI man, Shogun, Execution, Dr. Frank, DDP | high flyer; dives to the floor; apron dive; lock-up |
| `0x206` | `0x905` Woman | 3 | 4 | 1 | 2 2 2 2 2 | 1 1 1 1 1 | 2 | 1 |  | double damage; not a wrestler |
| `0x209` | `0x403` Wrath | 2 | 4 | 2 | 2 4 4 2 1 | 3 4 3 3 1 | 2 | 1 | Glacier | high flyer; dives to the floor; apron dive; second apron dive; corner move; lock-up; special: off the ropes |
| `0x20C` | `0x107` Larry Zbysko | 2 | 4 | 2 | 1 2 3 2 1 | 2 2 2 2 1 | 2 | 1 | Bischoff, Hall, Nash, Bulldog, Neidhart | dives to the floor; apron dive; lock-up |
