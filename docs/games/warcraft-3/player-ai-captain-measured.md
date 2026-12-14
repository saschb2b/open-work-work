# Attack captain and allied defence, measured

What 1.29.2's engine does with a computer's attack captain and with `SetDefendPlayer`, measured on 2026-12-14 (#584).
The engine side lives in `games/warcraft-3/game/g_bot.c`; the script side is in [Player AI](player-ai.md#captain-group-flee-lifecycle).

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

1.29.2 orders every member of the attack captain to move to its home at once, without a script call, when the hit
points of the enemies near it reach about 1.5 times its own. That happens on contact, at or before the first hit, or
mid-fight once losses tip the sums. There is no persistence delay.

| Foes | 1.29.2 | Own / enemy hit points then |
|---|---|---|
| 1, 3, 4, 5 | no retreat on contact | 1680 / 420 to 2100 |
| 5 | retreat at 32.3 s, mid-fight | 831 / 1374 |
| 4 | retreat at 48.6 s, mid-fight | about 430 / 646 |
| 6 | retreat at 7.79 s, 0.03 s after the first hit | 1680 / 2520 |
| 8, 12, 16 | retreat at 8.2 to 8.3 s, at the first hit | 1680 / 3360 to 6720 |

When the enemy chases, the group turns and attack-moves at it, then retreats again every 2 to 3 s while the ratio
holds. Ours never retreated in any of the eight scenes (#1621).

## Home after a cleared goal

When the last enemy at the goal dies, 1.29.2 orders every member to move to the attack captain's home in the same frame
(after 1, 3 and 4 foes alike), although the script never calls `CaptainGoHome`. While enemies remain, each kill
re-issues an attack-move (851983) at the remaining enemies. Ours leaves the group at the goal (#1622).

## Order events

A trigger on `EVENT_PLAYER_UNIT_ISSUED_*_ORDER` sees each captain order in 1.29.2:

- the 851974 before each order;
- `move` to gather;
- `AImove` (851988) to the `CaptainAttack` goal;
- `attack` (851983) at the enemy;
- `move` home.

Ours fires none of them for captain orders, and its captain units read `move` (851986) as their current order (#1623).

## Allied defence

| Scene | Ally first hit | 1.29.2 responds | 1.29.2 first hits the attackers |
|---|---|---|---|
| Farm 400 from the Footmen | 2.84 s | 3.0 s, attack-move at the attackers | 9.8 s |
| Farm 1400 away | 2.63 s | 4.0 s, `AImove` toward them | 19.5 s |
| the Player 1 Footman | 3.40 s | 2.0 s | 4.9 s |

The computer's idle Footmen go to the attacked ally's Farm or unit, not to the ally's start location, and keep
attack-moving after each kill. Ours walks them to their guard point and never helps (#1627).
