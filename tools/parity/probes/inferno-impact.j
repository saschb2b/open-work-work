// #2453. Trace every source, including damage before the first post-impact poll.
// globals
//     unit array ii_target
//     unit array ii_caster
//     integer ii_tick = 0
//     timer ii_clock = null
// endglobals
function II_Hit takes nothing returns nothing
    call Preload("PROBE hit " + R2S(TimerGetElapsed(ii_clock)) + " " + GetUnitName(GetEventDamageSource()) + " " + R2S(GetEventDamage()))
endfunction

function II_Tick takes nothing returns nothing
    local integer i = 0
    set ii_tick = ii_tick + 1
    if ii_tick == 20 then
        call IssuePointOrder(ii_caster[0], "dreadlordinferno", GetUnitX(ii_target[0]), GetUnitY(ii_target[0]))
        call IssuePointOrderById(ii_caster[1], 852224, GetUnitX(ii_target[1]), GetUnitY(ii_target[1]))
    endif
    if ii_tick >= 20 then
        loop
            exitwhen i == 2
            call Preload("PROBE " + I2S(i) + " " + I2S(ii_tick - 20) + " " + R2S(GetWidgetLife(ii_target[i])) + " " + I2S(GetUnitAbilityLevel(ii_target[i], 'BPSE')) + " " + I2S(GetUnitAbilityLevel(ii_target[i], 'Bstu')))
            set i = i + 1
        endloop
    endif
    if ii_tick == 49 then
        call Preload("PROBE remove " + I2S(IntegerTertiaryOp(UnitRemoveAbility(ii_target[0], 'Bstu'), 1, 0)) + " " + I2S(GetUnitAbilityLevel(ii_target[0], 'BPSE')))
        call Preload("PROBE done S end")
        call PreloadGenEnd("inferno-impact.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    local real x = -2400.0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == 2
        set ii_caster[i] = CreateUnit(Player(0), 'Udre', x, -400.0, 0.0)
        set ii_target[i] = CreateUnit(Player(1), 'hfoo', x + 400.0, -400.0, 180.0)
        call SetHeroLevel(ii_caster[i], 10, false)
        call SelectHeroSkill(ii_caster[i], 'AUin')
        call SetUnitState(ii_caster[i], UNIT_STATE_MANA, 1000.0)
        call UnitRemoveAbility(ii_caster[i], 'Aatk')
        call UnitRemoveAbility(ii_target[i], 'Aatk')
        call TriggerRegisterUnitEvent(t, ii_target[i], EVENT_UNIT_DAMAGED)
        set x = x + 1800.0
        set i = i + 1
    endloop
    call TriggerAddAction(t, function II_Hit)
    set ii_clock = CreateTimer()
    call TimerStart(ii_clock, 10.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function II_Tick)
endfunction
