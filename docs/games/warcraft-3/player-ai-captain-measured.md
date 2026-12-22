# Attack captain and allied defence, measured

What 1.29.2's engine does with a computer's attack captain and with `SetDefendPlayer`, measured on 2026-12-14 (#584).
Where the captain itself is, and what its natives answer and change, is in [its walk](player-ai-captain-walk.md), whom it
fights and until when in [its fight](player-ai-captain-fight.md). The engine side lives in `games/warcraft-3/game/ai/g_bot_captain.c`; the script side is in [Player AI](player-ai.md#captain-group-flee-lifecycle).

## How it was measured

The Plunder Isle walkback kit: Player 2 is a computer forced to start at (3776, 4928) (S below). The map script makes
each scene's units relative to S, logs every issued order (all three order events), every hit, every death and each
tagged unit's place every 0.25 s, and writes the log with `PreloadGenEnd`.

- **Retreat probes** (two runs of four scenes): a minimal Player 2 AI script, packed as `Scripts\homing.ai` and started
  with `StartMeleeAI`, runs `InitAI`, `SetGroupsFlee(true)`, `CreateCaptains` and `SetCaptainHome(ATTACK_CAPTAIN,
  S+(−500,250))`. On each scene's `CommandAI` it runs `InitAssault`, `AddAssault(4,'hfoo')`, waits for `CaptainIsFull`
  and calls `CaptainAttack(S+(−2300,450))` once. Four Player 2 Footmen start at S+(−1100,330); 1, 3, 4, 5, 6, 8, 12 or 16
  Player 1 Footmen, with nobody controlling them, stand at the goal.
- **Ally probe** (one run of three scenes): Player 2 runs the stock melee AI and is allied with Player 1
  (`bj_ALLIANCE_ALLIED_VISION` both ways). Four idle Player 2 Footmen stand at S+(−1100,330). A Player 1 Farm stands at
  S+(−1500,600) or S+(−2500,600) with a paused Player 1 Footman beside it. Three Neutral Hostile Footmen are ordered to
  attack the Farm, or the Footman, at 1 s.

Retail ran through `python3 tools/oww.py retail MAP --result NAME.txt`; ours ran the same map natively with
`-com_fast_forward`. The generator script is attached to the #584 comment of 2026-12-14.

## Group retreat

1.29.2 orders every member of the attack captain to move to its home at once, without a script call, in the tick one
of them takes a hit while the hit points of the enemies near it are over 1.5 times its own. Picking targets is not
enough: against 12, U0 got its attack order at 7.51 s and turned at the first hit it took, 8.31 s. Against 6 (exactly
1.5) U1's own first hit at 7.758 s changed nothing, and the hit it took at 7.789 s turned the group in that tick. The
same happens mid-fight once losses tip the sums. There is no persistence delay. Two idle Murlocs 1080 to 1320 from the fight did not
count: against 5 they would have tipped the sums on contact, and retail fought on.

| Foes | 1.29.2 | Own / enemy hit points then |
|---|---|---|
| 1, 3, 4, 5 | no retreat on contact | 1680 / 420 to 2100 |
| 5 | retreat at 32.3 s, mid-fight | 831 / 1374 |
| 4 | retreat at 48.6 s, mid-fight | about 430 / 646 |
| 6 | retreat at 7.79 s, 0.03 s after the first hit | 1680 / 2520 |
| 8, 12, 16 | retreat at 8.2 to 8.3 s, at the first hit | 1680 / 3360 to 6720 |

When the enemy chases, the group turns and attack-moves at it, then retreats again every 2 to 3 s while the ratio
holds. Ours retreated to map (0, 0), 2.5 s after its Footmen picked targets: `InitAssault` cleared the home
`SetCaptainHome` had set, and the turn waited on a persistence guess counted from target pick-up. Both are fixed (#1621;
`t_captain_retreat.c`). It turns only [away from its home](player-ai-captain-fight.md#how-it-ends): within 700 of it a
group fights on however outweighed it is, and a retreating one that is hit there turns on its pursuer (#1633).

For [#1633](https://github.com/saschb2b/open-work-work/issues/1633), four Footmen at 200 of 2000 life faced one
Rifleman. After his first weapon hit the map paused him and placed him 350 west of the same victim before each
scripted hit, first 1.5 s later to start the retreat, then once at the offset below. The AI sampled
`CaptainRetreating()` independently through a lumber marker. Times are scene seconds. Home was (−500,250).

| Follow-up | Move home | First clear sample | First member x then | Group response |
|---|---|---|---|---|
| Quiet | 9.250 | 11.266 | −1531 | Kept moving home |
| +1.95 s | 9.250 | 11.227 | −1547 | Attack at 11.203 while flag still set |
| +2.05 s | 9.250 | 11.266 | −1531 | Attack at 11.305 |
| +2.05 s, speed 135 instead of 270 | 9.250 | 11.266 | −1759 | Attack at 11.305 |
| +2.05 s, assault setup delayed 0.55 s | 9.016 | 10.820 | −1575 | Attack at 11.063 |

All four members attacked the shooter's point on either side of the quiet control's flag change.
Halving speed changed progress without changing the clear time: the captain runs home ahead of its group and the flag
clears when it is within 500 of its home ([its walk](player-ai-captain-walk.md#in-a-fight)). Delaying setup changed
formation too, so it does not isolate an absolute AI tick. The captain answered the hit at +1.95 s because it was within
700 of its home by then ([whom it takes](player-ai-captain-fight.md#whom-it-takes)).

## Home after a cleared goal

When the last enemy at the goal dies, 1.29.2 orders every member to move to the attack captain's home in the same frame
(after 1, 3 and 4 foes alike), although the script never calls `CaptainGoHome`. Ours now walks home in
the frame of the last kill (#1622, `G_BotCaptainLost`, `t_captain_goal_cleared.c`), if the captain itself
[had taken that enemy](player-ai-captain-fight.md#how-it-ends). The point attack at death names the lost foe's last
position, as the separated targets below show.

## Order events

A trigger on `EVENT_PLAYER_UNIT_ISSUED_*_ORDER` sees each captain order in 1.29.2:

- at `AddAssault`, the nameless immediate order 851974, then `move` (851986) as a target order on a widget near the
  members (scene of 3 foes: members' centre -1002,192, widget -991,233), which is the captain itself;
- `AImove` (851988) to the `CaptainAttack` goal, which then reads as the current order;
- `attack` (851983) at one enemy's position, 3 s after the AImove and at kills (#1734);
- `move` home, at a retreat or a cleared goal.

The original captain trace logged 851974 from killers in the frame their target died. A separate direct-attack
probe found 851974 at the end of the backswing. See [the attack completion](attack-swing-rate.md#after-the-last-hit)
for the seated direct-attack measurements ([#1737](https://github.com/saschb2b/open-work-work/issues/1737)).

Ours fires 851974 and `move` at `AddAssault` (`t_captain_group.c`), `AImove` at `CaptainAttack` and `move` home at a
retreat, a cleared goal and `CaptainGoHome` (`t_captain_order_events.c`, #1623). The target widget of `AddAssault`'s
`move` goes along with the captain in 1.29.2. Ours is a point where the captain stood at the order, so a script that
keeps the widget and reads it later gets the old place.

A separate seated probe distinguished the direct `AttackMoveKill` call from autonomous retargeting. The call issued one
point `AImove` to each of three members before returning. After `CaptainAttack`, retail's first autonomous `attack` was
to the same nearby position in three layouts with reversed enemy creation and swapped opponents. It came 1.405 s after
the initial `AImove`. When the foe there died, the group issued `attack` at the dead foe's last point and resumed
`AImove` to the captain's goal. A different live foe drew the next `attack` about 1.894 s later. The choice is the
captain's: at a look every 0.5 s it takes an enemy within about 470 of itself
([its fight](player-ai-captain-fight.md#whom-it-takes),
[#1734](https://github.com/saschb2b/open-work-work/issues/1734)).

**Target loss in 1.29.2.** On an empty map, Player 1 (computer, playing, AI lumber marker 41) sent three Footmen
from home (-900, 0) toward (400, 0) at 2.200 s. Pause two hostile Footmen at (-160, -220) and (-100, 220).
Log issued orders, current orders and damage sources. All three hit the first foe before `KillUnit` at 8.000 s.
Each immediately issued 851974 then point attack at (-160, -220), including the member that hit at 7.760 s.
All three then issued point AImove to (400, 0). At 8.505 s they attacked the second position. Killing that foe
at 13.000 s gave each 851974 and point attack at (-100, 220), then the group moved home. Current matched issued.

**A trigger that answers one of these orders** (`ai-captain-replaced.j`): member 1 is sent to (-1100, 250) with `move`
from the event of its 851974, from that of its `attack`, or two seconds before the kill. Its `move` survives the group's
`move` home, and after one in the event of the 851974 its `attack` is not issued any more. With another enemy left the
group's `AImove` calls it back. Home at its point it has no order, and the captain calls it in that tick or 0.1 s later.

`G_BotCaptainLost` runs after the corpse flag is set and before the death events. Only a member that fights the
captain's enemy on a group order reports the loss, not one with an attack of its own at him. The order is asked again
after each listener. `t_captain_target_loss.c` covers these, a nested kill, a lethal hit through the scheduler and an
enemy that is removed, turned invulnerable or given up.

## Allied defence

| Scene | Ally first hit | 1.29.2 responds | 1.29.2 first hits the attackers |
|---|---|---|---|
| Farm 400 from the Footmen | 2.84 s | 3.0 s, attack-move at the attackers | 9.8 s |
| Farm 1400 away | 2.63 s | 4.0 s, `AImove` toward them | 19.5 s |
| the Player 1 Footman | 3.40 s | 2.0 s | 4.9 s |

The computer's idle Footmen go to the attacked ally's Farm or unit, not to the ally's start location, and keep
attack-moving after each kill. Ours walked them to their guard point and never helped. Now they answer a hit on an
allied building as 1.29.2's do: see [an ally's building is hit](player-ai-unit-homing.md#an-allys-building-is-hit),
measured with a clean scene per game (#1627).
