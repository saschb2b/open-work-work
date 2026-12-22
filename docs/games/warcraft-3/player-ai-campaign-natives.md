# Player AI: the common.ai natives beyond the melee set

`Scripts\common.ai` of 1.29.2 declares 123 natives. The four melee scripts reach 72 of them
([the melee inventory](player-ai.md#ai-native-inventory-for-retail-melee-scripts)); campaign scripts reach more.
A native that is declared but not registered in `games/warcraft-3/game/api/api_module.c` raises a JASS runtime error
when it is called (`unimplemented native: <name>`), and `G_BotRunFrame` then stops that computer player's whole AI:
its base no longer produces, defends or attacks. So every native a shipped script can reach must be registered.

## Finding what is declared, registered and reachable

`War3.mpq` and `War3x.mpq` of 1.29.2 hold the same `common.ai`, byte for byte. `mpqtool -data` prints a file once per
archive that has it, so read one archive:

```sh
build/bin/mpqtool -mpq "$WC3DATA/War3x.mpq" ls Scripts            # 212 .ai scripts
build/bin/mpqtool -mpq "$WC3DATA/War3x.mpq" cat 'Scripts\common.ai' > common.ai
grep '^native' common.ai | awk '{print $2}' | LC_ALL=C sort -u > declared
grep -o '{ "[A-Za-z0-9_]*"' games/warcraft-3/game/api/api_module.c | cut -d'"' -f2 | LC_ALL=C sort -u > registered
LC_ALL=C comm -23 declared registered                             # declared, not registered
```

A native is reachable when a shipped script calls it, or calls a `common.ai` function that does. Follow the helpers:
`SuicideOnUnitsEx` to `SuicideOnUnits` to `CommonSuicideOnPlayer`, `UnsummonAll`, `AttackMoveXYA`.

## The natives

| Native | Reached from | What it does here |
|---|---|---|
| `SuicidePlayerUnits(player, check_full)` | `h06x06.ai`, `h06x07.ai`, `h06x08.ai` (HumanX06, "Lord of Outland") through `SuicideOnUnitsEx` | `SuicidePlayer` without the buildings |
| `AttackMoveXY(x, y)` | `u08x02.ai` (UndeadX08), directly | The attack captain's group attack-moves to the point |
| `GetBuilding(player)` | `n07_rainbow.ai` (NightElf07) through `UnsummonAll` | A building of that player that is not being unsummoned |
| `Unsummon(unit)` | `n07_rainbow.ai` through `UnsummonAll` | One of the AI's Acolytes unsummons the building |
| `CreepsOnMap()` | `demo.ai` | Whether a creep is left on the map |
| `DebugS`, `DebugFI`, `DebugUnitID`, `DoAiScriptDebug` | no shipped script | Nothing; `DoAiScriptDebug` answers false |

Two declared natives stay unregistered because no shipped script reaches them and the declaration alone does not say
what they do:

- `LoadZepWave(x, y)`. `AttackMoveXYA` calls it when `zep_next_wave` is set, and only `SetZepNextWave` sets that;
  no shipped script calls `SetZepNextWave`. It presumably loads the wave into the player's Zeppelins before the
  attack-move, which needs transport orders the AI does not issue yet.
- `GetEnemyPower()`. Declared as returning an integer and called nowhere, not even in `common.ai`.

A custom AI script that calls either is stopped with the runtime error naming it.

### SuicidePlayerUnits

`CommonSuicideOnPlayer(standard, bldgs, seconds, p, x, y)` picks the native: `SuicidePlayer` when `bldgs` is true
(`SuicideOnPlayer`), `SuicidePlayerUnits` when it is false (`SuicideOnUnits`), with the same
`check_full = sleep_seconds >= -60`. Both are one launch in `g_bot.c` (`G_BotSuicideWave`): the units-only wave leaves
buildings out of the targets its captain goes for. When the target player has no visible unit left,
the group attack-moves to the staged point, as `SuicidePlayer`'s does when nothing is visible. The roster rules are
`SuicidePlayer`'s: false while the captain is empty, or short with `check_full`. A retreating group turns round
([measured](player-ai-captain-walk.md#what-its-natives-change)).

### AttackMoveXY

`u08x02.ai` calls `AttackMoveXY(town_x[slot]+dx, town_y[slot]+dy)`, sleeps five seconds, then waits in
`SleepUntilAtGoal` and `SleepInCombat`. The native therefore has to set the captain's goal, which `CaptainAtGoal`
measures against. It is `CaptainAttack` with the integer arguments `common.ai` declares, and like `AttackMoveKill`
it calls a retreating captain back. One without a living member goes alone.

`common.ai` also reaches it through `AttackMoveXYA` (`SuicideOnPoint`, `ExpansionAttack`), which no shipped script
calls.

### GetBuilding and Unsummon

`UnsummonAll` is the whole evidence:

```
loop
    set bldg = GetBuilding(ai_player)
    exitwhen bldg==null
    call Unsummon(bldg)
    call Sleep(2)
endloop
```

`n07_rainbow.ai` runs it once its base is to be taken down, after waiting for a finished Acolyte. `Unsummon` casts
Unsummon Building (`Auns`) through the ordinary spell path (`S_CastUnitTargetSpell`), so the Acolyte walks up, the
building drains at the ability's rate and the refund is paid as for a player's order. The demolition runs on after
the Acolyte leaves, so one Acolyte can start building after building.

`BZ_COMPAT_GUESS`, kept in the two natives in `api_ai.h`:

- `GetBuilding` answers the first living building that is not yet being unsummoned, so the loop moves on to the
  next one and ends when all of them are coming down. A building still under construction cannot be unsummoned; it
  is answered only when no finished one is left, so the loop waits for it instead of ending while it stands.
- `Unsummon` sends the nearest of the player's units that has `Auns` and is not already walking to a building. If
  one is already walking to this building, the call changes nothing, so the two-second repeat does not restart its
  approach.

### CreepsOnMap

`demo.ai` asks it before sending its Paladin assault at a creep camp and goes home when it answers false. It uses
the predicate `GetCreepCamp` builds camps from (`G_BotCreepCandidate`: a living neutral-hostile unit that is not a
building), so it is true exactly while `GetCreepCamp` could still find something.

### The debug natives

`DebugS`, `DebugFI`, `DebugUnitID` and `DoAiScriptDebug` are Blizzard's own AI debugging. No shipped script calls
them and a retail build shows nothing for them, so they do nothing here and `DoAiScriptDebug` answers false. The
script-visible diagnostics are the `DisplayText` family ([player AI](player-ai.md)).

## Checking against the missions

A fast-forward run of the mission with your own data reaches the first two natives without anyone playing, and a
stopped AI names itself in the log:

```sh
build/bin/openwarcraft3 -data "$WC3DATA" -tft -com_fast_forward +vid_hidden 1 \
    +map 'Maps\FrozenThrone\Campaign\HumanX06.w3x' +com_frame_limit 4000 2>&1 | grep 'WC3 AI'
```

Without `SuicidePlayerUnits` that run ends player 5 with
`WC3 AI: player 5 script Scripts\h06x06.ai stopped: unimplemented native: SuicidePlayerUnits` right after
`exit form group -- ready`; with it the script goes on to `waiting for attack wave to enter combat` and schedules
its next wave. `UndeadX08.w3x` with `+com_frame_limit 9000` does the same for player 1's `u08x02.ai`: the line
after `attack_move( 0, 0 )` was `stopped: unimplemented native: AttackMoveXY`. `h06x07.ai` and `h06x08.ai` wait
for a signal from the map's triggers and `n07_rainbow.ai` for its base to be given up, so those need the mission
played.

## Tests

`games/warcraft-3/game/tests/t_ai_missing_natives.c` (`tools/oww.py test wc3-engine 'wc3_ai_natives.*'`) runs each
native from a player-bound AI script and checks the script is still running afterwards. The fixture's `common.ai`
does not declare natives the tests call; a call resolves by name against the registered table either way. Its
unregistered `MissingAIAction` is how a test script fails: reaching it stops the script as an unregistered native
stops a retail one.
