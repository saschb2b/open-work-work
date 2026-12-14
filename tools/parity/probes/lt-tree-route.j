//===========================================================================
// PROBE (issue #1149): the way a Peasant takes round the LTlt at (2112, -6976) on (4)LostTemple (4 by 4 cells, x 2048
// to 2176, y -7040 to -6912) to the shore point (2340, -7312), from eight starts north-west of it. The camp is
// removed and the clock held at noon. One Peasant of player 0 per 7 s scene, removed at its end; position every
// 0.2 s from the order on:
//     PROBE r<scene> t=<tick> <x> <y>
// Results: docs/games/warcraft-3/move-unreachable-goal.md, "The route round the tree".
//
// globals
//     unit probe_unit = null
//     integer probe_scene = 0
//     integer probe_tick = 0
//     real array probe_sx
//     real array probe_sy
// endglobals
//===========================================================================
function Probe_Log takes nothing returns nothing
    call Preload("PROBE r" + I2S(probe_scene) + " t=" + I2S(probe_tick) + " " + I2S(R2I(GetUnitX(probe_unit))) + " " + I2S(R2I(GetUnitY(probe_unit))))
endfunction

function Probe_Next takes nothing returns nothing
    if probe_unit != null then
        call RemoveUnit(probe_unit)
        set probe_unit = null
        set probe_scene = probe_scene + 1
    endif
    if probe_scene >= 8 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("lt-tree-route.txt")
        return
    endif
    set probe_tick = 0
    set probe_unit = CreateUnit(Player(0), 'hpea', probe_sx[probe_scene], probe_sy[probe_scene], 0.0)
    call IssuePointOrder(probe_unit, "move", 2340.0, -7312.0)
    call Probe_Log()
endfunction

function Probe_Tick takes nothing returns nothing
    if probe_unit == null then
        return
    endif
    set probe_tick = probe_tick + 1
    call Probe_Log()
    if probe_tick >= 35 then
        call Probe_Next()
    endif
endfunction

function Probe_Clear takes nothing returns nothing
    if not IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function Probe_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    set probe_sx[0] = 1600.0
    set probe_sy[0] = -6400.0
    set probe_sx[1] = 1500.0
    set probe_sy[1] = -6400.0
    set probe_sx[2] = 1700.0
    set probe_sy[2] = -6400.0
    set probe_sx[3] = 1800.0
    set probe_sy[3] = -6400.0
    set probe_sx[4] = 1600.0
    set probe_sy[4] = -6600.0
    set probe_sx[5] = 1600.0
    set probe_sy[5] = -6800.0
    set probe_sx[6] = 1900.0
    set probe_sy[6] = -6600.0
    set probe_sx[7] = 1400.0
    set probe_sy[7] = -6600.0
    call TimerStart(CreateTimer(), 0.2, true, function Probe_Tick)
    call TimerStart(CreateTimer(), 2.0, false, function Probe_Next)
endfunction
