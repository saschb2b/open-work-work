# A computer's units walk to its town

What 1.29.2 does with a computer player's new unit, measured for #1006 and #1008, and how much of it Open Work Work
does. The engine issues the guard orders, sends the unit walking home and gathers it there with `AImove`
([In the engine](#in-the-engine)); the walk back after an order is still missing.

## Measured in 1.29.2

Plunder Isle with Player 2 a Human computer running the melee AI unless said otherwise. Points are relative to its
start location S, where its Town Hall stands; its Gold Mine is at (512, 576). The probes are `order-ends-computer.j`
to `-4.j` and the `p8` set (`walk-noai`, `walk-ai`, `take`, `back`, `guard`, `train`, `startb`) in the AI-heal probe
folder of the AI workers' notes, with their logs.

### Coming into play

- **Every unit and building of a computer player issues `stop` (851972) and the nameless 851974** as it comes into
  play, after its default autocast order (`healon` for a Priest): inside `CreateUnit`, when its training ends (a
  Footman from a Barracks), when its construction ends (a Farm, an Altar of Kings), with or without an AI script
  (`walk-noai`). A creep does the same ([autocast](autocast.md)); a user's unit issues nothing.
- **With its AI running, a unit then issues `move` (851986) and walks home**, still inside `CreateUnit` or at the end
  of its training. The move is a target-order event whose target is a widget that is no unit, no item and no
  destructable (`GetOrderTargetUnit` null, `GetOrderPointX` 0) standing at the home.
- **The home is the middle of the main hall and its town's Gold Mine**: (256, 288) here, and (-320, -224) with the
  two start locations swapped and the mine at (-640, -448) (`startb`). No melee script calls `SetCaptainHome`.
- **Which units walk**: Footman, Knight, Rifleman, Priest, Sorceress, Paladin, Gryphon Rider, Siege Engine, Flying
  Machine, Water Elemental, a Grunt and a Sheep given to the Human computer. Not a Peasant or Militia: the AI sends them to harvest instead (a new Peasant issues
  851974, `harvest`, `stop`, 851974, `harvest` on the mine). Not artillery: a Mortar Team, Catapult, Meat Wagon or
  Glaive Thrower issues `stop` and 851974 and stays. The Siege Engine (instant weapon, siege attack) walks, so the
  weapon type decides (`artillery` or `aline` in `weapTp1`), not the attack type. Units made before the AI started
  (`MeleeStartingAI`) never walk and are never gathered, and four Footmen made while the AI was answering the death
  of two of its units walked nowhere (`back` s8 to s11).
- **The walk ends at the home or short of it**: 149 short, and twice at (-177, 352), probably where the town's buildings
  block it. On the way the unit casts nothing of its own: a Priest passed its mate at 40% life and healed it never
  (#1008); a script's `stop` right after `CreateUnit` kept it in place and it healed at 0.023 s and every 1.53 s.

### Guard positions

The walk is the AI's guard position: the natives that remove it end the walk.

- **`RemoveGuardPosition` right after `CreateUnit`** issues `stop`; the unit stays and is never gathered, near or far
  from home (`guard` s1, s3). The same during the walk, at 1.5 s, stops it too, and a later script move does not end
  in a walk back (s4).
- **`RecycleGuardPosition` right after `CreateUnit`** issues `stop`, `undefend`, `stop`, 851974 and `move`: the walk
  starts again (s2).
- **`RemoveAllGuardPositions(Player 2)`** before `CreateUnit` changes nothing: the unit walks and is gathered (s11).

### Gathering at the home

- **The AI gathers its units near the home with `AImove` (851988)**, a point order to the home, on its tick at whole
  game seconds + 0.008 s: a unit made at 0.5 s got it at 1.008 s. It takes a unit once it is within one distance of
  the home: a Footman stopped 852 or 855 away got it, one 858, 861 or more away did not (`range`); a trained Footman
  walking in got it at 25.008 s, 731 away. Each unit gets it once. On arrival the unit issues 851974 twice.
- **It takes** Sorceress, Rifleman, Knight, Gryphon Rider, Mortar Team, Water Elemental, Militia, Grunt, Paladin,
  Priest, even a Sheep; never a Peasant. A script's `stop` or `move` at creation does not keep a unit out: `AImove`
  at 0.008 s overrides the script's move.
- **A paused unit of the computer that is on its walk holds the gathering back**: while one is paused no unit gets
  `AImove` (`take` s22, `back` s14, `guard` s9). A paused unit whose guard position was removed does not (s10).

### When an order ends

- **When an order of a computer's unit ends** away from home, the unit may issue 851974 and `move` and walk back
  (#1006), ending about 50 short of the move's target. A Paladin did after a script's move ordered at 0.5 s or 1.2 s
  and after its own idle Holy Light, once the cast animation ended 2.27 s after the order, but not after a Holy Light
  a script ordered at 0.5 s. A Footman did after a stop at 1.5 s or a hold at 1.5 s followed by a move at 2.0 s, after
  a move ordered at 1.2 s or 4 s, but not after a move at 0.906 s or 1.102 s, not after a stop at 0.2, 0.5 or 1.0 s
  followed by a move, and never once `RemoveGuardPosition` had run.
- **Idle Holy Light**: a Paladin stopped by a script at 1 s lit its wounded mate at 3.008 s, on the
  [3 s beat](ai-spell-casting.md#when-a-unit-gets-its-turn), with or without `holdposition` at 1.2 s.

## In the engine

`G_BotUnitReady` (`g_bot.c`) is where a unit reaches the bot: from `unit_create` (CreateUnit), from the end of training
(`ai_train_build`) and from `G_CompleteConstruction`. It calls `G_BotSendHome` (`g_bot_home.c`):

- a unit or building of a player whose `jass.controller` is `MAP_CONTROL_COMPUTER` issues `stop` and 851974 through
  `G_PublishGuardOrders` (`g_monster.c`), the creeps' call;
- while the player's AI script runs and its defence captain has a home, a unit that is no structure and no worker
  (`G_UnitIsWorker`, the Peon classification) joins `bot_t.homing`;
- of those, one that does not harvest gold (`S_HarvestGathers`) and has no `artillery` or `aline` first weapon
  publishes a target order `move` on a shared waypoint at the home and walks there (`order_move`, as the captains'
  other moves do: the script path refuses a `move` on a widget that is no unit).

`G_BotGatherHome`, from `G_BotRunFrame`, drops dead units from `homing`, publishes 851974 twice for a gathered unit
whose `AImove` has ended (`G_GetCurrentOrderId` 0), and on the frame that starts each game second (`level.time % 1000
< FRAMETIME`) gives every unit not yet gathered and nearer the home than `BOT_GATHER_RANGE` (856) a published point
order `AImove` and a move there, unless one of them is paused. A gathered unit ordered elsewhere is done with.

`G_BotStart` gives both captains the default home (`G_BotTownHome`: the middle of the first town's hall and its mine)
and marks it `home_valid`, as `SetCaptainHome` does; without a hall and mine the AI has no home and nothing walks.
`G_BotRemoveGuardPosition` stops a unit on its way home and drops it from `homing` (`G_BotRemoveHome`). The bot's
state is not saved.

Tests: `t_computer_unit_walk.c` (no AI, AI walk, worker and artillery, `RemoveGuardPosition`, trained, built) and
`t_computer_unit_gather.c` (range and the second tick, arrival, a worker, a paused unit with and without its guard
position).

## Not settled

- `RecycleGuardPosition` restarting the walk (its `stop`, `undefend`, `stop`, 851974, `move`) is not in the bot. What a
  gathered unit does when a script orders it elsewhere, and whether an arrived one is ever gathered again, is
  unmeasured: the engine gathers each unit once.
- Which orders end in the walk back (#1006): the samples above do not split by order kind or by time alone; the next
  probe should log `GetUnitCurrentOrder` every 0.1 s around the end of each order and the AI tick.
- Which captain's home the walk reads (both are the same in melee), whether the home follows a lost or rebuilt main
  hall, and what a Wisp, Acolyte or Peon does (only Human units were measured).
