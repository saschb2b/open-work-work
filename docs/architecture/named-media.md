# Named media

A client knows every model, picture, sound, font and unit name as a configstring, and all other messages give its
number. The host sends each configstring to every client. A name that is added in play therefore tells everyone what
somebody's units just did in the fog. Since protocol 83 a game names all that its map can bring while the map loads, and a
first use sends nothing ([#2207](https://github.com/saschb2b/open-work-work/issues/2207)).

## What a first use told

Human against Orc on Lost Temple, two Insane computers, seed 4: in five minutes play added 129 names, 31 of them models,
10 pictures and 86 sounds. The first Hero alone brought its model, its missile and 11 voices. A modified client that
printed them knew what its opponent trained, cast and built, and when somebody first met whom, because the label over a
unit was a text of its owner and its name.

The start told something too. Its names stood in the order in which the first units were placed, so they said which race
an opponent with a random one had got.

| | Before | Now |
| --- | --- | --- |
| Names that play adds, 5 and 12 minutes of that game | 129 | 0 |
| Names at the start that differ between an Orc, an Undead and a Night Elf opponent | the race's units | 0 |

## What is named

`G_NameMapMedia` (`games/warcraft-3/game/core/map_media.c`) runs before the first unit is placed. It goes through the
data in one order that does not depend on players or random units:

| Source | What it names |
| --- | --- |
| Profiles (`Units\*Func.txt`, `*Strings.txt`), `UI\war3skins.txt`, `MiscData.txt`, `MiscUI.txt`, the map's own | Each value that is a file: effect art, missiles, icons. A picture also brings its dark twin (`CommandButtonsDisabled\DIS…`). An attachment point's name is one too. |
| The code itself | Its own art and the skin keys the HUD uses as picture names (`code_art`, `hud_keys`), the fonts of rising texts (`…TextHeight`) and of the upkeep notice |
| Each unit type, the map's own among them | Model, shadow, ground texture, death sound, name, each proper name of a Hero |
| Each item type | Model, name |
| Each destructable type | Each variant's model, portrait, texture, the texture Blight gives it, shadow, name |
| `UberSplatData.slk` | Each ground texture |
| What the map's Object Editor changed | Each changed text that is a file |
| `Scripts\Blizzard.j` and the map's script | Each text between quotes that is a file |
| Six sound tables: unit answers, combat, abilities, interface, ambience, ambient music | Each variant. The clients pick animation sounds themselves, and dialogue comes from a script that names its file. |
| Players 0 to 23 | The label's line with the player's name in each relation's colour, alone and over each type of gold mine |

Two things still come with their first use:

- **What a script puts together.** A path made of two texts, a renamed player (the old lines are given back, so a map
  that counts kills in names does not fill the pool) and a text tag of a size no other text has.
- **What a full pool leaves out.** An eighth of each pool stays free. The log says from which name on
  (`WC3 map: N models are named. Its others are named in play, from "…" on.`). No map tested so far comes near it.

A new model, picture, sound or name that code brings goes into `code_art` if no table and no script holds it.

## Two names in one label

A label over a unit reads "owner, name, level". It was one text, which cannot be named ahead for each owner and each
Hero, so meeting one told every client. A Hero's snapshot now holds two numbers: its name in `entityState_t.name` and the
owner's line in bits 16 to 30 of `hover_value`, above the level (`ENT_HOVER_LABEL`). The field's width is unchanged. A
mine's gold needs those bits, so each owner's line over each of the few types of mine is a text of its own
([hover label](../games/warcraft-3/hover-label.md#how-ours-works)).

## Named is not loaded

A start's data names some 8,000 things and shows a few hundred. The request says so (`gameMediaRequest_t.later`), and the
number of such a configstring carries the flag `CS_LATER` in its top bit.

| Asked for | By | The client loads the file |
| --- | --- | --- |
| At once | Scenery the map places, the HUD's own art and sounds, fonts, the light and the sky | While the map loads |
| Later | Everything else, all that belongs to units among it | When it first shows it |

- **Units are later without exception.** A model that is loaded at the start and one that is not would again tell the
  opponent's race.
- **First sight** loads on worker threads, so a unit of a new type may appear a few frames late
  ([asynchronous loading](async-asset-loading.md)). `CL_Shown` (`client/cl_tables.h`) is the one place that asks, behind
  `CL_Model`, `CL_Portrait` and `CL_Pic`. Code that hands the renderer a whole table asks for each number first
  (`SCR_LabelIcons`, the cinematic filter's picture).
- **A new scene is loaded whole.** `V_LoadScene` waits for all its files at a game's first frame and after a seek in a
  replay, so units do not pop up one after another.
- **A sound** is read and decoded when it first plays, 1 to 3 ms.

## The pools

The pools (`common/shared.h`) hold all the names of a map's data, not only those in use. A free entry costs 256 bytes on
the host and on each client, 5.5 MB for all 21,564, and nothing on the wire.

| Pool | Entries | Lost Temple | Largest of 40 custom maps |
| --- | --- | --- | --- |
| Models | 4,096 | 1,334 | 1,765 (Gaias Retaliation 1.1e) |
| Pictures | 8,192 | 2,575 | 2,957 (DotA 6.78c) |
| Sounds | 8,192 | 3,786 | 3,944 (Bleach vs One Piece) |
| Unit names, eight in a string | 512 strings | 189 | 312 (PokemonDefense) |

`SV_RegisterMedia` (`server/sv_media.c`) finds a name by its hash. It used to compare every entry, which for this many
names would take seconds at each start. Naming a map takes about 0.1 s in a debug build.

A guest's [start data](start-data.md) grows from 241 to 690 KB, 164 KB packed, and still arrives in 0.53 s, most of which
is the art of the loading screen. A replay writes the table once: a player's `BEGIN` holds only what was set since the
signon ([replays](replays.md#the-file)).

## Checking a map

Stop at each name that play adds, with a playable build and two computers:

```sh
gdb -ex 'break SV_SetConfigString if sv.state == ss_game && index >= 32' --args build/bin/openwarcraft3 …
```

Of 40 downloaded custom maps, each run for 90 s, one added a name no script had put together: a model with an empty
name, once.

## Tests

`wc3_map_media.*` (what is named, the same for each player's race, a blighted tree, a nearly full pool),
`wc3_hover_label.a_first_sight_names_nothing` and its neighbours, `wc3_direct_opponent.its_label_is_named_before_play`,
`server_media.*` (one number for one file, the flag, a full pool),
`client_async.a_later_name_loads_its_file_when_it_is_first_shown`,
`client_async.a_label_asks_for_the_pictures_in_its_text`,
`client_layout.context_name_puts_the_owners_line_over_the_name`,
`server_replay.a_begin_and_a_state_hold_only_what_was_set_since_the_signon`.
