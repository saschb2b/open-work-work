# An Attack order whose target is lost

What 1.29.2 does when the target of an Attack order dies or is removed before the attacker gets there, and where a
computer's unit goes after its own attack ([#1737](https://github.com/saschb2b/open-work-work/issues/1737)). What
happens after the attacker's own killing hit is in [attack swings](attack-swing-rate.md#after-the-last-hit).

## Measured

`tools/parity/probes/attack-target-lost.j` on (4)Lost Temple. A paused Footman stands 500 east, the attacker gets one order.

| Attacker | Target lost | Then |
|---|---|---|
| A user's Footman, 300 or 800 away | dies or is removed on the way | keeps `attack`, walks on to the body, no order event |
| The same, the target walking off | dies 600 from its start | walks on to where it died |
| A user's Rifleman | dies once it is in range | the order ends at once |
| A user's Footman that attacked by itself, no order | dies on the way | turns back to where it stood |
| A user's Footman on an attack-move | dies on the way | goes on along its order |
| A computer's Footman | dies on the way, by a script or another unit | walks on to the body, 851974, `attack` back to where it was made, two 851974 there |
| The same, in reach between two swings | killed by a script | 851974 just before the target's [first death event](widget-death-events.md#a-units-death), stays |
| The same, guard position removed | dies on the way | walks on to the body, no order event |

- **The walk ends in reach of the body.** Seven Footmen stopped 161 to 168 from it. Their reach, range and both
  collisions, is 152. A Rifleman (reach 462) already counted as there at 470.
- **From any side.** Ten Footmen sent at one target in front of eight more enemies all fought again 7 to 8.5 s after
  the order (three runs, the target killed on the way). Ours need 7 to 8.5 s as well.
- **Nothing is attacked on the way.** With another enemy 250 beside the path a user's Footman passed it, reached the
  body and then took that enemy.
- **The way home starts with any Attack order's end** for a computer's unit without an AI script: after its own kill,
  at the end of an attack-move and at a lost target's body. It needs more than 81 from the spot it was made at (the
  same limit as [after Sleep](player-ai-unit-homing.md#when-an-order-ends)): 110 and 350 away went home, 60 and 64 gave 851974 alone.
- **An Attack order on a unit its player cannot see** is given as a point order at that unit's place. The follower
  in the first report of #1737 was one: it walked the whole way as an attack-move and then went home from its end.

## In the engine

`S_AttackWalkOn` (`skills/s_attack_lost.c`) turns the chase into a walk to the lost target's spot and leaves the issued
`attack` current until the unit stands. The waypoint's `collision` holds the distance that ends it, 16 more than the
weapon's reach: `ai_move_walk` stops there from whichever side the unit comes. A point of its own for each attacker
left crowds circling a taken one. `attack_stop_if_target_invalid` calls it for a
dead target, `S_AttackTargetRemoved` for one a script removes, while its place is still known. `S_AttackScriptDeath`
gives only attackers in reach their 851974 ahead of the death event.

`G_BotOrderEnded` (`ai/g_bot_home.c`) hears of every ended order. For `attack` it publishes 851974 and
`G_BotGuardBack` puts the unit on the list `G_BotReturnToSpawn` sends home on the next frame. Both leave out a
unit whose guard position was removed, workers, buildings and players with a running AI script, whose captains and
[walk home](player-ai-unit-homing.md) decide instead.

A unit that attacked by itself [goes back to where it stood](guard-position.md) instead (#3013).

Tests: `t_attack_target_lost.c`, `t_script_attack_loss.c`, `t_computer_attack_completion.c`.

## A target nobody can walk to

A target in a closed room or across water is lost as well: the attacker walks to the place nearest it that he can reach,
and there his order is over ([#3160](https://github.com/saschb2b/open-work-work/issues/3160)). Ours kept the order and
stood at the wall for good, some of a group where they had started.

`tools/parity/probes/chase-ends.j` on (4)Lost Temple: a paused Footman in a closed room of 8x8 cells with walls two
cells thick, so that no Footman reaches him from outside, the attacker at (560, 40) from him.

| Scene | 1.29.2 | Ours |
|---|---|---|
| `attack`, `smart` | order 0 after 1.4 s at (254, 17), as he arrives | 1.5 to 1.6 s at (240, 16) |
| He starts at the wall | order 0 after 0.6 s, no step | 0.7 s |
| The room closes when he is half way | order 0 after 1.7 s at (242, 23) | 1.6 s at (240, 16) |
| Three Footmen at once | three places on three sides, all with order 0 | the same |
| The room has an open side | walks round and strikes | the same |
| Idle, he sees the target himself | to the wall and back by up to 100, for good | the same |
| Attack-move and patrol past the room | keep the order and wander along the wall | go on along their way after 1.2 s |

`S_AttackEndPlace` (`skills/s_attack_lost.c`) looks through the cells round the target, ring by ring, for the free one
nearest it on the chaser's own ground. `move_fallback_steer` walks there as a point Move
[walks to its nearest point](move-unreachable-goal.md), and `S_AttackEndPlaceHolds` gives up a place that another unit
took. `S_AttackChaseIsOver` ends the chase there. An idle unit starts [home](guard-position.md) and takes the target up
again at its next look, hence the to and fro.

Tests: `t_chase_ends.c`, and across water
`wc3_movement.group_smart_attack_keeps_unreachable_member_on_its_side_of_water`.
