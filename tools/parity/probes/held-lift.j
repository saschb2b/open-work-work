//===========================================================================
// PROBE (#3114): Impale on a paused unit, and a Lightning Shield whose carrier is paused and let go again.
// Needs open flat ground of 7000 by 3000 around the middle: run it on an empty map (docs/retail-measurement.md, "A probe
// map") with --stock. Six cells at once.
// Rows: scene | when its buff came (seconds after the cast), when the pause began and ended | the hits, each as seconds
// after the cast = amount and the target's height | when the buff ended.
// globals
//     unit array hl_target
//     unit array hl_held
//     unit array hl_caster
//     string array hl_name
//     string array hl_log
//     integer array hl_buff
//     integer array hl_state
//     real array hl_on
//     real array hl_off
//     real array hl_wait
//     real array hl_len
//     real array hl_from
//     real array hl_to
//     timer hl_clock = null
// endglobals
//===========================================================================
function HL_Now takes nothing returns real
    return TimerGetElapsed(hl_clock)
endfunction

function HL_Hit takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 5 or GetTriggerUnit() == hl_target[i]
        set i = i + 1
    endloop
    if i < 6 and StringLength(hl_log[i]) < 200 then
        set hl_log[i] = hl_log[i] + " " + R2SW(HL_Now(), 1, 2) + "=" + R2SW(GetEventDamage(), 1, 0) + "^" + I2S(R2I(GetUnitFlyHeight(hl_target[i])))
    endif
endfunction

function HL_Poll takes nothing returns nothing
    local integer i = 0
    local boolean on
    loop
        exitwhen i > 5
        set on = GetUnitAbilityLevel(hl_held[i], hl_buff[i]) > 0
        if hl_on[i] == 0.0 and on then
            set hl_on[i] = HL_Now()
        elseif hl_on[i] > 0.0 and hl_off[i] == 0.0 and not on then
            set hl_off[i] = HL_Now()
        endif
        if hl_state[i] == 0 and hl_on[i] > 0.0 and hl_wait[i] >= 0.0 and HL_Now() >= hl_on[i] + hl_wait[i] then
            set hl_state[i] = 1
            set hl_from[i] = HL_Now()
            call PauseUnit(hl_held[i], true)
        elseif hl_state[i] == 1 and HL_Now() >= hl_from[i] + hl_len[i] then
            set hl_state[i] = 2
            set hl_to[i] = HL_Now()
            call PauseUnit(hl_held[i], false)
        endif
        set i = i + 1
    endloop
endfunction

// The unit paused `wait` seconds after the buff came (-2: from before the cast, -1: never) for `len` seconds.
function HL_Scene takes integer i, string name, real wait, real len, boolean shield returns nothing
    local trigger t = CreateTrigger()
    local real x = -2500.0 + 2500.0 * I2R(ModuloInteger(i, 3))
    local real y = -1200.0 + 2400.0 * I2R(i / 3)
    set hl_name[i] = name
    set hl_log[i] = ""
    set hl_wait[i] = wait
    set hl_len[i] = len
    set hl_target[i] = CreateUnit(Player(1), 'hkni', x, y, 270.0)
    set hl_held[i] = hl_target[i]
    call UnitAddAbility(hl_target[i], 'Abun')
    call SetUnitAcquireRange(hl_target[i], 0.0)
    call IssueImmediateOrder(hl_target[i], "holdposition")
    call TriggerRegisterUnitEvent(t, hl_target[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function HL_Hit)
    if shield then
        set hl_buff[i] = 'Blsh'
        set hl_held[i] = CreateUnit(Player(0), 'hfoo', x + 100.0, y, 180.0)
        call UnitAddAbility(hl_held[i], 'Abun')
        call IssueImmediateOrder(hl_held[i], "holdposition")
        set hl_caster[i] = CreateUnit(Player(0), 'hsor', x + 450.0, y, 180.0)
        call UnitAddAbility(hl_caster[i], 'ACls')
    else
        set hl_buff[i] = 'BUim'
        set hl_caster[i] = CreateUnit(Player(0), 'Ucrl', x + 400.0, y, 180.0)
        call SetHeroLevel(hl_caster[i], 10, false)
        call SelectHeroSkill(hl_caster[i], 'AUim')
    endif
    call UnitAddAbility(hl_caster[i], 'Abun')
    call SetUnitState(hl_caster[i], UNIT_STATE_MANA, 1000.0)
    if wait < -1.5 then
        call PauseUnit(hl_held[i], true)
        set hl_state[i] = 1
    endif
    set t = null
endfunction

function HL_End takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    loop
        exitwhen i > 5
        call Preload("PROBE " + hl_name[i] + " | " + R2SW(hl_on[i], 1, 2) + " " + R2SW(hl_from[i], 1, 2) + "-" + R2SW(hl_to[i], 1, 2) + " |" + hl_log[i] + " | " + R2SW(hl_off[i], 1, 2))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("held-lift.txt")
endfunction

function HL_Begin takes nothing returns nothing
    local integer i = 0
    local boolean ok
    call DestroyTimer(GetExpiredTimer())
    call TimerStart(hl_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.01, true, function HL_Poll)
    loop
        exitwhen i > 5
        if hl_buff[i] == 'Blsh' then
            set ok = IssueTargetOrder(hl_caster[i], "lightningshield", hl_held[i])
        else
            set ok = IssuePointOrder(hl_caster[i], "impale", GetUnitX(hl_target[i]), GetUnitY(hl_target[i]))
        endif
        if not ok then
            set hl_name[i] = hl_name[i] + " (refused)"
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 16.0, false, function HL_End)
endfunction

function Probe_Start takes nothing returns nothing
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set hl_clock = CreateTimer()
    call PreloadGenClear()
    call PreloadGenStart()
    call HL_Scene(0, "Impale, free", -1.0, 0.0, false)
    call HL_Scene(1, "Impale, paused before it", -2.0, 5.0, false)
    call HL_Scene(2, "Impale, paused in the air", 0.3, 3.0, false)
    call HL_Scene(3, "Lightning Shield, paused 1.2 s after it came", 1.2, 2.0, true)
    call HL_Scene(4, "Lightning Shield, paused 1.4 s after it came", 1.4, 2.0, true)
    call HL_Scene(5, "Lightning Shield, free", -1.0, 0.0, true)
    call TimerStart(CreateTimer(), 2.0, false, function HL_Begin)
endfunction
