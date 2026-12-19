# Disease Cloud and the Plague Ward

Which unit wears the green cloud, whom it infects and what it leaves behind ([#3024](https://github.com/saschb2b/open-work-work/issues/3024)).
The code is `skills/s_disease_cloud.c`.

## The rows

ROC and TFT author the same values. All four aliases have the code `Aapl`.

| Ability | Carriers | `checkDep` | Area | DataA, infection in seconds | DataB, damage a second | DataC, ward in seconds | UnitID | Targetart |
|---|---|---|---|---|---|---|---|---|
| `Aap1` | Abomination `uabo`, its cinematic copy `uabc` | 1 | 176 | 120 | 1 | 10 | `uplg` | `PlagueCloudCaster.mdl` |
| `Aap2` | the Plague Ward `uplg` itself | 1 | 250 | 120 | 1 | -1 | none | none |
| `Aap3` | Murloc Plaguebearer `nmpg`, Plague Treant `nepl` | 0 | 250 | 120 | 1 | 10 | `uplg` | `PlagueCloudCaster.mdl` |
| `Aap4` | none | 0 | 250 | 0 | 0 | -1 | none | `PlagueCloudCaster.mdl` |
| `Apts`, code `Apts` | Meat Wagon `umtw` | 1 | 0 | 0 | 0 | 0; its `Dur` is 10 | `uplg` | none |

All profiles name `Requires=Rupc`. The requirement counts only where the row has `checkDep` 1, for a map's copy too
(`G_UnitAbilityResearchAvailable`). `SetPlayerAbilityAvailable(p, id, false)` switches the ability off.

## What 1.29.2 does

Measured with `tools/parity/probes/disease-cloud-carrier.j` (rows) and `input-aura-carrier-art.j` (pictures).

| Carrier | Cloud model | Infects | Leaves a ward when it dies |
|---|---|---|---|
| any unit, Hero, flyer or building with `Aap3`, of a player, Neutral Hostile or Neutral Passive | yes | yes | yes |
| `Aap1` or `Aap2` whose owner has no `Rupc` | no | no | no |
| `Aap2` with `Rupc` | no, the ward's own model is the cloud | yes | no |
| `Aap4` | yes | yes, for good and without damage | no |
| stunned, put to sleep by a Dreadlord, invulnerable, exploding, about to reincarnate | yes | yes | yes |
| paused, banished, hexed | no | no | yes |
| a creep asleep at night | no | no | not measured |
| permanently invisible | yes, seen by those who see the unit | no | yes |
| hidden with `ShowUnit` | no, back when shown | yes | no |
| an illusion | yes | no | no |
| ability removed or forbidden, removed with `RemoveUnit` | no | no | no |
| a building under construction | no | not measured | not measured |

- The model is the ability's own Targetart. A map's copy with other art wears that art. It disappears at once.
- Cyclone was not measured. It counts as banished.
- Devotion Aura goes on under pause and Banish. The states above are the cloud's own rule, not one for all auras.

The Plague Ward:

- It is a real unit, the carrier's UnitID, for DataC seconds. It stands on the very spot, on a Farm's footprint and
  beside trees too, facing 270. The Meat Wagon's stands at the impact, beside a unit in its way.
- It belongs to the carrier's player and counts as summoned. A carrier's ward fires `EVENT_PLAYER_UNIT_SUMMON` with the
  dying unit as the summoner. The Meat Wagon's fires none.
- Its timed life is the buff `Bplg`, not `BTLF`. It dies with a death event.
- It infects through its own `Aap2`, so only for an owner with `Rupc`.
- No unit attacks it by itself. It is the only stock unit whose UnitData priority is 0. `S_AttackCanAutoAcquire` leaves
  out a ward with priority 0. An order still attacks it. Whether 1.29.2 reads the priority of other types so is not measured.

## Here

`cloud_sync_art` runs with the ability's update. It keeps one model a carrier in `cloud_fx`, which is not saved: a
loaded game's model is found again by its owner and ability. `S_PlagueWardAt` makes both kinds of ward.

A Neutral Passive carrier infects no player here, because a spell's `neutral` reads the target's side only
([#2931](https://github.com/saschb2b/open-work-work/issues/2931)).

## Tests

```sh
python3 tools/oww.py test wc3-engine 'wc3_disease_cloud.*'
python3 tools/oww.py test wc3-engine 'wc3_save.disease_cloud*'
python3 tools/oww.py parity disease-cloud-carrier
```

See also [creep combat effects](creep-combat-effects.md) and
[independent infections](status-effects.md#independent-disease-cloud-infections).
