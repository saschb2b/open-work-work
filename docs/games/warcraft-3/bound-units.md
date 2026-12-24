# Units Held Where They Are

What a unit does that a net (Ensnare, Web), Entangling Roots or the pause of a Purge holds. It is awake: it turns, it
casts, and it fights what it reaches, but it cannot walk. A stun is another matter: Cyclone, Sleep, Aerial Shackles and
Storm Bolt are in [orders to a stunned or paused unit](held-orders.md#what-a-stun-leaves-of-an-order).

Code: `skills/s_bind.c`. `S_UnitIsBound` is any of the three, `S_BindBarsWork` a net or roots alone. Issues
[#2139](https://github.com/saschb2b/open-work-work/issues/2139) and
[#3179](https://github.com/saschb2b/open-work-work/issues/3179). The spells: [Ensnare](ensnare.md),
[Entangling Roots](entangling-roots.md), [Purge](purge.md).

Everything below is 1.29.2's, measured with a player's units on Plunder Isle. The probes are in `tools/parity/probes/`.
Events are listed as o (immediate), p (point) or t (target) with the order.

## The order it had

From `hold-keeps-order.j`, `net-on-errands.j`, `net-on-workers.j` and `net-acquire.j`:

| The unit | Net, Web | Entangling Roots | Purge's pause |
|---|---|---|---|
| Walks by `move`, patrols, goes to an item, to a heal, to a building site or a repair | keeps the order, stands, walks on afterwards | loses it for good, no event | as a net, then slowly |
| Fights what it reaches | fights on | loses it for good | fights on |
| Goes to an enemy it was told to attack | loses it, no event | loses it for good | keeps it |
| Chops a tree | `t harvest` again, then no order for good | the same | chops on |
| Walks to a tree or home with its load | keeps it | loses it, no event | not measured |
| Repairs or builds at the place | loses it, no event | the same, a builder after `o stop` and `t repair` | not measured |
| Channels (Blizzard) | `o stop`, then no order for good | the same | not measured |
| Waits its turn at a Gold Mine | keeps `harvest`; one a second goes in afterwards | loses it, no event | not measured |
| Mines inside | is not caught | is not caught | |

- A unit that keeps its order turns towards its goal while it is held.
- Roots add `undefend` for a Footman, idle or not, as
  [a pause does](issued-target-order-events.md#off-orders-as-a-unit-goes).
- The one miner whose turn it was as the hold came reads `harvest` for good and never goes in.

Ours ended the walk in Purge's pause. Under a net the walk went on on the spot, and the net took the goal away from
whatever the unit did, so a Peasant caught between two chops crashed the game.

## Orders from a script

From `net-new-orders.j`. A net and roots answer alike:

| Order | Net, roots | Purge's pause |
|---|---|---|
| `move` at a point or a unit, attack-move, `smart` at a point | taken, walks when it is free | the same |
| `attack` at a building or unit out of reach | taken as an attack at its place (`p attack`), which it walks to when it is free | the same |
| `attack` in reach | taken | taken |
| `smart` at an enemy out of reach | refused | refused |
| `patrol` | true with its event, then no order | the same |
| `harvest`, `smart` at a tree or a mine | refused, even beside the tree | taken |
| `repair` | refused, even beside the Farm | refused out of reach |
| a building | refused | taken, walks when it is free |
| `smart` at an own hurt building out of reach, at an item out of reach | true with its event, then no order | the same |
| `heal` | as ever: refused out of range | the same |
| `militia`, `burrow`, `submerge` and every other form | refused | taken |
| `blink` | refused | refused |
| `defend`, `windwalk`, `avatar` | taken | taken |

A refusal raises no event. Ours took all of these, and the unit marched on the spot.

## The command card

From `input-held-cards.j`, 27 unit types. Under a net these buttons are dark and their hotkeys dead:

- the work: Gather, Repair, Restore and Renew, Build, Unsummon, Call to Arms
- every form: Bear, Storm Crow and Corporeal Form, Burrow, Submerge, Stone Form, Metamorphosis, Robo-Goblin, Chemical
  Rage

Entangling Roots darken Attack as well. Purge's pause darkens nothing. Blink stays bright, and so do Avatar, Defend,
Wind Walk, Roar, Cannibalize, Detonate, Web and the other spells. `G_DarkenHeldWork` (`hud/card_lit.c`) darkens the
buttons, and the hold's start and end redraw the card.

From `input-held-clicks.j`, what a click does:

| Click | Net, roots | Purge's pause |
|---|---|---|
| Right click on an enemy unit out of reach | `t smart`, which it keeps, "Target is outside range." | the same |
| Right click on an enemy building out of reach | `t smart`, then no order, "Target is outside range." | the same |
| Attack, then an enemy out of reach | no order, "Target is outside range.", the cursor stays | the same |
| Right click on a tree | `p smart` at the tree: it walks there when it is free | `t smart`, then no order |
| Right click on a hurt Farm, a mine or an item | `t smart`, then no order | |
| Repair, then a hurt Farm out of reach | the button is dark | no order, "Target is outside range." |
| Blink, then a point | no order, "Caster movement has been disabled.", the cursor stays | the same |

The unit turns to what a right click named. A `smart` that is lost ends 0.1 to 0.15 s after the click, at a tree in
Purge's pause 0.7 s, and the turn goes on without it. Ours ends it with the click and turns as well.

## Whom it fights

From `net-acquire.j` and `net-hit.j`, a unit without an order:

- Under a net and in Purge's pause it takes on an enemy that comes into its reach, within half a second. One further
  away it leaves alone, also when that one shoots at it, until it is free.
- So does a unit the hold caught on its way to an enemy it took on by itself, and under a net one that was told to
  attack. In Purge's pause a unit that was told to leaves the near enemy alone.
- Under roots it takes on nobody and answers no hit until the roots are gone.
- A held Peasant does not run from a hit. It strikes back at the enemy beside it.
- Every hold begins with [a hit for nothing](status-effects.md#the-hit-for-nothing-before-a-spell) by its caster. The
  unit answers it as one that is held. Ours answered before the hold lay: a Peasant got a `move` away from the caster and
  ran when it was free, and a fighter turned to a caster it could not reach.

### Reach

From `net-range.j`: a netted Footman (range 90) hits an enemy whose centre is 187 away and not one at 197. Ensnare's
Melee Attack Range (`DataC`, 128) is the least a unit under a net reaches. A longer range stays: a netted Rifleman
shoots at 400. Ours gave every netted unit those 128. Whoever attacks a netted unit uses its own range, at a flyer on
the ground too.

## A computer's units

From `ensnare-order.j`, the events as the net falls on a unit of a computer:

| The unit | At the net | Under it and afterwards |
|---|---|---|
| Walks by `move` or an attack-move, or follows | `o stop`, then its order again: `p move`, `p attack`, `t move` | keeps the order and goes on |
| Idle, or at a repair | `o stop` | no order |
| Chops, or a Wisp at work | `t harvest`, then `o stop` | no order |
| On its way to a tree | `o stop`, then `t harvest` | no order |
| Brings its load home | `o stop`, then `t resumeharvesting` at the hall | no order |

A unit without an order gets `o 851974` as the net ends, and the computer gives a worker a new job. Ours treated all of
them as a player's units. Code: `S_NetEndsWork` and `S_NetGone` in `skills/s_bind.c`.

## Still different or not known

Ours, where 1.29.2 is known:

- In Purge's pause a script's `harvest` or `smart` at a far tree is lost half a second after it, and so is a right
  click on one. Ours walks there.
- A repairer and a builder that a net kept from the place read no order once they got there (`net-on-errands.j`). Ours
  work.
- The miner whose turn it was as roots came keeps `harvest`. Ours loses it.
- 0.4 s after a netted Paladin's click on an item no button is lit. Ours lights Stop.
- `ensnare-order.j`'s last computer has gold for its repair, brought by the netted workers' new jobs. Ours has none.

Not measured under a net: a building a script orders by its raw code (ours raises the point event and builds nothing), a
tower's right click on a far enemy, a harvest queued with Shift, a patrol to a unit, `smart` at a hurt Farm in reach, at
a Burrow, a Way Gate or home with a load (ours loses them), `unsummon` from a script, the way back out of a form,
Destroyer Form, Town Portal, Mass Teleport and Kelen's Dagger, and a creep's chase. Under roots: an attack in reach.

## Tests

`wc3_bind_orders.*` (the order it had), `wc3_bind_new_orders.*` (new orders, hits, whom it takes on, reach) and
`wc3_bind_card.*` (buttons and forms), all on `games/warcraft-3/game/tests/t_bind_fixture.h`.
