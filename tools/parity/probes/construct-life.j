// #1762: a new building's life around EVENT_PLAYER_UNIT_CONSTRUCT_START. Players 0-3 on Lost Temple are given a
// Peasant, a Peon, an Acolyte and a Wisp (neutral hostiles removed, fog and black mask off, 5000/5000 each); at 1 s
// each is ordered to build a Farm, a Burrow, a Ziggurat and a Moon Well. Rows: "e t p life max" inside the event,
// "z t p life" from a 0 s timer started there, "s t p life" every 0.05 s for the first second after it. The
// trigger sets the life to 300 for players 1 (SetUnitState) and 3 (SetWidgetLife) and reads it back ("w").
// globals
//     timer probe_clock = null
//     unit array probe_site
//     integer array probe_left
//     unit array probe_wk
//     integer probe_tick = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_L takes unit u returns string
    return R2SW(GetUnitState(u, UNIT_STATE_LIFE), 1, 1)
endfunction

function Probe_Zero takes nothing returns nothing
    local integer p = 0
    loop
        exitwhen p > 3
        if probe_site[p] != null and probe_left[p] == 21 then
            call Preload("PROBE z " + Probe_T() + " p" + I2S(p) + " life=" + Probe_L(probe_site[p]))
            set probe_left[p] = 20
        endif
        set p = p + 1
    endloop
    call DestroyTimer(GetExpiredTimer())
endfunction

function Probe_Ev takes nothing returns nothing
    local unit b = GetConstructingStructure()
    local integer p = GetPlayerId(GetOwningPlayer(b))
    set probe_site[p] = b
    set probe_left[p] = 21
    call Preload("PROBE e " + Probe_T() + " p" + I2S(p) + " " + UnitId2String(GetUnitTypeId(b)) + " life=" + Probe_L(b) + " max=" + I2S(R2I(GetUnitState(b, UNIT_STATE_MAX_LIFE))))
    // #1762 follow-up: the trigger writes the life itself, player 1 by SetUnitState and player 3 by SetWidgetLife.
    if p == 1 then
        call SetUnitState(b, UNIT_STATE_LIFE, 300.0)
    elseif p == 3 then
        call SetWidgetLife(b, 300.0)
    endif
    call Preload("PROBE w " + Probe_T() + " p" + I2S(p) + " life=" + Probe_L(b))
    call TimerStart(CreateTimer(), 0.0, false, function Probe_Zero)
endfunction

function Probe_Tick takes nothing returns nothing
    local integer p = 0
    local real x
    local real y
    set probe_tick = probe_tick + 1
    if probe_tick == 20 then
        loop
            exitwhen p > 3
            set x = GetStartLocationX(p)
            set y = GetStartLocationY(p)
            if p == 0 then
                call IssueBuildOrderById(probe_wk[p], 'hhou', x, y + 700.0)
            elseif p == 1 then
                call IssueBuildOrderById(probe_wk[p], 'otrb', x, y + 700.0)
            elseif p == 2 then
                call IssueBuildOrderById(probe_wk[p], 'uzig', x, y + 700.0)
            else
                call IssueBuildOrderById(probe_wk[p], 'emow', x, y + 700.0)
            endif
            set p = p + 1
        endloop
        return
    endif
    loop
        exitwhen p > 3
        if probe_site[p] != null and probe_left[p] > 0 and probe_left[p] <= 20 then
            call Preload("PROBE s " + Probe_T() + " p" + I2S(p) + " life=" + Probe_L(probe_site[p]))
            set probe_left[p] = probe_left[p] - 1
        endif
        set p = p + 1
    endloop
    if probe_tick == 400 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("construct-life.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    local integer p = 0
    local integer array race
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set race[0] = 'hpea'
    set race[1] = 'opeo'
    set race[2] = 'uaco'
    set race[3] = 'ewsp'
    loop
        exitwhen p > 3
        set probe_wk[p] = CreateUnit(Player(p), race[p], GetStartLocationX(p), GetStartLocationY(p) + 300.0, 270.0)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
        set p = p + 1
    endloop
    call CreateUnit(Player(2), 'unpl', GetStartLocationX(2) + 600.0, GetStartLocationY(2) - 400.0, 270.0)
    call FogMaskEnable(false)
    call FogEnable(false)
    call TriggerAddAction(t, function Probe_Ev)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction
