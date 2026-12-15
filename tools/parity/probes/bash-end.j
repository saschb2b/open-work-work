// globals
//     unit array be_targets
//     integer array be_events
//     integer array be_stuns
//     integer array be_bonus
//     integer array be_buff
// endglobals

function BE_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    set be_events[i] = be_events[i] + 1
    if GetEventDamage() == 25.0 then
        set be_bonus[i] = be_bonus[i] + 1
    endif
endfunction

function BE_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 3
        if IsUnitType(be_targets[i], UNIT_TYPE_STUNNED) then
            set be_stuns[i] = 1
        endif
        if GetUnitAbilityLevel(be_targets[i], 'BPSE') > 0 then
            set be_buff[i] = 1
        endif
        set i = i + 1
    endloop
endfunction

function BE_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 3
        call Preload("PROBE case " + I2S(i) + " events " + I2S(be_events[i]) + " bonus " + I2S(be_bonus[i]) + " stunned " + I2S(be_stuns[i]))
        call Preload("PROBE buff " + I2S(i) + " " + I2S(be_buff[i]))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("bash-end.txt")
endfunction

function BE_Pair takes integer i, integer tid returns nothing
    local real x = -3600.0 + 1300.0 * i
    local unit a = CreateUnit(Player(0), 'Hmkg', x, -2500.0, 270.0)
    local unit t = CreateUnit(Player(1), tid, x, -2620.0, 90.0)
    local trigger tr = CreateTrigger()
    set be_targets[i] = t
    call SetUnitUserData(t, i)
    call PauseUnit(t, true)
    call BlzSetUnitArmor(t, 0.0)
    if i == 2 then
        call SetWidgetLife(t, 20.0)
    endif
    call TriggerRegisterUnitEvent(tr, t, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(tr, function BE_Hit)
    call SetHeroLevel(a, 5, false)
    call SelectHeroSkill(a, 'AHbh')
    call IssueTargetOrder(a, "attack", t)
endfunction

function BE_Go takes nothing returns nothing
    call BE_Pair(0, 'hfoo')
    call BE_Pair(1, 'edry')
    call BE_Pair(2, 'hfoo')
    call TimerStart(CreateTimer(), 0.03, true, function BE_Poll)
    call TimerStart(CreateTimer(), 1.4, false, function BE_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function BE_Go)
endfunction
