# How Mastering Materia works

A reference for modders. The story of how we got here is in [HOW-WE-BUILT-IT.md](HOW-WE-BUILT-IT.md).

## Parts

| File | Does |
| --- | --- |
| `native/src/dllmain.cpp` | The UE4SS C++ mod: starts the watcher thread, the log, and the test-only switches |
| `native/src/sites.hpp`, `scan.hpp` | Finds the four game functions by byte pattern in the running game |
| `native/src/game_thread.hpp` | Tells the game thread from the others (the async loader's thread-local slot) |
| `native/src/detector.hpp` | Compares two reads of the Materia records and returns the copies just mastered |
| `native/src/materia_data.hpp` | Generated from the game's Materia and Item tables: each Materia's item id, key, top level and whether it can give birth |
| `native/src/birth.hpp` | On the game thread: checks, adds the copy, writes the two lines |
| `native/src/lang.hpp` | Generated: our two lines in eleven languages and how to recognise each language |
| `tools/gen_data.py`, `tools/gen_lang.py` | Write the two generated headers from your own game files |
| `tools/check_patterns.py` | Counts each pattern's matches in a game executable |
| `tools/read_materia.py` | Lists a save file's Materia records |

## Data

From the game's tables (Epic 1.005):

- `Materia.LevelUpType`: 0 levels by AP, 1 by summon crystals (every summon). `LvMax`: the top level; 1 means the
  Materia can't level. **A Materia can give birth when it levels by AP and LvMax > 1**: 57 of 88.
- `Item.MaxCount`: 99 for every Materia except summons, which are 1.

From the save data (the game's resident copy of the save, found through the game's own accessor):

- The Materia records start at offset 0xBFA58: 4,096 records of 32 bytes, in four parts of 1,024. A used record holds
  its copy id (part x 10,000,000 + 600,000 + slot), the item id, the cumulative AP, the level and the owner (0x10 when
  no one); a free record holds -1.
- The play clock (whole seconds, at 0x3C20) tells a save load from play.

## Detecting a mastery

A thread reads the records (about 130 KB) every 250 ms and compares the read with the one before. A copy is mastered
when it is the same record, copy id and item in both reads, its Materia can give birth, and its level went from below
the top to the top. When the play clock moved more than the time that passed (or backwards), the game loaded a save:
the new read becomes the baseline and the queue is cleared, so a loaded save with mastered Materia never counts.

The game clamps AP at the top level, so a copy masters once. Nothing in the game's code is changed.

## Adding the copy

Masteries are queued and served one per frame on the game thread, inside a ProcessEvent callback for `ReceiveTick` or
`BlueprintModifyCamera` (a point in the frame where the game itself runs Blueprint code). For each:

1. Read the record again: same copy, same item, still at the top level. Otherwise skip.
2. If Streamlined Progression's "Max Materia Levels" is on, skip (the game's own check, `MaxMateriaLevels`).
3. If `MateriaFreeCount()` is 0, or the player holds 99 of that Materia: "Mastered X." and the game's own "Unable to
   obtain X." (`$level_sys_treasure_not_get_materia`, with the log's InventoryFull option). Nothing is added. When no
   record is free, the game's own add would delete an unequipped Materia to make room, which is why we check first.
4. Otherwise `AddItemByKeyCount(key, 1)`, the add chests, shops and rewards end in. For a Materia it writes a new record
   at 0 AP, level 1, no owner.
5. Find the new record (one more copy of the item than before) and log it.
6. Then both lines, one call after the other: "Mastered X." and "X is born.". Nothing of the game's runs between them.

The lines go through `EndMenuAPI.AddMessageLog_AnyThread` (icon from `GetItemMessageLogIconKind`, the Materia icon) and
the Materia's name through `EndMenuAPI.GetString("$Item_<key>")`, all called by reflection.

## Languages

The game has no line for a mastered Materia or a new copy, in any language, so both lines are ours, in all eleven text
languages (US, JP, FR, DE, IT, ES, MX, BR, CN, TW, KR), written after each language's own Materia lines. To know the
text language, the mod asks the game for one of its own lines (`$level_sys_treasure_not_get_materia`), hashes it
(FNV-1a over UTF-16) and compares it with each language's hash. Only the hashes are in the repository, no game text.
An unknown hash means English. European and Latin American Spanish, and Simplified and Traditional Chinese, have
different texts, so they are told apart.

## Finding the game's code

Every game function the mod calls is found in the running game by a byte pattern that must match exactly once in
`.text` (bytes that change between builds are wildcards). The game-thread check finds the async loader's flush
function the same way and reads the thread slot from its code. If anything is missing or matches twice, nothing is
called and the log says which. `tools/check_patterns.py` on Epic 1.005 and Steam 1.005: one match each, and the
thread slot equal on both to the one the earlier version had in a table.

## Performance

Measured with our harness's `perf_window.py`, 60 s standing at the same spot of the same save, release install
(game turn 4, 2026-12-08): 30.0 fps without the mod and with it; game-thread stalls 0.0 ms/s in both; no frame over
50 ms in either. The watcher reads 130 KB four times a second on its own thread; the game-thread callback does one
atomic load per call while nothing is queued.

## What was tested in the game

All on Epic 1.005, in four game turns (2026-12-06 to 12-08):

| Test | Result |
| --- | --- |
| One mastery in a fight | Copy at level 1, 0 AP, no owner; lines in the message log; in the save after a reload |
| Second fight with the same Materia | No second copy |
| Two, then four masteries in one fight (Cloud, Aerith, Red XIII) | One copy and one pair of lines each, each pair adjacent |
| No room (simulated with a test-only switch) | "Mastered Wind Materia." then the game's "Unable to obtain Wind Materia."; nothing added or removed |
| French | Language detected; French lines on screen |
| Release install, no test files | Four masteries from a save whose Materia were one AP short; lines and copies as above |
| A save with born copies, loaded without the mod | The copies are there |
| Performance | See above |

Not tested in the game: the Steam version, guests' Materia, the 99-copies limit (the same branch as no room),
"Max Materia Levels" on, the other nine languages on screen, AP from outside fights.

## Test-only switches

With a file `dev.txt` in the mod's folder (never in a release): `preset.txt` (lines `<copy id> <ap>`) sets those
copies' AP once, so a test can master a Materia in one fight; `full.txt` makes the mod act as if no record were free.
