# Mastering Materia: player guide

## What you need

- FINAL FANTASY VII REBIRTH on Windows, version 1.005 (tested on the Epic Games version; the Steam version is checked
  against the game file only).
- UE4SS 3.0.1 for FF7 Rebirth, installed in `End/Binaries/Win64/ue4ss/`.

## Install

1. Close the game.
2. Extract the release zip into your game folder (the one that contains `End`). This creates
   `End/Binaries/Win64/ue4ss/Mods/MasteringMateria/dlls/main.dll`.
3. Open `End/Binaries/Win64/ue4ss/Mods/mods.txt` and add this line above `Keybinds : 1`:

   ```
   MasteringMateria : 1
   ```

## Using it

There is nothing to set up. Equip Materia and play. When one reaches its top level (MAX in the Materia list), the
message log at the right of the screen shows:

- "Mastered Healing Materia."
- "Healing Materia is born."

and a new Healing Materia at level 1 with 0 AP is in your inventory, owned by no one. Equip it like any other.

- This happens once per mastery: a mastered Materia stays mastered, so it doesn't make a second copy.
- Several masteries at once (a fight that tops off more than one Materia) give one pair of lines and one copy each.
- The lines are in the game's text language (Options). The Materia's name is the game's own.
- AP from anywhere counts: the mod watches Materia levels, not fights.

### When no copy is made

- **No room:** the game holds a limited number of Materia, and at most 99 of one kind. When either is full, the second
  line is the game's own "Unable to obtain Healing Materia." Nothing is added and nothing is removed.
- **Summons:** the game allows one copy of each summon, so they are left out.
- **Materia that can't level** (one level only) never reaches a mastery.
- **Streamlined Progression's "Max Materia Levels":** switching it on raises every Materia to its top level at once.
  Those aren't masteries earned in play, so nothing is born while it is on.

## Uninstall

Delete `End/Binaries/Win64/ue4ss/Mods/MasteringMateria` and the `MasteringMateria : 1` line in `mods.txt`. Copies
already born are ordinary Materia and stay in your save (we loaded such a save without the mod: the copies were there).

## Troubleshooting

The mod writes `MasteringMateria.log` in its folder.

- `start: Mastering Materia 1.0.0`: the mod loaded.
- `functions: SaveData ..., AddItemByKeyCount ..., MateriaFreeCount ..., MaxMateriaLevels ...` and `game thread check:
  loader thread slot found by pattern`: it found everything it needs in your game version.
- If a function wasn't found, the log names it and the mod stays off. That means a game version the mod doesn't know.
  Please open an issue with the log.
- `born: ...` lines list each copy added; `birth refused: ...` the ones that didn't fit.

No log at all: check the `mods.txt` line and that UE4SS itself is running (its own `UE4SS.log` beside `mods.txt`).

## Conflicts

The mod patches no game code and replaces no game files. Another mod that changes Materia levels or AP directly could
make the mod see a mastery; we haven't tried such mods together.
