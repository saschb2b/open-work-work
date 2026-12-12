# Trigger Editor: the functions nested out of GUI triggers

World Editor 1.29.2 writes a GUI trigger into `war3map.j` as more than its `Trig_<name>_Conditions` and
`Trig_<name>_Actions`: every filter, operand, code parameter, enum block and condition block gets a function of its
own, named by where it stands in the trigger. `w3_jassgen_nest.c` writes them as World Editor does, so a map whose
triggers use them gets its script written again when its triggers change instead of keeping the old one. The rest of
the trigger's section (its header, `InitTrig_<name>`) is [the Trigger Editor's](triggers.md); what the parameters
are is [the GUI functions page](trigger-functions.md).

## Names

A nested function is `Trig_<name>_<path>` with a suffix for a block's own function:

| Step of the path | Written | Counts |
|---|---|---|
| A function of the trigger | `Func` and three digits | from 1 over the trigger's whole list, events and conditions included |
| A function in a block's list | `Func` and three digits | from 1 over the block's lists together, all three of an if; a disabled one keeps its number |
| A parameter | three digits | from 1 over the function's parameters, one level per call nested in a parameter |
| A block's body | `A` | ForForceMultiple, ForGroupMultiple, EnumDestructablesInRectAllMultiple, EnumDestructablesInCircleBJMultiple, EnumItemsInRectBJMultiple |
| A block's conditions | `C` | IfThenElseMultiple, AndMultiple, OrMultiple |

`Trig_Round_Start_Func004Func002001` is the first parameter's function of the second function in the fourth
function's list.

## Forms

| Function | Statement or expression | Its nested function |
|---|---|---|
| A call's `boolexpr` (GetPlayersMatching, GetUnitsInRectMatching, ...) | `Condition(function <path>)` | `return <condition>` |
| GetBooleanAnd, GetBooleanOr (`boolcall`) | `GetBooleanAnd( <path>001(), <path>002() )` | one per operand, `return <condition>` |
| A `code` parameter (ForForce, ForGroup, EnumDestructablesInRectAll, ...) | `function <path>` | the action, as a statement |
| The enum blocks | `call <_ScriptName>( <args>, function <path>A )` | `<path>A`: the block's actions |
| IfThenElseMultiple | `if ( <path>C() ) then`, list 1, `else` (always written), list 2, `endif` | `<path>C`: its conditions |
| AndMultiple, OrMultiple | `<path>C()` | `<path>C`: `if ( not <c> ) then return false` each, `return true`; an or: `if ( <c> ) then return true`, `return false` |
| IfThenElse | `if ( <path>001() ) then`, the then and else actions in line | `<path>001`: its condition |
| ForLoopA, ForLoopB, ForLoopVar | the loop, the code parameter's action in line | none |
| ForLoopVarMultiple | `set udg_V = lo`, `loop`, `exitwhen udg_V > hi`, the list, `set udg_V = udg_V + 1`, `endloop` | none |
| AddTriggerEvent | `call <Event>( <trigger>, <event's args> )`, as a trigger's own event in `InitTrig` | none |
| OperatorString | `( a + b )` | none |
| Comparisons, OperatorInt, OperatorReal | `( a op b )` | none |

A call is `Name( a, b )` at the top of a statement or a condition, `Name(  )` without parameters, and `Name(a, b)` or
`Name()` as a parameter. `UI\TriggerData.txt` holds the operators between double quotes (`"=="`); the script has
what is between them. A trigger's conditions are `Trig_<name>_Conditions` in the and form.

**Order.** The trigger's conditions' functions and `Trig_<name>_Conditions` stand first, then the actions' functions
and `Trig_<name>_Actions`. Of one function, depth first: for each parameter the functions of its call, then the
parameter's own; then those of each enabled function of its lists, in file order; then its own `A` or `C`.

**A plain function's lists.** The files keep the lists a block had when its function was changed to another (131
functions in four maps of the install: `(10)ExtremeCandyWar2004`'s PolledWait holds a camera pan,
`(10)Skibi'sCastleTD` has 103). World Editor writes no statement of them but does write the functions nested out of
them, at their usual place (`Trig_ARC_25000_Volts_Func006Func001002001003`, a filter under a TriggerSleepAction); so
does the writer.

## Refused

`W3_JassTriggersFit` names the trigger, the function and the reason, and the map keeps its script:

- **WaitForCondition's `boolexpr`**: World Editor's form for it is not known; no map of the install uses it.
- **A filter, operand or code parameter inside an array's index**: its name in World Editor is not known.
- A parameter that is unset, a preset `UI\TriggerData.txt` lacks, a function parameter without its call.

## The trigger's frame

What `w3_jassgen_trig.c` writes around the functions, measured on the same maps:

- **Globals.** `trigger gg_trg_<name> = null` for every trigger but a comment, a disabled one too though nothing
  creates it; only the enabled ones get a section and an `InitTrig_` call.
- **The comment over a section.** One that starts with a line break opens with one `// ` line, however many breaks;
  other empty lines are left out (`(12)WormWar`'s Spawn Powerup, `(8)AzerothGrandPrix`'s Place Functions).

## Measured

`tools/oww.py jassgen` writes each GUI trigger's section from `war3map.wtg` and looks for it in the map's own script
(`GUI N of M`, every GUI trigger written). Over the 187 maps of the 1.29.2 install (German): 2295 of 2332 sections
stand as World Editor wrote them, and 51 of 51 custom-text ones; the whole script is byte-identical in 143 maps (141
before), differs in 44 (34) and is refused for none (12, each for a nested function). A 107-trigger GUI map: 83 of
83 GUI and 16 of 16 custom-text sections, every trigger piece the same.

The 37 sections that differ, all in maps an older World Editor saved:

- **Presets of an older `TriggerData.txt`** (`(4)Monolith`, `(8)AzerothGrandPrix`, `(1)TheDeathSheep`): CinematicFadeBJ's
  masks were `.tga` when they were saved; 1.29.2's data says `.blp`, and so does the writer.
- **Reign of Chaos forms** (`(1)TheDeathSheep`, `(4)WarChasers`): `ForGroup` for ForGroupBJ, `call CommentString( "..." )`
  for a comment.

The whole scripts made at last that still differ (10), each first outside the nested functions:

- **The `gg_unit_` globals a GUI trigger names** (5 maps and the 107-trigger one: `unit gg_unit_hfoo_0012 = null`,
  and `set gg_unit_... = CreateUnit(...)` for it in Unit Creation): the whole script from the trigger files declares
  only the triggers' globals; a rewrite reads the others from the script (`W3_JassRefs`). **TODO:** World Editor's
  order for them is not established (not the creation numbers';
  [issue 452](https://github.com/saschb2b/open-work-work/issues/452)).
- **The triggers' order** in `InitCustomTriggers` and the globals (`(10)ExtremeCandyWar2005`, `(10)Skibi'sCastleTD`;
  [the Trigger Editor's TODO](triggers.md)); Unit Creation's stored colour (`(4)Monolith`, [the generated
  script's](map-script.md)); the narrower type column of the two Reign of Chaos maps.

## Code and checks

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_jassgen_nest.c` | `jn_forms` (the forms by name, the parameters each reads, whether its lists are written), `W3_JassGuiFuncs` (the nested functions, Conditions, Actions), `W3_JassGuiEvents`, `W3_JassGuiFits` |
| `w3_jassgen_trig.c` | The trigger's frame, `W3_JassPreset`, `W3_JassTriggersFit` |
| `tools/maptool_jassgen.inc` | `-jassgen`'s `GUI N of M`, with `-v` the first differing line of each section |

- `make test-commands`:
  - `test_editor_jassgen_callbacks.c`: a Reign of Chaos trigger (the single forms, AddTriggerEvent, OperatorString)
    and a The Frozen Throne one (every block, a disabled block, a plain function's list) written whole and compared
    with World Editor's text, before and after a round trip through the trigger files, from the test's own trigger
    data (a `_ScriptName` no retail file has); the refusals with their reasons.
  - `test_editor_jassgen_frame.c`: a disabled trigger's global, a comment's none; the header under five comments.
