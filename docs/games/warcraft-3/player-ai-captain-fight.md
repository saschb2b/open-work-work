# The Fight Of A Computer's Attack Captain

In 1.29.2 the attack captain fights, not each of its units: it looks for an enemy, sends its whole group at him and
decides when that is over. `CaptainInCombat(true)` answers for that fight. Open Work Work let every unit attack-move by
itself until [#2139](https://github.com/saschb2b/open-work-work/issues/2139) and asked whether a member had ever fought
somebody who still lived. A Footman that its own Blood Mage's Flame Strike had burnt was in a fight for the rest of the
game then, and common.ai's `SleepInCombat` waited for the end of it. Where the captain is and what its natives answer is in
[its walk](player-ai-captain-walk.md), whom it calls back to the others in [its group](player-ai-captain-group.md), when it
is outweighed in [the captain, measured](player-ai-captain-measured.md). The defence captain, which
[leads the units at home](player-ai-home-army.md), fights by the same rules.

## Measured in 1.29.2

Plunder Isle, a computer with three Footmen and an AI script of the probe's own. Points are relative to its start
location: the home is (-500, 250), the goal (-2300, 450), and an enemy stands paused beside the way at (-1700, 683). The
probes are `ai-captain-combat.j` (24 scenes), `ai-captain-fight.j`, `ai-captain-stray.j`, `ai-captain-creeps.j`,
`ai-captain-kills.j` and `ai-captain-replaced.j` with their `.ai` in `tools/parity/probes/`, each with its command in the
header.

### Its orders

- `AImove`, `attack` and `move` go to the group as a script's group order does (`aimove-group.j`), twelve units at a time:
  every member is issued the same point, walks to [its own place](group-order-spread.md) round it and goes at the slowest
  member's speed. Fifteen Footmen came home to a grid of twelve and a row of three round the same point.
- `AImove` is a plain walk. Nobody on it takes an enemy or answers a hit by himself (`aimove-enemies.j`), and nobody in
  the group answers another's call for help (`ai-captain-stray.j`, scenes 9 and 10).
- In a fight it gives no orders but those below and the call to [a member that is away](player-ai-captain-group.md#the-rules),
  whatever the script repeats.
- A trigger can take a member out of its hands (`ai-captain-replaced.j`). The `move` home passes over one that the
  trigger's own `move` has sent away, `AImove` calls that one back.
- While the captain walks, a member without an order gets 851974 and an order on the captain itself in that tick or 0.1 s
  later, `AImove` on the way out and `move` on the way home, and goes along. Once he rests nobody is called.
- In a fight a member whose order has ended gets 851974 and `attack` at the enemy's place in that instant, or `move` on the
  captain if it is not near him (0xad8830). That is how [a wounded one](ai-unit-flee.md#what-follows-a-step) comes back from
  its step.

### Whom it takes

Every half second, at rest, on the way out and on the way home, but not while `CaptainRetreating` is true:

| | |
|---|---|
| The nearest enemy in its reach, half as far as [its group may spread](player-ai-captain-group.md#the-rules) (0xac9b00) and to his edge: 437.5 for three, 550 for twelve | yes at 438 to 470 between centres, no from 478. A paused unit, a Farm and an awake creep too |
| The enemy a member fights by itself | yes, one 905 from the captain by a member 800 off |
| One that nobody in the group can hit | no: a Gryphon Rider for Footmen, also when it hits them; an invulnerable one |
| A sleeping creep | no, beside the way and at the goal of `CaptainAttack`. The unit `AttackMoveKill` named, yes |
| Anybody, without a group | no |

An enemy that hits a member is taken in that tick, however far off he is (1782) and also when he outweighs the group. A
retreating captain answers a hit only while `CaptainIsHome` is true, and leaves its retreat for it. That is the pursuit of
[#1633](https://github.com/saschb2b/open-work-work/issues/1633).

Taking an enemy gives every member that does not fight yet `attack` at the place he has in that tick. Each member then
goes for:

- an enemy of its own that is close by, if there is one: 168 to 301 away, not 339 or more;
- otherwise the captain's enemy, from however far (908) if its player sees him, asleep or not;
- if its player does not see him, whomever it meets within its own acquisition range on the way (514, 387).

A member whose enemy is lost takes the captain's at the next look, from 706 away. While nobody fights yet, a look sends
nobody at an enemy from afar: three Footmen walked at one that had hit them from 1782 away, saw him 707 and 570 off and
took him up together once the first of them was 500 from him (`ai-captain-stray.j`, scene 9). All three left a paused
enemy in that tick for one that could fight and turned up 82 beside him, though not for a second paused one
(`ai-captain-replaced.j`, scenes 7 to 9).

The captain walks to within 200 of the nearest enemy its group fights and follows him, round trees too (scene 11). A
second hitter changes nothing.

### How it ends

| What happens | Orders | `CaptainRetreating` |
|---|---|---|
| Its enemy is killed and members that fought him have another one close by | 851974 and `attack` at the dead one's place for those that fought him | the fight goes on |
| He is killed and another enemy is in its reach or fought by a member | the same, then `AImove` to the goal for everybody, those that still fight too. The next look takes the other one | false |
| He is killed on the way out or home and nobody is left | the same, then `move` home for everybody | true until it is within 500 of its home and half of the group is [near it](player-ai-captain-group.md#the-rules) |
| He is killed away from home and the group is [too weak or too small](player-ai-captain-measured.md#group-retreat) for the next one | the same, if `SetGroupsFlee` | true |
| A member is lost and leaves the group too weak or too small in that way | `move` home for everybody, if `SetGroupsFlee` | true |
| He is killed while the captain is at rest | the same, then `AImove` to where it stood before, also when its home was moved meanwhile (`ai-captain-new-home.j`, scene 4) | false |
| He is killed or removed while `AttackMoveKill`'s target lives | `AImove` to the target | false |
| He is removed, or goes over to a friend (0xad7fb0, not measured) | the same, then `AImove` to the goal, or home from the way home | false |
| He is made invulnerable | as killed | true |
| Nobody in the group has struck for 5.5 to 6 s | as removed, at his place by then, from those that still have him | false |
| The group is hit away from its home while it is [outweighed](player-ai-captain-measured.md#group-retreat) | `move` home for everybody, if `SetGroupsFlee` | true |
| The same, not outweighed, but a melee script's group has only casters (0xacdd93, `ai-captain-odds.j`, scene 20) | `move` home for everybody, as with `CaptainGoHome` below | false |

Orders and answer change in the tick it happens. The loss of any other enemy changes nothing: a member whose own one
died got no order. A hit within about 0.3 s of taking an enemy or of turning home turns nobody. An enemy that hit from
afar starts the wait for a blow, and the first member to meet him starts it once more: nobody had struck him 5.5 s after
his hit and the fight went on (`ai-captain-stray.j`, scene 9), but one that nobody met was let go then (scene 10).

### Its natives in a fight

| Native | Effect |
|---|---|
| `CaptainAttack`, `AttackMoveKill` | no order for the group. The captain itself walks to within 200 of the goal and comes back to the fight |
| `CaptainGoHome` | `move` home for everybody, `CaptainInCombat` stays true, no retreat. Once the captain is within about 500 of its home everybody gets `attack` at the same enemy again. If he is removed before that they go on home, with `move` (read in the code: that is [the captain's last order](player-ai-captain-group.md#the-rules)) |
| `AddAssault` | the new member gets 851974 and `move` on the captain, and `attack` at the enemy once the captain has found it near, a second later (`ai-captain-fight.j`, scene 6) |

## In the engine

- `ai/g_bot_captain.c`: the fight. `G_BotCaptainLook` is the look each half second (`G_BotCaptainWalk` calls it),
  `G_BotCaptainHit` a weapon's hit after its damage, `G_BotCaptainLost` a death before its events, a script's removal
  and, asked each frame, an enemy turned invulnerable.
- `ai/g_bot_captain_odds.c`: whether the group is strong enough, twice a second (`G_BotCaptainWeigh`) and after a loss
  (`G_BotCaptainGivesUp`).
- `ai/g_bot_captain_orders.c`: the group orders, through `S_MoveScriptGroupOrder` like a script's `GroupPointOrder`, and
  the calls on the captain itself.
- `captain_follow` in `ai/g_bot_captain_walk.c`: its way round trees, to the member nearest to its enemy.
- `G_UnitCallForHelp` in `units/g_ai.c` passes over the victim's own group (`G_BotCaptainOf`).
- `botCaptain_t` in `ai/bot_state.h` holds the enemy (`foe`), where he was last (`foe_at`), when the group struck last
  (`blow`), when the captain took him or turned home (`turned`), whether its script sent it away from the fight
  (`apart`), whether it has turned home since (`homeward`) and whether its side is the weaker one (`weak`). A running
  AI's captain is [saved](save-load.md) with them.
- `CaptainInCombat(false)` answers for the fight of [the defence captain](player-ai-home-army.md#when-it-lets-go).

Tests: `t_captain_combat.c`, `t_captain_goal_cleared.c`, `t_captain_losses.c`, `t_captain_odds.c`, `t_captain_retreat.c`,
`t_captain_step.c`, `t_captain_target_loss.c`, `wc3_group_attack_spread.a_group_on_aimove_stands_in_the_same_grid` and
`wc3_bot_save.a_captain_fights_on_after_a_load`.

## Left open

- A member that a flyer hits at home runs 549 from it in 1.29.2 with `move` (`ai-captain-creeps.j`, scene 7: a Footman
  and a Gryphon Rider). Ours goes 300 with `attack`.
- A member left a paused enemy at once for one that can fight. Ours stays at the first until he is dead.
- 1.29.2's attack captain counts its looks without a blow only while its enemy can move and is over 800 from it, and only
  for units that fight hand to hand (0xacd941). A building or an enemy in reach that nobody can get at therefore holds it
  for good, in the code. Ours lets him go after 5.5 s without a blow wherever he is, and takes him again.
