// PROBE (#3185): whether Chain Lightning jumps to a unit its caster's player does not see.
// Chain Lightning of rank 1 (range 700, area 500) at a Knight 600 away from a lone Far Seer, whose sight is 1800 by day
// and 800 by night, and a second Knight behind it on the same line: by night, by day, with the fog of war switched off,
// with a Peasant of the caster's that sees it, and invisible by day with and without a detector.
// Rows: the case, the hour and whether the caster's player sees the second Knight as the order is given, then each hit in
// its order: the unit by its number of creation, the seconds after the EFFECT, the life it lost.
// Run: tools/oww.py parity chain-sight --ensure --timeout 200 --stock MAP (flat ground at start 0)
//
// globals
//     timer chs_clock = null
//     timer chs_once = null
//     unit chs_caster = null
//     unit chs_helper = null
//     unit array chs_t
//     real array chs_life
//     string chs_row = ""
//     integer chs_at = 0
//     integer chs_units = 0
//     real chs_effect = 0.0
// endglobals

function CHS_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CHS_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function CHS_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("chain-sight.txt")
endfunction

function CHS_Effect takes nothing returns nothing
    set chs_effect = TimerGetElapsed(chs_clock)
endfunction

function CHS_Put takes real dx returns nothing
    set chs_units = chs_units + 1
    set chs_t[chs_units] = CreateUnit(Player(1), 'hkni', GetStartLocationX(0) - 600.0 + dx, GetStartLocationY(0) - 700.0, 180.0)
    call UnitRemoveAbility(chs_t[chs_units], 'Aatk')
    call SetUnitAcquireRange(chs_t[chs_units], 50.0)
    set chs_life[chs_units] = GetWidgetLife(chs_t[chs_units])
endfunction

function CHS_Look takes nothing returns nothing
    local integer k = 1
    local real v
    loop
        exitwhen k > chs_units
        set v = GetWidgetLife(chs_t[k])
        if RAbsBJ(v - chs_life[k]) > 5.0 then
            set chs_row = chs_row + " | " + I2S(k) + " " + R2SW(TimerGetElapsed(chs_clock) - chs_effect, 1, 1) + "=" + I2S(R2I(v - chs_life[k] + 0.5))
        endif
        set chs_life[k] = v
        set k = k + 1
    endloop
endfunction

function CHS_Order takes nothing returns nothing
    set chs_row = chs_row + " | hour " + I2S(R2I(GetFloatGameState(GAME_STATE_TIME_OF_DAY))) + " sees " + CHS_B(IsUnitVisible(chs_t[2], Player(0)))
    call IssueTargetOrder(chs_caster, "chainlightning", chs_t[1])
endfunction

function CHS_Next takes nothing returns nothing
    local integer k = 1
    local real far = 900.0
    if chs_at > 0 then
        call Preload(chs_row)
        call RemoveUnit(chs_caster)
    endif
    if chs_helper != null then
        call RemoveUnit(chs_helper)
        set chs_helper = null
    endif
    loop
        exitwhen k > chs_units
        call RemoveUnit(chs_t[k])
        set k = k + 1
    endloop
    set chs_units = 0
    set chs_at = chs_at + 1
    if chs_at > 11 then
        call PauseTimer(GetExpiredTimer())
        call CHS_End()
        return
    endif
    call FogEnable(true)
    call FogMaskEnable(true)
    set chs_caster = CreateUnit(Player(0), 'Ofar', GetStartLocationX(0) - 600.0, GetStartLocationY(0) - 700.0, 0.0)
    call SelectHeroSkill(chs_caster, 'AOcl')
    if chs_at == 1 then
        set chs_row = "PROBE at the map's own hour, 900 away"
    elseif chs_at == 2 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
        set chs_row = "PROBE by day, 900 away"
    elseif chs_at == 3 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
        set far = 1090.0
        set chs_row = "PROBE by day, 1090 away"
    elseif chs_at == 4 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        set chs_row = "PROBE by night, 900 away"
    elseif chs_at == 5 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        call FogEnable(false)
        call FogMaskEnable(false)
        set chs_row = "PROBE by night without fog, 900 away"
    elseif chs_at == 6 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        set chs_helper = CreateUnit(Player(0), 'hpea', GetStartLocationX(0) + 300.0, GetStartLocationY(0) - 900.0, 0.0)
        set chs_row = "PROBE by night with a Peasant near, 900 away"
    elseif chs_at == 7 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
        set far = 800.0
        set chs_row = "PROBE by day, 800 away and invisible"
    elseif chs_at == 8 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
        set far = 800.0
        call UnitAddAbility(chs_caster, 'Adt1')
        set chs_row = "PROBE by day, 800 away and invisible, the caster detects it"
    elseif chs_at == 9 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        call UnitShareVision(chs_caster, Player(1), true)
        set chs_row = "PROBE by night, the caster's sight shared, 900 away"
    elseif chs_at == 10 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        set far = 750.0
        set chs_row = "PROBE by night, 750 away"
    else
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        set far = 1000.0
        call SetUnitAcquireRange(chs_caster, 1500.0)
        set chs_row = "PROBE by night, 1000 away, the caster acquires at 1500"
    endif
    call CHS_Put(600.0)
    call CHS_Put(far)
    if chs_at == 7 or chs_at == 8 then
        call UnitAddAbility(chs_t[2], 'Apiv')
    endif
    call UnitRemoveAbility(chs_caster, 'Aatk')
    call SetUnitState(chs_caster, UNIT_STATE_MANA, 1000.0)
    call TimerStart(chs_once, 1.5, false, function CHS_Order)
endfunction

function CHS_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set chs_clock = CreateTimer()
    set chs_once = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function CHS_Effect)
    call TimerStart(chs_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function CHS_Look)
    call TimerStart(CreateTimer(), 4.0, true, function CHS_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CHS_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CHS_Run)
endfunction
