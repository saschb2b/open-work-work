//===========================================================================
// PROBE (issue #769): what becomes of a Gold Mine while a Tree of Life entangles it, and what group enums round it
// list. A Gold Mine (ngol, 12500 gold) is made at (0, 0) and its handle kept; at 1 s a Tree of Life 450 south is
// ordered "entangleinstant" on it, at 5 s the Tree is killed. A neutral Footman at (300, 0) is hidden with
// ShowUnit(false) from the start, to tell hiding from entangling. Rows at 0.5, 2, 4, 6 and 8 s:
//   "PR kept t=.. id=<handle> type=<int> hidden=0|1 alive=0|1 life=.. gold=.. x=.. y=.."  the kept handle
//   "PR enum t=.. range=<n> <handle>:<type> ..."   GroupEnumUnitsInRange(0, 0, 900, null)
//   "PR enum t=.. rect=<n> ..."                     GroupEnumUnitsInRect over the map, neutral passive owner only
//   "PR enum t=.. player=<n> ..."                   GroupEnumUnitsOfPlayer(Player(PLAYER_NEUTRAL_PASSIVE), null)
// Types are rawcode integers ('ngol' = 1852272492, 'egol' = 1701277548, 'hfoo' = 1751543663). At 9 s the probe
// writes entangled-mine.txt.
// Pack it into a flat map maptool -newmap made; the result is in docs/games/warcraft-3/jass-groups.md, the commands
// in docs/retail-measurement.md.
//===========================================================================
globals
    timer clock = null
    unit mine = null
    unit tree = null
    string list = ""
endglobals

function Now takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 1, 2)
endfunction

function Add takes nothing returns nothing
    set list = list + " " + I2S(GetHandleId(GetEnumUnit())) + ":" + I2S(GetUnitTypeId(GetEnumUnit()))
endfunction

function Neutral takes nothing returns boolean
    return GetOwningPlayer(GetFilterUnit()) == Player(PLAYER_NEUTRAL_PASSIVE)
endfunction

function Enum takes group g, string what returns nothing
    set list = ""
    call ForGroup(g, function Add)
    call Preload("PR enum t=" + Now() + " " + what + "=" + I2S(CountUnitsInGroup(g)) + list)
    call GroupClear(g)
endfunction

function Read takes nothing returns nothing
    local group g = CreateGroup()
    local string s = "PR kept t=" + Now() + " id=" + I2S(GetHandleId(mine)) + " type=" + I2S(GetUnitTypeId(mine))
    set s = s + " hidden=" + I2S(IntegerTertiaryOp(IsUnitHidden(mine), 1, 0))
    set s = s + " alive=" + I2S(IntegerTertiaryOp(IsUnitType(mine, UNIT_TYPE_DEAD), 0, 1)) + " life=" + R2S(GetWidgetLife(mine))
    set s = s + " gold=" + I2S(GetResourceAmount(mine)) + " x=" + R2S(GetUnitX(mine)) + " y=" + R2S(GetUnitY(mine))
    call Preload(s)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 900.0, null)
    call Enum(g, "range")
    call GroupEnumUnitsInRect(g, GetWorldBounds(), Filter(function Neutral))
    call Enum(g, "rect")
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), null)
    call Enum(g, "player")
    call DestroyGroup(g)
endfunction

function Entangle takes nothing returns nothing
    local boolean ok = false
    set tree = CreateUnit(Player(0), 'etol', 0.0, -450.0, 90.0)
    set ok = IssueTargetOrder(tree, "entangleinstant", mine)
    call Preload("PR order t=" + Now() + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)))
endfunction

function Kill takes nothing returns nothing
    call KillUnit(tree)
    call Preload("PR killed t=" + Now())
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("entangled-mine.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
    set mine = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', 0.0, 0.0, 270.0)
    call SetResourceAmount(mine, 12500)
    call ShowUnit(CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', 300.0, 0.0, 270.0), false)
    call TimerStart(CreateTimer(), 0.5, false, function Read)
    call TimerStart(CreateTimer(), 1.0, false, function Entangle)
    call TimerStart(CreateTimer(), 2.0, false, function Read)
    call TimerStart(CreateTimer(), 4.0, false, function Read)
    call TimerStart(CreateTimer(), 5.0, false, function Kill)
    call TimerStart(CreateTimer(), 6.0, false, function Read)
    call TimerStart(CreateTimer(), 8.0, false, function Read)
    call TimerStart(CreateTimer(), 9.0, false, function Done)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, -1500.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
