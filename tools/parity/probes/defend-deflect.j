//===========================================================================
// PROBE: Defend against arrows, hit by hit. Player 1 Archers with acquisition range 0 attack player-0 Footmen
// from 1 s, all with 5000 life: six pairs with Defend on (ordered at 0.5 s, Rhde researched) and one plain pair. Each
// EVENT_UNIT_DAMAGED on a Footman or an Archer logs the victim, the event's damage and the source (a deflected arrow that
// returns hits its Archer). Stops the Archers at 30 s.
// `python3 tools/oww.py parity tools/parity/probes/defend-deflect.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer dd_tick = 0
//     unit array dd_v
//     unit array dd_a
// endglobals
//===========================================================================
function DD_P takes string s returns nothing
    call Preload("PROBE " + s + " t=" + I2S(dd_tick))
endfunction

function DD_Pair takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= 7
        if u == dd_v[i] or u == dd_a[i] then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function DD_Who takes unit u returns string
    if GetUnitTypeId(u) == 'hfoo' then
        return "foot" + I2S(DD_Pair(u))
    endif
    return "arch" + I2S(DD_Pair(u))
endfunction

function DD_Damaged takes nothing returns nothing
    call DD_P("hit " + DD_Who(GetTriggerUnit()) + " dmg=" + R2SW(GetEventDamage(), 1, 2) + " src=" + DD_Who(GetEventDamageSource()))
endfunction

function DD_Tick takes nothing returns nothing
    local integer i = 0
    set dd_tick = dd_tick + 1
    loop
        exitwhen i >= 7
        if dd_tick == 5 and i < 6 then
            call DD_P("defend order=" + I2S(i) + " ok=" + I2S(IntegerTertiaryOp(IssueImmediateOrder(dd_v[i], "defend"), 1, 0)))
        elseif dd_tick == 10 then
            call IssueTargetOrder(dd_a[i], "attack", dd_v[i])
        elseif dd_tick == 300 then
            call IssueImmediateOrder(dd_a[i], "stop")
            call DD_P("end pair=" + I2S(i) + " life=" + R2SW(GetWidgetLife(dd_v[i]), 1, 2))
        endif
        set i = i + 1
    endloop
    if dd_tick == 320 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("defend-deflect.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function DD_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function DD_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    loop
        exitwhen i >= 7
        set dd_v[i] = CreateUnit(Player(0), 'hfoo', -2400.0 + I2R(i) * 800.0, 0.0, 90.0)
        call SetUnitAcquireRange(dd_v[i], 0.0)
        call BlzSetUnitMaxHP(dd_v[i], 5000)
        call SetWidgetLife(dd_v[i], 5000.0)
        set dd_a[i] = CreateUnit(Player(1), 'earc', -2400.0 + I2R(i) * 800.0, 400.0, 270.0)
        call SetUnitAcquireRange(dd_a[i], 0.0)
        call BlzSetUnitMaxHP(dd_a[i], 5000)
        call SetWidgetLife(dd_a[i], 5000.0)
        call TriggerRegisterUnitEvent(t, dd_v[i], EVENT_UNIT_DAMAGED)
        call TriggerRegisterUnitEvent(t, dd_a[i], EVENT_UNIT_DAMAGED)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function DD_Damaged)
    set t = null
    call TimerStart(CreateTimer(), 0.1, true, function DD_Tick)
endfunction
