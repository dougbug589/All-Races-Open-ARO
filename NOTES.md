# ARO – reverse-engineering notes

All addresses are for the Steam/Origin `NFS13.exe` (13,684,056 bytes); the code is decrypted at
runtime, so ARO waits for it before hooking. Every hooked function is checked against its expected
first bytes (`src/game.h`) and skipped with a log line if it doesn't match.

## How things were found
- A memory image of the decrypted exe, disassembled with `objdump`, plus `tools/xref.py` (finds
  calls/jumps/pointers to an address).
- The developer probe (`DevProbe=1`, `tools/probe.py`, `tools/probelib.py`): read/write/scan the
  running game's memory from Linux.
- `tools/gen_cars.py`: cars and classes from `VEHICLES/VEHICLELIST.BNDL` (class key at entry+0x18:
  0x108F58 Sports, 0x108F50 Muscle, 0x108F5F Exotic, 0x108F67 Grand Tourer, 0x108F69 Everyday,
  0x108F66 SUV, 0x108F68 Race), names from `UI/LANGUAGE/0001.BNDL`.

## Language bundles
One zlib stream: u32 version=1, u32 count, u32 idsOffset (16), u32 pairsOffset; `count` sorted u32
string ids; `count` (offset, length) pairs to UTF-16LE text.

## EasyDrive
- List builder `0x80E0F0`: walks every event, filter `0x806CB0`, sorts into two 32-entry lists.
- Row builder `0x806E70`: 8 visible rows at obj+0x250 (event id, name id, list), count obj+0x2B0.
  The menu screen has 8 rows and does not scroll.

## Race records
Class hash +0x08 = 0x47CC3B90. +0x14 goal text, +0x18 event id, +0x1C mode (730000 race,
955569 speed run, 390185 ambush), +0x5C event-table key, +0x60 rules, +0x84 name text,
+0xA4 type text. A Most Wanted race's goal reads "BEAT THE <car>".

## Waiting to spawn (endless loading screen)
`SpawnRacer` (0x595EB0) postpones a queued "spawn racer" message - it stays in the queue and comes
back every frame - when either
- `0x573090(racers)` (racers active and not yet spawned) is more than 11, or
- `0x574080(racers)` (different car models in `racers+0x428`, 16 x {car id, kind}, 0 = free) is more
  than 11 and `0x571B20(racers, pid, car)` (that car's model is in the table) is false.

So a race can hold at most 12 different car models, and the 12th only if it arrives while 11 are
there. ARO keeps a message that keeps coming back for 10 s, logs what it is waiting for
(`DebugSpawnWait=1` plus `Log=1`) and then gives that racer a car the race already has.

## Per-frame work (Windows fps reports)
- ARO never reads the gamepad itself. The game already calls `XInputGetState` every frame, so the
  wrapper remembers the real answer (`rememberPad`) for L3+R3 and the release guard, then hides it
  from the game while the menu is open. This keeps both the old per-frame read in `Present` and the
  worker polling out of the driver; an empty slot or a virtual pad from DS4Windows/Steam Input/reWASD
  can take 1-2 ms and must not be called from `Present`. Still needs a Windows check.
- After the menu closes the release guard used to call `GetAsyncKeyState` for every virtual key,
  every frame. It now uses the DirectInput keyboard cache ARO already keeps plus five mouse-button
  checks.
- `hkPlace` used to allocate a `float[n]` on every marker rebuild; the distance array is kept now.
- There is no per-frame timing code any more. The old `PerfLog` recorder and its `ARO-perf.txt` are
  removed along with the race recorder; ARO writes no file unless `Log=1` is in `ARO.ini`. To answer
  a "the mod dropped my fps" report, first compare with `Menu=0` (no overlay hook at all): the only
  per-frame work ARO does with the menu closed is reading the pad cache the game's own XInput calls fill.

## v1.3.1: opponent memory budget pulled
- v1.3 rewrote opponent swapping around a preloader/spawn memory budget (`PreloadUpdate` and
  `SpawnRacer` hooks, `OpponentMemoryMB`) and shipped with `RandomOpponents=1`. Booting that build
  never finished the first loading screen (`MW2012FpsUnlock.log` has no "loading screen closed"
  after 10 minutes). The same ASI with `RandomOpponents=0` loaded in 62 s and the intro race in 3 s,
  so the rewrite is the suspect. v1.3.1 is back on the v1.2 opponents code (only the `SetSlotVehicle`
  hook); Get To Callahan and Round Trip keep their own cars again. Do not re-enable the rewrite
  without a boot test and a swapped-grid test.

## Dead ends
- Changing an opponent's driver profile (slot +0x1A34, +0xC1C, +0xBB8) doesn't make the AI faster.
- Race-record fields +0x2C/+0x34 look like hours but don't change a race's time of day.
- Overriding one of +0xB0/+0xD4/+0xDC/+0x38 crashes race loading.
