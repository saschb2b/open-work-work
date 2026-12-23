# The panel of a hold

A selected Orc Burrow, transport, Meat Wagon or Entangled Gold Mine with units aboard shows its seats in the info panel
instead of its damage and armor. Measured in TFT 1.29.2 at 1024×768
([#3298](https://github.com/saschb2b/open-work-work/issues/3298)). Drawn by `hud/hud_hold.c`, seats counted by
`skills/s_cargo_query.c`.

## Seats

A unit takes as many seats as its `cargoSize` in `Units\UnitData.slk` (`ucar` in a map): a Siege Engine 4, a Mortar Team,
a Kodo Beast, a Catapult, a Meat Wagon or a Glaive Thrower 2, a Footman 1. Every hold counts them that way, a Burrow, a
mine and a Meat Wagon's corpses too (map d below). `S_CargoSeats` gives a unit's, `S_CargoSeatsTaken` a holder's,
`S_CargoCapacity` those it has.

1.29.2 takes any number of seats from the ability's `Car1`. Ours stops at ten (`MAX_CARGO`), the most a stock hold has.

A unit of size 0 goes into no hold, and neither does its corpse (map e). In the stock table that is `-`: wards, uprooted
Ancients, burrowed Crypt Fiends and the three Pandaren of Storm, Earth, and Fire.

- A unit that needs more seats than are free stays out: `load` at it is refused, and with `smart` it follows the
  transport. With a Siege Engine, a Mortar Team and a Footman in a Zeppelin of eight, a second Mortar Team is refused and
  a second Footman takes the last seat (`tools/parity/probes/hold-seats.j`).
- The yellow bar above the holder fills one part for each seat: six of eight for a Footman, a Siege Engine and a Footman.
- With all seats taken, however few units that are, the card changes ([the buttons](#buttons-on-the-card)).

Ours counted heads before ([#3304](https://github.com/saschb2b/open-work-work/issues/3304)), so a Zeppelin took two Siege
Engines and two Footmen.

## Layout

| Seats | Sockets | First socket, top left |
|---|---|---|
| 1 | one | 495, 679 |
| 2, 3, 5 | one row | 471, 447, 398 at 679 |
| 4 | two rows of 2 | 471, 650 |
| 6, 7 | two rows of 3 | 447, 650 |
| 8, 9 | two rows of 4 | 422, 650 |
| 10, 11 | two rows of 5 | 398, 650 |

- A socket (`CargoBackdrop`) shows 42×52 pixels. They lie 49 apart across and 58 down, round (516.5,704). The texture has
  a clear rim, so its frame is larger. The icon fills its button, 0.02875 of the canvas and 37 pixels here
  ([the other buttons](command-card-layout.md#size-and-place-of-the-buttons)).
- An odd seventh, ninth or eleventh seat has no socket. A Zeppelin of seven with seven Footmen aboard shows six. Ours does
  the same, so in such a map the last passenger cannot be let out by a click.
- The unit's icon stands in the first of its seats with its life under it. The other seats show its dark icon
  (`CommandButtonsDisabled`) without life. A corpse has no life bar.
- The icon lets the unit out ([the order it raises](transport-script-orders.md#unload)). A dark one takes no click.
- The tooltip of both is the unit's name and its description (`Ubertip`).

The name and the line under it come from the stock layout `SimpleInfoPanelCargoDetail` (`SimpleInfoPanel.fdf`). The line
shows over a single row only: `Gold:4990` for an Entangled Gold Mine, else the class the holder has without passengers.
Over two rows the name stands alone. [That line](unit-class-line.md) reads
`Level 1 Mechanical` for a Goblin Zeppelin and `Mechanical` for a Meat Wagon.

## Who sees it

The owner, and a player with shared control. An enemy and an ally without it read the holder's ordinary panel, and so
does everybody once it is empty. Ours showed the passengers of all but the ship to everyone
([fog leaks](../../architecture/fog-leaks.md)).

Passengers are in no snapshot. `HUD_HoldChanged` keeps what each view was last sent of their life and sends the panel anew
when that changes. The mine's gold does so on [every panel of a mine](economy-and-unit-presentation.md#gold-of-a-selected-mine).

## Buttons on the card

The card leaves out what the holder cannot do now ([#3307](https://github.com/saschb2b/open-work-work/issues/3307)).

| Holder | Nobody aboard | Some seats free | All seats taken |
|---|---|---|---|
| Goblin Zeppelin, Transport Ship | Load | Load, Unload | Unload |
| Entangled Gold Mine | Load | Load, Unload | Unload |
| Orc Burrow | Battle Stations | Battle Stations, Stand Down | Stand Down |
| Meat Wagon | Get Corpse | Get Corpse, Drop All Corpses | Get Corpse, Drop All Corpses |

`S_CargoButtonShown` decides it by the ability's code (`Aloa`, `Adro`, `Adri`, `Abtl`, `Astd`, `Amed`), so a map's own copy
follows too. Ours went by the ship's rawcodes `Slo3` and `Sdro` before.

A Burrow with Peons shows Stop and Attack, and its Stop is never framed in green. No tower's is
([the lit button](command-card-layout.md#the-lit-button)).

A Burrow whose Peons have size 2 (map d) shows neither, as [it has no attack](orc-burrows.md#seats-and-the-attack).

## Reproduce

The scene has a script of its own; the pictures land in `build/parity/input-hold-panel/shots-retail`:

```sh
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-hold-panel.j \
  tools/parity/probes/input-hold-panel.txt --side both --timeout 400
```

For other sizes give it a copy of Lost Temple with changed data (`--stock build/holds/a.w3m`), made with:

```sh
build/bin/maptool -objects "MAP" -data War3.mpq -data War3x.mpq -data War3xLocal.mpq \
  -obj Abun.Car1=2 -obj Sch3.Car1=6 -save build/holds/a.w3m
```

| Map | Burrow `Abun` | Zeppelin `Sch3` | Ship `Sch5` | Wagon `Sch2` | Mine `Aenc` | Other |
|---|---|---|---|---|---|---|
| stock | 4 | 8 | 10 | 8 | 5 | |
| a | 2 | 6 | 7 | 3 | 3 | |
| b | 1 | 5 | 9 | 12 | 8 | 1.29.2 ended at the Meat Wagon of 12 |
| c | 3 | 7 | 9 | 10 | 4 | |
| d | 4 | 8 | 11 | 8 | 5 | `hfoo.ucar=2`, `opeo.ucar=2`, `ewsp.ucar=2` |
| e | 4 | 8 | 10 | 8 | 5 | `hfoo.ucar=0`, `opeo.ucar=0` |
| f | 4 | 8 | 10 | 1 | 2 | the Meat Wagon and the mine are full |

Tests: `python3 tools/oww.py test wc3-engine 'wc3_hold*'`.
