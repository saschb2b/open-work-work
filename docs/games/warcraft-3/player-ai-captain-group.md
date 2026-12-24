# How A Computer's Attack Captain Keeps Its Group Together

1.29.2's attack captain looks once a second who of its group is near it. When one of them gets lost the whole group comes
to it, and once all are there it goes on with them. Open Work Work sent every member on by itself until
[#3389](https://github.com/saschb2b/open-work-work/issues/3389), so an army that a fight, a crowd or a slow unit had torn
apart met its enemies in pieces. Where the captain itself is, is in [its walk](player-ai-captain-walk.md), whom it fights
in [its fight](player-ai-captain-fight.md). The defence captain keeps
[the units at home](player-ai-home-army.md#gathering) together by the same rules.

## The rules

Read in the code of 1.29.2's `Warcraft III.exe` (image base 0x400000), which the [recordings](#recorded) bear out.
Distances are from the captain to a unit's edge.

| Rule | Where |
|---|---|
| A member is near up to 800 and 25 more for each unit of the group: 875 for three, 1100 for twelve | 0xac9b00 |
| Past 200 more it is lost. It has to be near again before it can get lost once more | 0xacdf80 |
| A unit that joins counts as lost until a look finds it near, wherever it stands | 0xace0f0 |
| A unit that is off the map is lost at once, however near it stood. Recorded with one a script hid. A mine and a transport hide a unit as well, not measured | `ai-captain-released.j` |
| Artillery counts as near wherever it is: Mortar Team, Demolisher, Meat Wagon, Glaive Thrower. A new one has the whole group ordered again at the next look, like any other | 0xad2b70, 0xace0f0 |
| An order for the whole group goes out when all are near. Else everybody whose order is not on the captain already gets it on the captain | 0xaca2b0 |
| That order is the captain's last one: `AImove` for a new captain, on its way out and from the moment it takes an enemy, `move` once it has turned home, at rest there too | 0xad589f, 0xacc38f, 0xacc143, 0xacb1ca |
| Nobody gets an order again that it is on, to a point less than 200 from the new one, and nobody on an `attack` gets another | 0xacc4a0, 0xacc5eb |
| Away from the captain's home a member with nothing to do gets that last order on the captain once, while he rests too | 0xacd6d0, `ai-captain-new-home.j` |

What the look does then:

| A member | Outside a fight | In a fight |
|---|---|---|
| is no longer near | nothing | `AImove` on the captain for it, unless it is after the captain's enemy |
| is lost | the whole group is called to the captain with his last order. When not more than a tenth of the group is away, it alone gets `move` on the captain | `move` on the captain as well |
| is near again | once all are, the whole group gets his last order again | `attack` at the enemy's place |
| dies or is released | nobody waits for it (0xacca20). Its death can [send the others home](player-ai-captain-measured.md#group-retreat) | the same |

While it waits the captain walks on, at (68 + units) / 92 of its slowest member's speed (0xad24b0): 208 for three Footmen
and 235 for twelve instead of 270. In a fight and on the way to its home it goes at full speed all the same. A script that
called `SetMeleeAI` has a captain that also goes to meet its group: in the tick of the call it stands beside the member
nearest to their middle, however far off that is. It does not in a fight, while its town is threatened, or when all of them
fly or may go by ship (0xad1910). `SetCampaignAI`'s stays where it is.

Nobody is given up. One that is walled in holds the others until the captain, which walks on by itself, meets an enemy.

**The run home** from a fight waits for nobody. Everybody gets `move` home for himself, at his own speed and to the same
point, but for summoned units (`BTLF`) and those that a `move` has sent anywhere already (0xaca3f0, 0xad8570). The captain
is there long before them, and `CaptainRetreating` stays true until half of the group, rounded down, is near it (0xace1a0).
A group of three or more that is all there and strong enough stops running at once.

## Recorded

Plunder Isle, a computer with three Footmen whose home is (-500, 250) and whose goal is (-2300, 450) from its start
location. The probes are `ai-captain-stray.j` (11 scenes) and `ai-captain-regroup.j` (12 scenes) with their `.ai` in
`tools/parity/probes/`, each with its command in the header. Distances here are between centres: 906 and 1106 for three.

| Scene | 1.29.2 |
|---|---|
| At rest, one is put 904 or 1054 off | nothing |
| At rest, one is put 1204 or 1354 off | all three get `move` on the captain at the next look and `move` home 2 s later |
| At rest after a fight there, one is put 1500 off (`ai-captain-combat.j`, scene 19) | the same with `AImove`, twice |
| On the way, one is put 1000 behind | nothing, and the call half a second later, when it is 1133 off |
| The same, 1500 behind | `AImove` on the captain for all. He stands beside another member at once and walks on at 208, the two others wait where he was. At the goal he turns home alone, and all get `move` home when he is 861 from the third |
| The same with a campaign's script | he goes on from where he is |
| At rest, two are put 1500 off | `move` on the captain for all, he is beside them 0.1 s later. A second later all get `move` home, the third too, though it is over 1000 off by then: the look goes through them one by one and asks from where the captain stood when it began |
| On the way, one is walled in 1353 off | the call. He goes to the goal and back, the two others stand for 3.5 s, or 7 s with a campaign's script, until he is within 793 of the third |
| Twelve, one is put 1500 behind | it alone gets `move` on the captain, and the others walk on |
| `AddAssault` and `CaptainAttack` in one tick, 304 off | 851974 and `move` on the captain, no `AImove`. He is beside them 0.2 s later, and `AImove` comes at the next look |
| In a fight one is put 980 off with an enemy of its own | `AImove` on the captain, and `attack` at the captain's enemy a second later |
| The same, 1203 off | `AImove` and `move` on the captain in one tick, `attack` once it is 764 off |
| A Mortar Team is put 1500 behind | the others walk on at full speed |
| On the way, a script hides one of four beside the captain (`ai-captain-released.j`) | `AImove` on the captain for the three others in that tick. He stands beside them and walks on slowly |
| The lost one is killed, without `SetGroupsFlee` | nobody gets an order. The others stand until the captain turns home |
| A Paladin of the group is killed and revived | the group has two from his death on, and he gets no order |
| Their last enemy is killed, all have speed 150 | the captain is home 2.9 s later and the retreat ends then, with one of them still 976 off. Once that one is near he goes on to 200 from the home |

## In the engine

- `ai/g_bot_captain_stray.c`: the look each second (`G_BotCaptainKeep`, from `G_BotCaptainWalk`). `botCaptain_t.strays`
  has who is away and who of them is lost, and is [saved](save-load.md).
- `G_BotCaptainMarch` in `ai/g_bot_captain_orders.c`: the captain's last order (`botCaptain_t.homeward` tells which) for
  the whole group, or the call to the captain. `G_BotCaptainJoin` puts the captain beside its group.
- `ai/g_bot_captain_walk.c`: the pace (`captain_set_pace`) and the end of the run home (`captain_half_back`).
- `G_BotCaptainLost` in `ai/g_bot_captain.c` takes the dead and the removed out of their group.

An order on the captain is one on a place where he stood, as with [`AddAssault`'s](player-ai-captain-measured.md#order-events).

Tests: `t_captain_stray.c`, `t_captain_walk.c`, `t_captain_group.c` and
`wc3_bot_save.a_captain_on_its_way_goes_on_after_a_load`.

## Left open

- Those that were called stand where the captain was, in 1.29.2 while he went 546 further. Ours walk on after him once
  they are no longer near, and 1.29.2 was not measured there.
- A member that has no way to the captain gets other orders in 1.29.2 (0xad8900): to the goal, to a member near the middle
  of the group, against the attacker of a threatened town, or into a transport. Ours is called like any other.