//===========================================================================
// PROBE (issue #685): where a Peasant ordered into the walled pit on (4)LostTemple stops. The pit (x -2864 .. -2192,
// y 784 .. 1456) is walkable but closed by cliffs; its ground outside nearest the point (-2384, 1232) is (-2592, 1456)
// on the far side, a walk of 3300 to 4100 round the west. Four 24 s scenes, one Peasant of player 0 each, removed at
// the scene's end:
//     q1  from the east (-1500, 1232) to (-2384, 1232)
//     q2  from the north-east (-2000, 1900) to (-2384, 1232)
//     q3  from the south-east (-1600, 700) to (-2384, 1232)
//     q4  from the east (-1500, 1232) to (-2700, 900), the pit's south-west end; its nearest ground is (-2704, 624)
// Each logs position rounded to 8, order and life every second from the order on. Results:
// docs/games/warcraft-3/move-unreachable-goal.md, "The walled pit".
//
// globals
//     unit probe_unit = null
//     integer probe_scene = 0
//     integer probe_tick = 0
//     real array probe_sx
//     real array probe_sy
//     real array probe_gx
//     real array probe_gy
// endglobals
//===========================================================================
function Probe_Round takes real v returns string
    if v < 0.0 then
        return I2S(-R2I((-v) / 8.0 + 0.5) * 8)
    endif
    return I2S(R2I(v / 8.0 + 0.5) * 8)
endfunction

function Probe_Log takes nothing returns nothing
    call Preload("PROBE q" + I2S(probe_scene + 1) + " t=" + I2S(probe_tick) + " " + Probe_Round(GetUnitX(probe_unit)) + " " + Probe_Round(GetUnitY(probe_unit)) + " " + I2S(GetUnitCurrentOrder(probe_unit)) + " " + R2S(GetWidgetLife(probe_unit)))
endfunction

function Probe_Next takes nothing returns nothing
    if probe_unit != null then
        call RemoveUnit(probe_unit)
        set probe_unit = null
        set probe_scene = probe_scene + 1
    endif
    if probe_scene >= 4 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("move-into-pit.txt")
        return
    endif
    set probe_tick = 0
    set probe_unit = CreateUnit(Player(0), 'hpea', probe_sx[probe_scene], probe_sy[probe_scene], 0.0)
    call IssuePointOrder(probe_unit, "move", probe_gx[probe_scene], probe_gy[probe_scene])
    call Probe_Log()
endfunction

function Probe_Tick takes nothing returns nothing
    if probe_unit == null then
        return
    endif
    set probe_tick = probe_tick + 1
    call Probe_Log()
    if probe_tick >= 24 then
        call Probe_Next()
    endif
endfunction

function Probe_Clear takes nothing returns nothing
    if not IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function Probe_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    set probe_sx[0] = -1500.0
    set probe_sy[0] = 1232.0
    set probe_sx[1] = -2000.0
    set probe_sy[1] = 1900.0
    set probe_sx[2] = -1600.0
    set probe_sy[2] = 700.0
    set probe_sx[3] = -1500.0
    set probe_sy[3] = 1232.0
    loop
        exitwhen i >= 4
        set probe_gx[i] = -2384.0
        set probe_gy[i] = 1232.0
        set i = i + 1
    endloop
    set probe_gx[3] = -2700.0
    set probe_gy[3] = 900.0
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
    call TimerStart(CreateTimer(), 3.0, false, function Probe_Next)
endfunction
