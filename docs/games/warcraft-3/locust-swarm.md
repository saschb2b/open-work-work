# Crypt Lord Locust Swarm — Patches 5–8 (controller, combat, lifecycle and presentation)

## Source and contract

`AUls` is a self-target ultimate. The active AbilityData row supplies `UnitID`,
`Dur`, `Area`, and `DataA`–`DataE`; the reference Warcraft data uses `uloc`,
30 seconds, 800 range, 20 locusts, 0.2-second release interval, seven attackers
per target, a 0.75 healing factor and a 20-health return threshold. **Gameplay
reads the concrete row**, so custom map values override those stock numbers.
`AOls` (Voodoo Spirits) now dispatches through `CAbilityLocustSwarm` too, but
reads its **own** `UnitID`, `Dur`, `Area`, `targs` and `DataA`–`DataE` values;
it must not inherit stock AUls counts, targeting or healing parameters.
The swarm applies the authored ability target-category mask alongside the
locust weapon mask; it intentionally does not exclude ordinary physical hits
merely because the victim is spell immune.

## Release lifecycle

`CAbilityLocustSwarm` is now an ordinary non-channelled no-target cast.
The ability validates presence of a summoned `UnitID`, positive `Dur`, positive
`DataA` and positive `DataB` before a committed cast. On execution it creates
one invisible `locust_swarm_think` controller, which retains the caster's
`spawn_time` identity and an authored release schedule. The first release occurs immediately on the next simulation think, followed
by interval-spaced releases. This first-release policy remains provisional
until verified against retail. Each release uses the current caster location and the existing summon helper
`S_SummonAbilityAt` (food, spawn and ownership events). Each summoned unit
gets a `locustMember_t` with the controller pointer, its spawn generation and
its release index. Membership is distinct from the caster's generic `owner`
field. Summons have **no individual `BTLF` timed-life status**: an independent
status expiry would trigger ordinary `unit_die` while `locust_member_think`
replaces the unit's corpse/death-animation thinker, leaving a stationary corpse.
The controller owns all member lifetimes. At expiry, members with no damage
credit are immediately hidden and queued for deferred removal; members with
credit fly back to heal before disappearing, bounded by the recall grace
period. Recasting, teleporting, caster death and stale owner identities remove
all members regardless of remaining credit. A locust naturally killed by
combat still generates its normal death events, then its custom thinker queues
removal so no frozen model is left. Deferred removal preserves same-frame
simulation safety and releases normal unit/game resources. The controller does **not** cancel when the Crypt Lord moves
or attacks. It catches up on elapsed simulation deadlines after a delayed tick,
with a per-tick release budget of 32 and a protective ceiling of 256 units
for malformed custom `DataA`. A release slot is spent even if a pool/spawn
allocation fails, preventing infinite retry loops.

## Saved state

The typed pools use component IDs 32 `LOCUST_SWARM` and 33 `LOCUST_MEMBER`;
ID 31 is Impale and ID 34 is the independent Impale lift. The component schemas serialize authored schedules, target identities,
attack deadlines, damage credit and recall phase/deadline. Controller and
member thinkers are registered for save/load. The controller is game-owned
and invisible (`SVF_NOCLIENT`), not a client-side simulation or a Warcraft
JASS channel.

## Remaining phases

Patches 5–8 implement release, target acquisition, authored attacker caps,
ordinary physical attack damage, damage-credit healing, expiry recall, caster
death/teleport cleanup, recast replacement, the `AOls` Voodoo Spirits alias,
and optional model-authored Walk animation and looping ability sound.

The member thinker replaces `monster_think`, so ordinary Move/Attack order
callbacks cannot move a locust. Members instead steer directly using the
summoned unit's authored MoveSpeed, one pass at a time as measured below: to a
roam point within `Area` of the caster (`locustMember_t.roam`), to the nearest
eligible enemy there for one bite, then to the next roam point, or home first
when the credit it had as it bit reached `DataE`. The authoritative steering updates both `s.origin2` and `s.origin`,
plus height and linkage, for networked client presentation. The authored
`Walk` sequence advances in the member thinker if present; custom units
without that animation still move normally. The attacker occupancy cap is
checked on *acquisition*, not against a member's own valid reservation.
The controller resolves `SoundLooping` through the generic ability sound path.

Run `python3 tools/oww.py data slk UnitWeapons uloc`. Stock `weapTp1=missile` has
`dmgpt1=0`, `backSw1=0`, range 10, zero launch offsets and speed 500. The locust flies at height 150.
In reach, `next_attack_ms` holds the speed-adjusted damage point. Leaving reach cancels the windup.
The member releases its reservation and chooses home or another pass before firing. The shared
`fire_rocket` takes the first 3D step immediately (#1538), so even a short horizontal shot can spend
another frame flying. The saved missile carries its owner and roll, and the channel records the target
generation as for reflected shots. Only a landed primary hit credits actual life lost, capped at lethal.
Custom melee members still hit directly. See `t_locust_missile.c` for the scheduler and reload cases.

## Measured in 1.29.2

`tools/parity/probes/locust-swarm.j` (#1810), run with
`python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/locust-swarm.j --retail --native --timeout 300`:
a level-10 Crypt Lord at 60 % life casts Locust Swarm level 1 beside the hero-effect kit's six enemy units (2000
life, disarmed); the probe logs every bite with the locust's handle, every locust's place and order every 0.2 s, and
the Crypt Lord's life.

- **A pass, one bite.** A locust flies (400, `uloc`'s speed) to a point, takes an `attackonce` order on an enemy
  there, bites once and at once flies straight to its next point: 7 to 12 bites a locust in 30 s, 201 in all,
  about 2.7 s apart. The engine kept a locust on its target, biting every second: 547.
- **Roam points:** within `Area` (800) of the Crypt Lord, uniform in radius (204 turnarounds from 13 to 754) and in
  direction. The first `attackonce` came 0.8 s or more after a locust's release.
- **Targets:** the nearest to the Crypt Lord, at most `DataC` (7) at once: Footman 115, Archmage 72, Siege Engine 14;
  no bite on the Gryphon (air), the Scout Tower (`targs` lacks `structure`) or the spell-immune Footman.
- **Home:** after its third bite a locust flew through the Crypt Lord and healed it 30.5: 0.75 x (14 + 13 + 13) and
  regeneration. It decided when it fired, before the bite landed, with 0, 14 and 27 of credit against `DataE` 20.

After #1810 the engine landed 237 bites. Repeating the same probe on `4cedf5a9b` gave 239, first at
1.50 s. With missiles (#2093) it gave 238, first at 1.60 s, versus 201 at 1.88 s in a fresh retail run.
Match each bite by handle to the first idle sample after `attackonce`. Retail's first attacker was
attacking at 1.60 s, idle at 1.80 s and hit at 1.88 s. Native was attacking at 1.40 s and sampled idle
just before the hit at 1.60 s. The 0.2 s polls only bound launch time. In 116 native and 148 retail
passes an idle sample was visible by impact. Flight alone does not explain the pass rate. Whether
retail requires a turn before firing remains unmeasured.

## Regression fixtures

`game/tests/t_locust_swarm.c` uses a deliberately non-stock `AUls` row with
`DataA=3`, `DataB=0.25`, `Dur=5`, `UnitID=hfoo`, a reduced target cap and
custom return fields. `t_locust_swarm_passes.c` checks the measured pass: one bite
a pass, roam points within `Area`, home after the third bite. `t_locust_swarm.c` tests delayed release, caster movement, catch-up,
identity cleanup, and save/load midway through release. The fixture is
synthetic and does not require the user's Warcraft archives.

Patch 8 adds alias-data and optional Walk-animation tests. Patch 7 adds tests
for expiry recall and credited healing, caster death, spell teleport,
successful recast and mid-recall save/load. Patch 6 tests attacker reservations,
normal physical damage and return healing, invulnerable/allied target rejection
and a member mid-flight save/load round-trip. These fixtures are synthetic and
do not require Warcraft archives. Retail orbit and missile presentation remain
visual verification gaps.

## Movement fix after Patch 8

The source shipped with Patches 5–8 overrode `monster_think` but issued
normal attack/return orders. Those orders did not have their normal movement
callbacks stepped, and seeking members had no idle movement at all. The
follow-up fix gives `locust_member_think` authoritative flight steering and
explicit Walk animation advancement, without adding a save field or any
client-specific gameplay branch. Synthetic tests cover idle/caster-follow
movement, target pursuit at a full reservation cap, and return healing.
The exact retail orbit paths remain unverified.

## Retail screenshot follow-up: idle flight and expiry

Two comparison screenshots show locusts spread broadly over the nearby area,
with members still travelling even without visible targets. The idle steering
became the measured roam points (see below). A second defect had allowed
`BTLF` to kill locusts into the default Death/corpse lifecycle, despite their
custom thinker not advancing that lifecycle. Locust lifetime and final removal
are exclusively controller-owned, so the swarm leaves no stationary corpses.
Expiry preserves return healing until arrival or the existing eight-second
upper bound, then forcibly removes remaining members. This fixes cleanup for
`AUls` and `AOls` without new save fields or client-side gameplay code.
