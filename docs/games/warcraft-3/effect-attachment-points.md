# The Point An Effect Hangs On

Buff art, aura rings and `AddSpecialEffectTarget` hang on a named point of a unit's model. This page has what 1.29.2 does
with the name, and what becomes of the art when the effect or the unit ends. How large the art is and where the unit
itself is drawn: [size and place on a unit](ability-and-item-effects.md#size-and-place-on-a-unit).

## What 1.29.2 does

Measured for [#3133](https://github.com/saschb2b/open-work-work/issues/3133),
[#3134](https://github.com/saschb2b/open-work-work/issues/3134) and
[#3135](https://github.com/saschb2b/open-work-work/issues/3135) with pictures of `tools/parity/probes/input-effect-points.j`,
`input-effect-words.j` and `input-effect-first.j`. The rules between the measured names are read from its program
(`Warcraft III.exe`: the native 0x489320, the parser 0x4ac720, the search 0x966190, the word table 0x6db670).

- **Words.** The game knows 27 words and tells them apart by their first four letters. The data parts its words with
  commas, and an unknown word means `origin`. A script's words are parted by blanks alone and count in lower case only:
  `hand,left` is the one word `hand`, `hand left` and `left hand` are both the left hand, and `HAND LEFT` is nothing.
- **A name without a word** (`""`) makes no effect. The native returns null.
- **The unit's type adds words.** `Attachmentlinkprops` is `alternate` for Metamorphosis, the Obsidian Destroyer and nine
  other second forms, whose models have `Hand Left Alternate Ref` beside `Hand Left Ref`.
- **Which point.** The model needs the first asked word. Among its points with that word the one with the most asked
  words wins, where an earlier word counts more than all later ones, then the one with fewer words that nobody asked for, then
  the first in the file. `chest` on a Knight is the rider's `Chest Ref`, `chest mount` the horse's `Chest Mount Ref`, and
  `hand nosuch` on a Footman the right hand, its first.
- **No such point.** A unit shows nothing. A building shows the art on the first point of its model, which is mostly
  `Overhead Ref`.
- **No point in the data.** The art hangs on the first point of the model, whichever that is. 119 `Targetart`, 52
  `Casterart` and 73 `Specialart` sections of the stock data name none, among them a net on the ground (`Beng`), Holy
  Light's and Dispel Magic's glow and Slow. A Footman and a Peasant wear them on their left foot, `Foot Left Ref`, a
  Knight, a Grunt and a Paladin on their `Origin Ref`. Seen in pictures of a net
  ([#3368](https://github.com/saschb2b/open-work-work/issues/3368)).
- **Several arts of one buff** (`Targetattachcount`, Bloodlust's two hands) each need a point with exactly their words, by
  the program. The pictures have no unit without both hands: a Frost Wyrm and a Wisp have them too.
- **Items and destructables** show nothing, whatever points their models have. The script still gets its effect.
- **`origin`** is the model's `Origin Ref`: 64 below a Gryphon Rider's own origin, 73 below a Zeppelin's, up to 45 above a
  building's.
- **A point can be off.** Hands, feet, weapon, head and chest have a visibility track that ends with the flesh of the
  corpse, and the art on them with it. `Origin` and `Overhead` have none.
- **The Death goes on with the unit.** After `DestroyEffect`, or when a buff ends, the art plays its Death on the unit, in
  its size, wherever it walks. It stays on a unit that dies, and is gone at once with one that is removed or hidden.

## How it works here

`G_HangEffect` (`units/effect_socket.c`) reads the name and writes the words as the models spell them, `Hand Left`. A `?`
stands for a script's unknown word, a `=` in front for one of several arts, and a `*` alone for art whose data names no
point. The snapshot carries them with `EF_NAMED_ATTACHMENT`: the unit's number in `hover_value`, the words in `name`.
Both sides share the table in `common/attach_words.h`.

The game's renderer ranks the points of the unit's model (`MDLX_FindSocket`, `renderer/r_socket.c`), and
`R_HideUnplacedArt` leaves out art without a point before anything is drawn. Where the unit is not in the scene, the
art stands on its own origin, with `overhead` at the unit's radius x 2.5.

`G_EffectWearer` names the unit an effect is on. Once `DestroyEffect` or the end of a buff has started the Death,
`goalentity` is empty, so that no search takes the art for living art, and the wearer comes from the snapshot's fields.
The snapshot leaves the art out with a hidden or removed unit (`G_EffectInSnapshot`, `world/g_effect_sight.c`).

`G_SpawnAbilityEffectTarget` takes the point from the data (`Targetattach`, `Casterattach`, `Specialattach`,
`Effectattach`) and the caller's only where the data names none. Most callers name none, and their art takes the model's
first point then. It stood on the unit's own origin, first whatever the data said and then where the data said nothing.

A save has the model and the words of each effect as texts ([version 336](save-load.md)), because their numbers belong to
the running map and a load makes new ones.

Tests: `t_effect_sockets.c`, `t_effect_overhead_attach.c`, `tests/test_renderer_socket.c`,
`wc3_fog_effect_leak.art_on_a_hidden_unit_hides_with_it`.

## Not measured

- Art whose data names no point on a model without any. Here it stands on the unit's own origin.
- A Moon Well's water, whose art names no point either. The game moves its height by hand and leaves it on the unit's own
  origin. The well's first point, `Birth Link`, is 1 beside that.
- A point whose visibility track fades instead of switching.
- The shape of a net. 1.29.2's is narrower at the ground, to 0.72 to 0.86 of ours, and wider at the top. The bone of the
  net's hem has `DontInheritScaling`, which the renderer reads and does not follow (`renderer/mdx/r_mdx_anim.c`), and its
  parent enlarges the net for middle and large units.
