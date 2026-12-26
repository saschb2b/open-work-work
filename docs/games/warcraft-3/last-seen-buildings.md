# Buildings as the player last saw them

Once seen, a building stays in the fog. 1.29.2 draws it there as the player last saw it, until the player sees that place
again. Here a known building was drawn as it was, wherever it was: the player saw through the fog that it had been
finished, upgraded, given away or hit, and that it had died or walked off ([#3249](https://github.com/saschb2b/open-work-work/issues/3249)).

Measured in December 2026 from films of 1.29.2 at 1600x1200, on flat maps whose fog has no black mask. `plain.w3x` is an
empty one whose Player 0 starts in the middle. `last-seen.w3x` also has a Guard Tower with a speed: the head of the first
scene says how it is made.

```sh
cd tools/parity/probes
python3 input-probe.py input-building-last-seen.j input-building-last-seen.txt --stock last-seen.w3x --size 1600x1200   # each change, found again
python3 input-probe.py input-building-last-seen-2.j input-building-last-seen-2.txt --stock plain.w3x --size 1600x1200   # sites, upgrades, neutral ones
python3 input-probe.py input-building-last-seen-3.j input-building-last-seen-3.txt --stock plain.w3x --size 1600x1200   # a dead one for 48 s
```

## In 1.29.2

The picture stands completely still: between two shots of the same fog, up to 8 s apart, no pixel differs. Even the drops
of a Fountain of Health hang in the air.

| What happens in the fog | What the player goes on seeing |
|---|---|
| A site is finished, a Town Hall becomes a Keep, an Ancient uproots | The site, the Town Hall, the rooted Ancient |
| It is given to another player | The old owner's colour |
| It is killed or removed | The whole building, also when nothing is left of it any more |
| It walks off ([some can](moving-buildings.md)) | It at its old place |
| `SetUnitPosition` | It at the new place, at once, as it looked. The ground texture stays at the old one for some seconds |

- The place counts, not the building. Sight of the building somewhere else leaves the picture where it is, so one building
  can stand on the screen twice, and more often after it has been seen at several places.
- When the place is in sight again, what is there now is there at once. The ground texture of a building that is gone does
  not [fade](building-ground-textures.md) then.
- The remains of a building that the player saw die are a still picture as well. They go when the game removes them, 32.4 s
  after a Farm's death (its `death` and `StructureDecayTime`), out of sight too.
- A damaged building burns only while it is in sight.
- Neutral Passive's buildings follow the same rules: a merchant that is removed, a mine that collapses and a tavern that
  is given away stay as they were.
- The dot on the minimap goes with the picture: it stays with it, at its place and in its colour. Remains have none.

## In Open Work Work

`games/warcraft-3/game/units/last_seen.c`:

- After each fog update `G_UpdateLastSeen` looks at every building that a player with a screen knows and does not see.
  In the frame in which the player loses sight of it, it keeps a *look*: the entity state that player was sent, with its
  animation and its emitters stopped, no fire, no sound, and a turret's head pointing where it did. Players who lose sight
  of it in one frame share a look. `visibility_t.recalled` has the players of all looks.
- The server asks `game_export.RecallEntity` before `CustomizeEntity` and sends the look in place of the entity's state.
  That adds nothing to the wire. A replay's full view does not ask and shows the building as it is
  ([replays](../../architecture/replays.md)).
- A building that is removed, walks or uproots leaves its looks to an edict of their own, the *left picture*
  (`G_LeaveLastSeen`). It has no unit type, is sent only to those who remember it, and is freed when the last of them has
  seen its place. A look of its remains goes with the building.
- What hangs on the building now (buffs, beams, its tint) is not sent to a player who only remembers it.
- A click on a building that still stands there names it, as before. A click on the picture of one that is gone is a click
  on the ground (`G_ClickTarget`). What 1.29.2 does with such a click was not measured.
- The renderer lets a left picture take over the ground texture of the building it follows (`ground_is_taken_over` in
  `r_ubersplat.c`). Without that the texture was drawn twice while the old one faded. The texture of a place that has just
  come into sight changes at once (`ground_just_found`).
- A save holds the looks. Models are numbered anew with every map, so `G_RestoreLastSeen` names them again by unit type.

Limits:

- A building keeps eight looks. With more, the last is taken anew for all who have it.
- A computer keeps none. It goes on knowing the building itself while the building stands at its place.
- A picture on ground that a script blackens again is hidden until that ground is fogged, as a
  [known building is](fog-and-cinematics.md#direct-trigger-reveals).
- Buildings that the dark mask shows on ground nobody has seen follow the same rules here. In 1.29.2 that was not measured.
- A building that walked off has a shadow where the player finds it in 1.29.2. Here its shadow stays
  [at the place it left](moving-buildings.md#what-stays-where-it-was-made).

Tests: `games/warcraft-3/game/tests/t_last_seen.c`, `server_replay.the_full_view_shows_what_the_player_only_remembers`
and `tests/test_renderer_building_grounds.inc` (`the_picture_a_building_leaves_takes_its_ground_over`,
`what_the_fog_hid_does_not_fade`).
