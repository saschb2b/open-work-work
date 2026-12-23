# Warcraft III Orc Burrows

## Runtime contract

Open Work Work models an Orc Burrow as a normal building attack plus a data-driven
cargo hold (`Abun`). The loaded Peons remain real units; cargo state controls
whether the Burrow may attack and which HUD controls are exposed.

### Empty vs occupied state

| State | Attack | Stop | Stand Down | Info panel |
|---|---|---|---|---|
| `cargo.count == 0` | hidden/disabled | hidden | hidden | normal Burrow stats + portrait |
| `cargo.count > 0` | visible/enabled | visible | visible | Burrow portrait + cargo slots |
| `cargo.count > 0`, `cargo.muted` ([below](#seats-and-the-attack)) | hidden/disabled | hidden | visible | as above |

Every gameplay attack entry point must also check `S_CargoAttacksEnabled()` so
hiding Attack is presentation, not authority.

### Cargo and attack timing

`S_CargoCapacity()` resolves the holder's `Abun`/`Acar`/`Aenc` alias and reads
its authored capacity. Standard Burrow data yields four slots, but UI slot count
must follow the ability data rather than hard-coding four.

For `N` [seats taken](hold-panel.md#seats), retail 1.29.2 scales the authored cooldown linearly:

```text
runtime cooldown = authored cooldown / (1 + N)
```

For stock `otrb` (`cool1=4.0`), that yields 2.00 s, 1.33 s, 1.00 s, and 0.80 s for 1–4 Peons, and restores 4.00 s when emptied.

A Peon that boards or leaves changes the cooldown already running too: what is left of it is scaled by the same factor,
as in 1.29.2 ([#3280](https://github.com/saschb2b/open-work-work/issues/3280)). The numbers are in
[a rate that changes during a swing](attack-swing-rate.md#a-rate-that-changes-during-a-swing).

A script's `unload` order at a Peon aboard lets it out and ends an attack the Burrow was ordered to make, as for
[every hold](transport-script-orders.md#unload).

If that scaled cooldown is less than or equal to the weapon damage point there
is no post-shot recovery. The attack state must begin the next swing/shot
immediately; leaving `wait == 0` in a `unit_runwait()` phase stalls after one
attack. Stop remains the normal way to terminate a persistent attack order.

### Seats and the attack

A map can give a Peon two seats (`opeo.ucar=2`). In 1.29.2 a Burrow whose first Peon takes several seats has no attack,
and never gets one again ([#3311](https://github.com/saschb2b/open-work-work/issues/3311)). An attack order at an enemy
returns false, it shoots at nobody by itself, and the card shows neither Stop nor Attack.
`tools/parity/probes/burrow-seats.j` boards units of one and two seats, in the order of the digits:

| Aboard | Attacks | Time between shots |
|---|---|---|
| 1, 11, 1111 | yes | 2.00 s, 1.33 s, 0.80 s |
| 2, 22, 21 | no | |
| 12, 112 | yes | 1.00 s, 0.80 s |
| 12, then the first is removed | yes | 1.33 s |
| 21, then the first is removed | no | |
| 1, which is removed, then 1 | yes | 2.00 s |
| 1, which is removed, then 2 | no | |
| 2, which is removed, then 1 | no | |
| 21, the first is removed, then 1 | no | |

This fits an attack that is given when exactly one seat is taken and taken away when none is, both counted. A first Peon
of two seats skips the former, so its leaving takes away an attack that was not given. The next one-seat Peon only makes
up for that. `cargo_add_unit` therefore sets `cargo_t.muted` once and nothing clears it. Ours counted Peons for the
attack and for the rate. Tests: `wc3_burrow_seats.*`.

Battle Stations lets one unit type aboard, so the probe's Burrow is a copy without it. Make its map and run it with:

```sh
build/bin/maptool -objects "MAP" -data War3.mpq -data War3x.mpq -data War3xLocal.mpq \
  -new otrb -obj opeo.ucar=2 -obj o000.uabi=Abds,Aspi,Abun,Slo3,Astd,Arbr -save build/holds/g.w3m
python3 tools/oww.py parity burrow-seats --stock "$PWD/build/holds/g.w3m" --ensure --timeout 600
```

### Cargo UI

With a Peon inside, [the panel of a hold](hold-panel.md) replaces the ordinary stats while the Burrow's portrait
stays. Clicking an icon lets that Peon out,
with [an order event and without ending the Burrow's own order](transport-script-orders.md#unload).

Cargo transitions invalidate the info panel, portrait, and command card so the
first load and final unload immediately switch presentation state.

### Stand Down

`Astd` unloads all occupants through the normal safe-placement/unpause path.
Stand Down is a state command and must be visible whenever an Orc Burrow has
cargo, even when a particular Warcraft data path does not list `Astd` in the
Burrow's `UnitAbilities.abilList`. The command-card builder therefore
synthesizes the stock `Astd` button for occupied Burrows and deduplicates it if
it is also authored normally.

Individual cargo-slot unload is distinct from Stand Down. Stand Down is the
place to restore worker work policy; individual slot unload only ejects the
selected occupant.

Stand Down assigns exit cells in admission order (#2273). In the Lost Temple
`burrow-stations.j` control, send two Peons in with staggered Smart orders, then reverse
their orders on the next call. The first out always takes (-80, -112) relative to the
Burrow and the second takes (-16, -112). The pair of Stop events follows each worker in
that same order. The generic instant drop empties the hold from the back, so Stand Down
uses the existing slot-zero unload repeatedly.

### Battle Stations and boarding

Open Work Work implements `Abtl` as a data-driven nearby-worker call: eligible Peons
inside its area are selected up to free capacity and receive the normal board-
transport movement. Smart right-click on a compatible Burrow uses the same
boarding movement. Actual loading happens only after the Peon reaches cargo
range; it is then hidden and paused.

**Who may enter** ([#3340](https://github.com/saschb2b/open-work-work/issues/3340)). In 1.29.2 a script's `board` at a
Burrow is always taken, and a unit that may not go in walks up to it. Both orders ask Battle Stations:

| Burrow | `board` | `smart` |
|---|---|---|
| stock | lets a Peon in, not a Peasant | the same |
| without `Abtl` | lets anyone in | lets nobody in |
| two copies of `Abtl` with other types | the last one's type | the same |
| `Abtl` with an empty Allowed Unit Type | | nobody |

Ours refused `board`, went by the first `Abtl` and took an empty type for everyone's (`cargo_load_type_allowed`,
`S_CargoOrderSmart`, `S_CargoOrderBoardByName`). Tests: `wc3_burrow_entry.*`.

**Boarding reach** ([#2158](https://github.com/saschb2b/open-work-work/issues/2158),
`tools/parity/probes/wisp-board-range.j`). In 1.29.2 a Peon boards a Burrow from a circle: about 203 from the centre on
the axes and (151, 151) or (-143, -143) on the diagonals, the hold's range 120 plus the Burrow's authored collision 72
plus the Peon's 16. `cargo_target_in_range` (`skills/s_cargo.c`) measures any building but an Entangled Mine that way,
reading the building's collision from its rows (`G_UnitRowsCollision`). Its edict collision is its pathing core, which
is too large. The Peon walks at the Burrow and boards on entering the circle. It used to be measured 136 from the 6x6
footprint, so it boarded at 225 on the axes and 0.1 to 0.4 s early. An Entangled Mine keeps its box
([#1680](haunted-and-entangled-mine-income.md)).

In `burrow-stations.j`, Peon 0 stops twice in 1.29.2 while Peon 1 approaches the same
face. Their circles are still clear. `s_cargo_lane.h` checks the next placement square
against another boarder's current and next squares. The worker closer to the face's
centre line has priority. Hiding a passenger releases its square. The first four
admissions now match 3.35, 3.75, 3.85 and 4.55 s, in order 1, 0, 2, 3.
The native hold is continuous where retail has two pauses.

On the second call Peon 0 is already inside the 208-unit circle. Sample the order,
facing and position every 0.01 s from 11.90 in `burrow-stations.j`. Move at 11.95
turns the Peon east on the 11.97 update. It stays at (-16,-112). The call at 12.00
returns with all four still visible and reading Board. The moving Peon turns back
and is visible at 12.06, hidden at 12.07. Both engines now show three hidden at
12.05 and four at 12.10. Omit Move and all four are hidden at 12.05.

To isolate the turn, place idle Peons 160 away on the four axes, facing 0, 15, 45
and 180 degrees off the direction to the Burrow. Call at 1.00 s. The first hidden
samples at 0.01 s intervals are 1.03, 1.06, 1.06 and 1.18 in retail. Board checks
facing before turning with the Peon's 0.6 radian turn rate. The displayed facing
lags the gameplay turn. `S_FinishPointTurn` accounts for a point order replaced in
the same frame. `s_cargo_turn.h` uses the ordinary Board movement record until its
first distance sample. The [timer pass](jass-timers.md) rechecks the order and
capacity at admission, so Stop can cancel it. A walker already approaching the
entrance keeps its existing turn and lane checks. See `t_burrow_turn.inc`.

**Script orders** ([#1764](https://github.com/saschb2b/open-work-work/issues/1764),
`tools/parity/probes/burrow-stations.j`). In 1.29.2, `IssueImmediateOrder(burrow, "battlestations")` returned true
and the Burrow read 852099. Inside the call each called Peon fired a `stop` (851972) issued order and a `board`
(852043) target order on the Burrow. It read `board` while it ran in and 0 once inside. A Peon just ordered to move
came too. `standdown` returned true, fired two `stop`s for each Peon and emptied the Burrow on the next tick. The
`Abtl`/`Sbtl` and `Astd` registry rows now name those orders. Before, both script orders returned false. The Burrow's own
event fires first, before the Peons' events (#2158).

**Both are casts** ([#3272](https://github.com/saschb2b/open-work-work/issues/3272)). They raise spell events and stay the
Burrow's order for its 0.51 s backswing. Orders during that time, an empty Burrow and the measurements are in
[work spell events](work-spell-events.md#battle-stations-and-stand-down). The buttons and a script's order run the same
cast: `CAbilityBattlestations` in `skills/s_cargo.c` and `CAbilityStandDown` in `skills/s_cargo_drop_all.c`. Only a
Burrow whose data lacks `Astd` still releases its Peons without a cast (`S_CargoStandDown`).

The bundled Warsmash checkout directly confirms generic Load/Smart boarding,
Burrow cargo combat, Stand Down, and cargo-slot UI. Its checkout does not expose
an `Abtl` implementation, so Open Work Work's nearby-worker auto-call is Warcraft
behavior layered on those confirmed cargo mechanics rather than copied from a
Warsmash `Abtl` class.

## Relevant files

- `games/warcraft-3/game/skills/s_cargo.c`
- `games/warcraft-3/game/skills/s_attack.c`
- `games/warcraft-3/game/hud/hud_unit.c`
- `games/warcraft-3/game/hud/hud_infopanel.c`
- `games/warcraft-3/game/skills/s_stop.c`
- `games/warcraft-3/game/units/m_unit.c`

## Shared transport unloading

`skills/s_cargo.c` shares cargo storage and removal with mobile transports.
Living boarding (`S_CargoTryLoad` and Smart's `S_CargoOrderBoard`) requires
`Acar`, `Abun`, or `Aenc`; `Amtc`/`Sch2` contributes corpse capacity only.
See [Meat Wagon corpse cargo](exhume-corpses.md).

`Adro` starts `cargo_move_unload`, a transport-owned `umove_t`: the first
passenger leaves immediately, then one leaves per Cargo Hold `Dur1` (seconds).
Zero duration is limited to one passenger per simulation frame. Repeating
Unload All while it is active does not reset the deadline or eject an extra
passenger. `Adri` stops the active order and ejects all passengers immediately;
a cargo-slot click still removes only the requested passenger.

The timer is the transport's `freetime` deadline in game milliseconds. The
existing save envelope preserves that scalar, the `F_MMOVE` active move, and
`F_EDICT` cargo references, so no extra thinker or saved C callback is needed.
`G_RunEntities -> monster_think -> cargo_move_unload.think` drives the sequence.
The normal move lifecycle cancels it on Stop, Move, death, or removal; the normal
monster scheduler suspends it while paused or stunned. On resumption an elapsed
deadline emits one passenger, without a catch-up burst.

PR #481 initially used an independent thinker, which continued unloading after
Stop/Move and during pause/stun. Its cited Warsmash `CBehaviorDrop.update` does
confirm Cargo Hold duration and first-passenger removal, but it is the unit's
active behavior, not a concurrent effect. The active move follows that ownership.
The point-target `Adro`/`Atdp` command sends the transport to the selected
pathable point before beginning the same timed unload sequence. The pending
arrival stores its concrete ability rawcode and waypoint identity in the save
schema; replacing the destination cancels that pending unload, including when
the replacement reuses the generic Move procedure. Passenger placement uses
the transport's arrival position and the shared unstuck search.

Verification: `make test-wc3-engine WC3_PATTERN='wc3_movement.unload_all*'`
covers command dispatch, duplicate orders, Stop/Move, pause/stun, death, instant
unload followed immediately by boarding, single-slot removal, mid-sequence
save/load, non-stock TFT duration, and a zero-duration ROC `Data11` hold.
The point-target path is covered by
`wc3_movement.zeppelin_unload_moves_to_selected_point_before_ejecting` and
`wc3_movement.replacement_point_order_cancels_pending_cargo_unload` in both
classic and TFT modes.
`wc3_spell.meat_wagon_corpse_hold_rejects_living_unit_boarding` covers the
corpse-only gate; the existing Exhume/corpse tests cover accepted dead cargo.

Pending point-unload state uses the normal entity record. The unload waypoint is relocated through the ordinary `F_EDICT` field schema, and the rawcode and spawn identity persist with the pending flag. Mismatched save versions or layouts are rejected. See [save-load.md](save-load.md).
