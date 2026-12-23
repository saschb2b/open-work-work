// PROBE (#3185): which unit a Chain Lightning or a Healing Wave jumps to next. Ranks 1, at Knights without attacks, one
// case after the other at the same place: rows made forwards and backwards, five close together, units around the
// first, a long row, and for the wave units of unlike life. The spell is ordered at the unit in the row's start.
// Rows: the spell, the case, then each hit in its order: the unit by its number of creation, the seconds after the
// EFFECT, the life it lost or won.
// Run: tools/oww.py parity chain-jumps --ensure --timeout 200 --stock MAP (flat ground at start 0)
//
// globals
//     timer chj_clock = null
//     timer chj_once = null
//     unit chj_caster = null
//     unit array chj_t
//     real array chj_life
//     string chj_row = ""
//     integer chj_kind = 3
//     integer chj_at = 0
//     integer chj_units = 0
//     integer chj_first = 1
//     real chj_effect = 0.0
//     real chj_away = 350.0
// endglobals

function CHJ_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CHJ_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function CHJ_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("chain-jumps.txt")
endfunction

function CHJ_Effect takes nothing returns nothing
    set chj_effect = TimerGetElapsed(chj_clock)
endfunction

function CHJ_Put takes real dx, real dy, real life returns nothing
    set chj_units = chj_units + 1
    if chj_kind == 1 then
        set chj_t[chj_units] = CreateUnit(Player(0), 'hkni', GetStartLocationX(0) - 250.0 + dx, GetStartLocationY(0) - 700.0 + dy, 180.0)
        if life > 0.0 then
            call SetWidgetLife(chj_t[chj_units], life)
        endif
    else
        set chj_t[chj_units] = CreateUnit(Player(1), 'hkni', GetStartLocationX(0) - 250.0 + dx, GetStartLocationY(0) - 700.0 + dy, 180.0)
    endif
    call UnitRemoveAbility(chj_t[chj_units], 'Aatk')
    call SetUnitAcquireRange(chj_t[chj_units], 50.0)
    set chj_life[chj_units] = GetWidgetLife(chj_t[chj_units])
endfunction

function CHJ_Look takes nothing returns nothing
    local integer k = 1
    local real v
    loop
        exitwhen k > chj_units
        set v = GetWidgetLife(chj_t[k])
        if RAbsBJ(v - chj_life[k]) > 5.0 then
            set chj_row = chj_row + " | " + I2S(k) + " " + R2SW(TimerGetElapsed(chj_clock) - chj_effect, 1, 1) + "=" + I2S(R2I(v - chj_life[k]))
        endif
        set chj_life[k] = v
        set k = k + 1
    endloop
endfunction

function CHJ_Order takes nothing returns nothing
    if chj_kind == 1 then
        call IssueTargetOrder(chj_caster, "healingwave", chj_t[chj_first])
    else
        call IssueTargetOrder(chj_caster, "chainlightning", chj_t[chj_first])
    endif
endfunction

function CHJ_Layout takes integer n returns string
    set chj_first = 1
    if n == 1 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(200.0, 0.0, 100.0)
        call CHJ_Put(400.0, 0.0, 100.0)
        return "three at 0 200 400"
    elseif n == 2 then
        call CHJ_Put(400.0, 0.0, 100.0)
        call CHJ_Put(200.0, 0.0, 100.0)
        call CHJ_Put(0.0, 0.0, 100.0)
        set chj_first = 3
        return "three at 400 200 0"
    elseif n == 3 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(400.0, 0.0, 100.0)
        call CHJ_Put(200.0, 0.0, 100.0)
        return "three at 0 400 200"
    elseif n == 4 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(100.0, 0.0, 100.0)
        call CHJ_Put(200.0, 0.0, 100.0)
        call CHJ_Put(300.0, 0.0, 100.0)
        call CHJ_Put(400.0, 0.0, 100.0)
        return "five at 0 100 200 300 400"
    elseif n == 5 then
        call CHJ_Put(400.0, 0.0, 100.0)
        call CHJ_Put(300.0, 0.0, 100.0)
        call CHJ_Put(200.0, 0.0, 100.0)
        call CHJ_Put(100.0, 0.0, 100.0)
        call CHJ_Put(0.0, 0.0, 100.0)
        set chj_first = 5
        return "five at 400 300 200 100 0"
    elseif n == 6 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(0.0, 300.0, 100.0)
        call CHJ_Put(0.0, -200.0, 100.0)
        call CHJ_Put(250.0, 0.0, 100.0)
        call CHJ_Put(-150.0, 0.0, 100.0)
        return "around: 0, north 300, south 200, east 250, west 150"
    elseif n == 7 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(0.0, 150.0, 100.0)
        call CHJ_Put(0.0, -300.0, 100.0)
        return "0, north 150, south 300"
    elseif n == 8 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(240.0, 0.0, 100.0)
        call CHJ_Put(480.0, 0.0, 100.0)
        call CHJ_Put(720.0, 0.0, 100.0)
        call CHJ_Put(960.0, 0.0, 100.0)
        return "five at 0 240 480 720 960"
    elseif n == 9 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(150.0, 0.0, 0.0)
        call CHJ_Put(300.0, 0.0, 300.0)
        call CHJ_Put(0.0, 300.0, 50.0)
        call CHJ_Put(0.0, -250.0, 200.0)
        return "lives 100, full at 150, 300 at 300, 50 at 300 north, 200 at 250 south"
    elseif n == 10 then
        call CHJ_Put(0.0, 0.0, 0.0)
        call CHJ_Put(150.0, 0.0, 0.0)
        call CHJ_Put(300.0, 0.0, 0.0)
        return "all full at 0 150 300"
    elseif n == 11 then
        set chj_away = 650.0
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(450.0, 0.0, 100.0)
        return "two at 0 450, caster 650 away"
    elseif n == 12 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(300.0, 0.0, 100.0)
        call CHJ_Put(560.0, 0.0, 100.0)
        return "three at 0 300 560"
    elseif n == 13 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(450.0, 0.0, 100.0)
        call CHJ_Put(700.0, 0.0, 100.0)
        return "three at 0 450 700"
    elseif n == 14 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(100.0, 0.0, 400.0)
        call CHJ_Put(300.0, 0.0, 100.0)
        return "life 400 at 100, 100 at 300"
    elseif n == 15 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(100.0, 0.0, 100.0)
        call CHJ_Put(300.0, 0.0, 400.0)
        return "life 100 at 100, 400 at 300"
    elseif n == 16 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(0.0, -300.0, 100.0)
        call CHJ_Put(0.0, 150.0, 100.0)
        return "0, south 300, north 150"
    elseif n == 17 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(0.0, 150.0, 100.0)
        call CHJ_Put(0.0, -300.0, 100.0)
        return "0, north 150, south 300 again"
    elseif n == 18 then
        call CHJ_Put(0.0, 0.0, 100.0)
        call CHJ_Put(100.0, 0.0, 100.0)
        call CHJ_Put(200.0, 0.0, 100.0)
        call CHJ_Put(300.0, 0.0, 100.0)
        call CHJ_Put(400.0, 0.0, 100.0)
        return "five at 0 100 200 300 400 again"
    endif
    call CHJ_Put(0.0, 0.0, 100.0)
    call CHJ_Put(200.0, 0.0, 300.0)
    call CHJ_Put(0.0, 200.0, 200.0)
    call CHJ_Put(0.0, -200.0, 500.0)
    call CHJ_Put(-200.0, 0.0, 400.0)
    return "lives 300 200 500 400, each 200 away"
endfunction

function CHJ_Next takes nothing returns nothing
    local integer k = 1
    if chj_at > 0 then
        call Preload(chj_row)
        call RemoveUnit(chj_caster)
    endif
    loop
        exitwhen k > chj_units
        call RemoveUnit(chj_t[k])
        set k = k + 1
    endloop
    set chj_units = 0
    set chj_away = 350.0
    set chj_at = chj_at + 1
    if chj_at > 38 then
        call PauseTimer(GetExpiredTimer())
        call CHJ_End()
        return
    endif
    if ModuloInteger(chj_at, 2) == 1 then
        set chj_kind = 3
        set chj_row = "PROBE chain " + CHJ_Layout((chj_at + 1) / 2)
        set chj_caster = CreateUnit(Player(0), 'Ofar', GetStartLocationX(0) - 250.0 - chj_away, GetStartLocationY(0) - 700.0, 0.0)
        call SelectHeroSkill(chj_caster, 'AOcl')
    else
        set chj_kind = 1
        set chj_row = "PROBE wave " + CHJ_Layout(chj_at / 2)
        set chj_caster = CreateUnit(Player(0), 'Oshd', GetStartLocationX(0) - 250.0 - chj_away, GetStartLocationY(0) - 700.0, 0.0)
        call SelectHeroSkill(chj_caster, 'AOhw')
    endif
    call UnitRemoveAbility(chj_caster, 'Aatk')
    call SetUnitState(chj_caster, UNIT_STATE_MANA, 1000.0)
    call TimerStart(chj_once, 0.3, false, function CHJ_Order)
endfunction

function CHJ_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set chj_clock = CreateTimer()
    set chj_once = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function CHJ_Effect)
    call TimerStart(chj_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function CHJ_Look)
    call TimerStart(CreateTimer(), 3.0, true, function CHJ_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CHJ_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CHJ_Run)
endfunction
