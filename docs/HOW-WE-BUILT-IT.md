# How we built Mastering Materia

The mod was built by an AI, Claude Opus 5.5 in Claude Code, with the channel owner setting the direction. Every build
was tested in the running game through our harness, which plays FF7 Rebirth with real button presses and reads the
screen and the save data. This is the order things happened in, including what didn't work.

## Why

In the 1997 Final Fantasy VII, mastering a Materia gave you a second copy of it. Rebirth doesn't. The owner asked for
it back: when an equipped Materia reaches its top level, a new level-one copy, with a notice that looks like the game's
own. Once per mastery, kept in the save, for every party member, and nothing for Materia that can't level.

## The tools

| Tool | Used for |
| --- | --- |
| UE4SS 3.0.1 | Loading our C++ mod into the game and calling the game's functions |
| Our game harness | Loading saves, walking, fighting, opening menus and taking screenshots in the real game |
| The game's own tables | Which Materia can level, their top levels, how many copies are allowed |
| A save library of about 3,500 saves | Checking the save layout, and starting each test where it needs to be |
| Static reading of the game's code | Finding the functions that add an item and write to the message log |
| OBS recordings | Checking afterwards what was on screen, frame by frame |

## Where the Materia live

The game keeps a copy of the save in memory, and the Materia are a table of 4,096 records of 32 bytes: a copy number,
which Materia it is, its total AP, its level and who has it equipped. We first read the table as one list, then saw
copy numbers ten million apart in a real save. The table is four parts of 1,024, and each part numbers its copies its
own way. The detector had to learn that before it could trust a copy number.

The game's tables gave the rest. Summons level up with crystals rather than AP, and the game allows only one of each,
so they are out. Twenty Materia have a single level and can never be mastered. That leaves 57 of 88 that can give
birth.

## Watching, not patching

The simplest safe design we found was to change nothing in the game's code. A thread copies the Materia table four
times a second and compares it with the last copy. A record that is the same copy of the same Materia, and whose level
went from below the top to the top, is a mastery.

One trap: loading a save replaces the whole table, and a later save can hold Materia that are already mastered. So the
mod also reads the play clock. If more play time passed than real time, a save was loaded, and that read becomes the
new starting point instead of a mastery.

We tested the detector offline on pairs of real save files before the game ever ran it.

## Adding the copy the game's way

The game has one function that chests, shops and battle rewards all end in: add this item, this many times. For a
Materia it writes a new record at zero AP, level one, owned by no one. That is exactly the copy we want, so the mod
calls it.

Reading that function's code showed a catch. When the Materia table is full, it makes room by deleting an unequipped
Materia. A mastery should never cost the player a Materia, so the mod first asks the game how many records are free,
and refuses when there are none, or when the player already holds 99 of that kind.

The add has to happen on the game's own thread. The mod waits for a point in the frame where the game runs its own
Blueprint code, checks it is on the game thread, and serves one mastery per frame.

## The first test: one mastery

The first game test loaded a save from our library where Cloud had an Assess Materia at its first of two levels, and
set its AP one short of mastery with a test-only switch. A fight mastered it. A new Assess appeared at level one with zero
AP, and the message log showed the game's own "Obtained Assess Materia." line. A second fight made no second copy, and
the copy was still there after the game's autosave and a reload.

We also learnt that the mastery happens in the middle of the fight, when the enemy that gives the AP falls, not at the
result screen.

## Two lines, in eleven languages

The owner wanted it closer to the original: two lines, "Mastered Fire Materia" and then "Fire Materia is born", in
every language the game has. We looked for the 1997 wording and could not find it in the manual or in guides we could
read, so the lines follow the owner's memory.

The game has no line for either event in any of its eleven text languages; we searched its text for each. So both lines
are our own translations, written after each language's own Materia lines. The Materia's name always comes from the
game. To know which language the player uses, the mod asks the game for one of its own lines and compares a hash of
it with each language's. No game text is stored in the mod. No native speaker has reviewed our translations yet.

## Finding the game's code on any version

The first prototype kept a table of function addresses for one game version. After another modder pointed out how
that ties a mod to a single build, the owner made it a rule: find the code by name or by a unique pattern of bytes.
Each function the mod calls is now found by a pattern that must match exactly once, and the mod stays off and says why
if one doesn't. On the Epic and Steam versions every pattern matches once. The last table, for the check that tells
the game thread from the others, went in the final build, after a check that the pattern finds the same place on both
versions.

## The second test: four lines and a refusal

The owner had said there are always enemies near a tower. This time the towers had none, but a road 940 metres away had
a fight on every fresh load, so the tests moved there. One fight mastered Cloud's Healing and Red XIII's Poison: four
lines in order and two new copies at level one.

To show the refusal without filling the inventory, a test-only switch made the mod act as if no record were free.
Mastering Aerith's Wind showed "Mastered Wind Materia." and then the game's own "Unable to obtain Wind Materia.", and
nothing was added or removed.

In French, the mod recognised the language and showed both lines. But the game's own level-up line and an item line
landed between them.

## Fixing the order

The two lines were sent with the add in between, and the add was the one call into the game between them. So the mod
now adds the copy first and then sends both lines, one right after the other, with nothing of the game's in between. The third test checked it with four masteries in one
fight, in English and in French. In the recordings, after the game's own lines, every pair is together: mastered, then
born.

## Saving time between tests

Each test launch used to walk 940 metres from the save's tower to the road. The owner asked us to save as close as
possible to anything we repeat. So the third test saved beside the fight, with the four Materia one AP short of
mastery, and filed that save in the library. Every later launch loaded it and walked a few metres into the fight.

## The release test

The last test used the release files only, with no test switches. Because the AP was already in the saved game, the
same fight mastered four Materia: eight lines, four copies. We then saved, removed the mod, and loaded that save: the
copies were still there, as ordinary Materia.

We measured the cost standing at the same spot for a minute, with and without the mod: 30 frames a second both times,
and no stalls in either.

## What we found along the way

- The game's message log waits while a character help panel is open, and then shows the queued lines.
- A teleport left the camera behind, and a chocobo ride stalled after a reload. We filed both for the harness.
- In French, the harness reported a failed load although the save had loaded. We added that to an existing report.

## Known limits

- Tested in the game on the Epic version 1.005. The Steam version is checked against the game file only.
- Guests' Materia, the 99-copies limit, and the Max Materia Levels switch weren't tried in the game. The limit uses the
  same refusal we tested.
- Our translations haven't been reviewed by native speakers, and only English and French were seen on screen.

## Credits

- UE4SS, and the Rebirth modding community's notes on the save data
- The owner, for the idea, the wording and every design decision
- The 1997 original, for the mechanic
