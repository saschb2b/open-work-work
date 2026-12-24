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

With `SetGroupsFlee(true)` the attack captain weighs both sides twice a second while it has an enemy, for the first time
0.3 s after it took him. Read in the code of 1.29.2 (0xad1e20, 0xad2020, 0xad1d00) and borne out by the scenes below:

- Whoever is within 1200 of the captain counts with his level times the share of life he has left, a Hero with his own
  level. Illusions and buildings weigh nothing. The computer's and its allies' units are on its side, also those that are
  not in the group. A neutral player's unit weighs 0.9 of that.
- Units and Heroes are summed apart. Units that weigh 0.6 of the enemies' or less make the group weak. Above that it is
  strong if its Heroes weigh as much as theirs, if its units weigh over 1.5 times theirs, or if one Hero of the group has
  over 0.4 of his life.

What it found last counts at two moments, only [away from its home](player-ai-captain-fight.md#how-it-ends)
(`CaptainIsHome` false):

- **A hit** on one of a weak group sends everybody home in that tick. A melee script's group of nothing but casters goes
  home at any hit, as after `CaptainGoHome`: `CaptainInCombat` stays true and `CaptainRetreating` false.
- **A loss**, of its enemy or of one of its own, sends a weak group home and one with fewer than three fighters
  (0xacd509), though the next enemy stands beside it, and also when it was on its way or at rest. For a melee script a
  unit with mana that is no Hero is no fighter, a summoned one is. A campaign's script counts everybody. A group of seven
  stays whoever they are.

Without `SetGroupsFlee` a loss sends only those home of whom nobody fights or could hit the captain's enemy (0xad2bd0).
When nobody is left the captain is at home at once. common.ai's `InitAI` calls `SetGroupsFlee` for every computer but an
Easy one.

Recorded with `ai-captain-losses.j` on Plunder Isle, about 1000 from the home unless said otherwise. "Goes home" is `move`
home for everybody in the tick of the loss, with `CaptainRetreating` true:

| The group | What it loses | 1.29.2 |
|---|---|---|
| 3 Footmen on their way | one, killed, removed or given to another player | goes home |
| the same | one, released with `RemoveGuardPosition` | walks on |
| 4 on their way | one; two | walks on; goes home |
| 3 on their way, `SetGroupsFlee(false)` | one; all | walks on; the captain is at home at once |
| 3 on their way, 400 from their home | one | walks on |
| 3 in a fight | one | goes home |
| 3 at rest, their home was moved 1400 off | one; all | goes to the new home; the captain is there at once |

Ours asked only at the loss of its enemy: the last two of a wave went on into the enemy's base, and when they had died
their captain walked there alone.

Recorded with `ai-captain-odds.j` on Plunder Isle. The group stands 1200 from its home, all enemies are paused, everybody
has his life back ten times a second, and one of the group is hit or one of the enemies is killed 2.5 s later:

| The group | Its enemies | 1.29.2 |
|---|---|---|
| 4 Footmen, one is hit | 6 Footmen; 7 of the creeps' player; 4 Grunts; 6 and 2 more 1350 off | fights on |
| 4 Footmen | 7 Footmen | goes home |
| 4 Footmen, 2 of an ally beside them | 7 Footmen | fights on |
| 4 Footmen | 2 and a Paladin of level 1 | fights on |
| 4 Footmen | 3 and a Paladin of level 1 | goes home |
| 4 and a Paladin of level 1 | 7 Footmen | goes home |
| 4 and a Paladin of level 1 at 0.3 of his life; at 0.5 | 3 and a Paladin of level 3 | goes home; fights on |
| 4 and a Paladin of level 2 at 0.35 | 3 and a Paladin of level 1 | goes home |
| 2 Footmen kill one | 2 | goes home |
| 3 Footmen kill one; 2 and 2 Water Elementals; 2 and 5 Shamans | 2 | fights on |
| 2 Footmen and 2 Shamans kill one; the same for a campaign's script | 2 | goes home; fights on |
| 3 Shamans, one is hit; the same for a campaign's script | 2 | goes home; fights on |

A unit counts as a fighter by what the script is when it joins. A probe whose script turned into a campaign's a moment
later measured the melee script's rule.

The older recording fits the rule too: four Footmen of level 2 weigh 8. Two idle Murlocs 1080 to 1320 off weighed 1.8
with them. Against 5 it is 8 to 11.8, over 0.6, and they fought on until 32.3 s, when losses had tipped it. Against 6 it
is 8 to 13.8, under 0.6: home at 7.79 s, at the first hit past the first weighing. Against 8, 12 and 16 they turned at
the first hit, 8.2 to 8.3 s, and against 4 at 48.6 s. Not explained: with `SetGroupsFlee(false)` four Footmen went home
from 12 as well.

When the enemy chases, the group turns and attack-moves at it, then retreats again every 2 to 3 s while it is weak. Ours
compared hit points and called 1.5 times its own too much until
[#3390](https://github.com/saschb2b/open-work-work/issues/3390), so it left fights that 1.29.2 goes on with and died in
others that 1.29.2 leaves. At its home a group fights on however outweighed it is, and a retreating one that is hit there
turns on its pursuer (#1633). In the engine: `ai/g_bot_captain_odds.c`, `t_captain_odds.c`, `t_captain_losses.c` and
`t_captain_retreat.c`.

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
captain's: at a look every 0.5 s it takes the nearest enemy in its reach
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
attack-moving after each kill. Ours walked them to their guard point and never helped. They are the defence captain's: it
goes to the attacker with [all the units at home](player-ai-home-army.md#the-towns-attacker), as it does for its own town.
[An ally's building is hit](player-ai-unit-homing.md#an-allys-building-is-hit) has a clean scene per game (#1627).
