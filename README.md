# Mastering Materia (FINAL FANTASY VII REBIRTH)

When a Materia reaches its top level, a new level-1 copy of it is added to your inventory, as in the 1997 original.

- Two lines in the game's own message log, in the game's text language: "Mastered Healing Materia." then "Healing
  Materia is born."
- Once per mastery. The copy is added by the game's own item function, the one chests and shops use, so it is an
  ordinary Materia in your save.
- Any party member's Materia counts. The mod watches Materia levels rather than fights, so AP from any source works
  (we tested AP from fights).
- Left out: Materia that can't level, and summons (the game allows one copy of each). No copy is made while
  Streamlined Progression's "Max Materia Levels" is on, since that switch masters everything at once.
- When there is no room (no free Materia record, or 99 of that Materia already), the second line is the game's own
  "Unable to obtain Healing Materia." and nothing is added or removed.

We built this mod with Claude (Opus 5.5, in Claude Code), which also tested it in the running game through our test
harness; the channel owner set the design and the scope.

- Download: [Nexus Mods](https://www.nexusmods.com/finalfantasy7rebirth/mods/2596), or the zip on this repository's
  Releases page.
- Video: [the mod in action, then how we built it](https://www.youtube.com/watch?v=sE4J3OIGxPY).
- How to install and use it: [docs/GUIDE.md](docs/GUIDE.md).
- How it works, what was tested and the limits: [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md).
- How we built it, dead ends included: [docs/HOW-WE-BUILT-IT.md](docs/HOW-WE-BUILT-IT.md).

## Install

Needs UE4SS 3.0.1 for FF7 Rebirth.

1. Extract the release zip into your game folder (the one that contains `End`). It places the `MasteringMateria`
   folder in `End/Binaries/Win64/ue4ss/Mods/`.
2. In `mods.txt` in that folder, add `MasteringMateria : 1` above the `Keybinds` line.

Or, from this repository: build with `native/Build.ps1`, then `tools/Install-MasteringMateria.ps1 -Mode Install -Game
"<your game folder>"`. `-Mode Uninstall` and `-Mode Status` also exist. Close the game first.

## Known limits

- Tested in the game on the Epic Games version 1.005 (Windows). The Steam version 1.005 was checked offline only: every
  function the mod uses is found there by the same patterns.
- The two lines are our own translations in all eleven text languages the game has; no native speaker has reviewed
  them. The Materia's name always comes from the game.
- The line wording follows the owner's memory of the 1997 original; we could not find the original text to check it.

## Tests

`native/test/detector_test.cpp` (built with the mod) runs the mastery detector on two save files. `tools/read_materia.py`
lists a save's Materia; `tools/check_patterns.py` checks the function patterns against a game executable.

## Credits

- UE4SS and the OpenFF7R community
- The 1997 original's Materia mastery, which this mod brings back

This repository contains no game files.

## Licence

MIT (see `LICENSE`).
