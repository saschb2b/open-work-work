//===========================================================================
// PROBE: does an idle unit attack after a script requests acquisition range 0 (ignored in 1.29.2), and does a
// cast change that? Each scene is one attacker of player 0 and one 5000-life Footman of player 1 east of it.
// The original hit counts include zero-damage notifications. Separate the Sorceresses' first positive damage
// from Slow's notification, and inspect Bslo inside the callback before inferring that a shot survived.
//   sor-200    Sorceress 200 away, never ordered            sor-slow   the same, casts Slow on it at 1 s
//   sor-far    Sorceress 800 away (out of her range), casts Slow on it at 1 s
//   arc-300    Archer 300 away, never ordered               foot-100   Footman 100 away, never ordered
//   arc-stop   Archer 300 away, ordered to attack at 1 s and to stop at 3 s
//   foot-def   Footman 400 away with its default acquisition range, never ordered
//   phase-on   a Faerie Dragon ordered phaseshifton at 1 s, attacked by two Archers; its Bpsh changes
// `python3 tools/oww.py parity tools/parity/probes/unit-idle-acquire.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer ua_tick = 0
//     unit array ua_a
//     unit array ua_v
//     string array ua_name
//     integer array ua_hits
//     boolean array ua_wounded
//     integer ua_n = 0
//     unit ua_fd = null
//     unit ua_fa1 = null
//     unit ua_fa2 = null
//     integer ua_fb = 0
// endglobals
//===========================================================================
function B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function UA_Acquired takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 2
        if GetTriggerUnit() == ua_a[i] and GetEventTargetUnit() == ua_v[i] then
            call Preload("PROBE " + ua_name[i] + " acquired t=" + I2S(ua_tick))
        endif
        set i = i + 1
    endloop
endfunction

function UA_Attacked takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 2
        if GetAttacker() == ua_a[i] and GetTriggerUnit() == ua_v[i] and ua_hits[i] == 0 then
            call Preload("PROBE " + ua_name[i] + " swing t=" + I2S(ua_tick))
        endif
        set i = i + 1
    endloop
endfunction

function UA_Damaged takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ua_n
        if GetTriggerUnit() == ua_v[i] then
            if i < 2 and not ua_wounded[i] then
                set ua_wounded[i] = GetEventDamage() > 0.0
                call Preload("PROBE " + ua_name[i] + " damage t=" + I2S(ua_tick) + " positive=" + B2S(ua_wounded[i]) + " own=" + B2S(GetEventDamageSource() == ua_a[i]) + " Bslo=" + I2S(GetUnitAbilityLevel(ua_v[i], 'Bslo')))
            endif
            set ua_hits[i] = ua_hits[i] + 1
            if ua_hits[i] == 1 then
                call Preload("PROBE " + ua_name[i] + " first hit t=" + I2S(ua_tick))
            endif
        endif
        set i = i + 1
    endloop
endfunction

function UA_Add takes string name, integer id, real dist, boolean acq0, trigger t returns nothing
    local integer i = ua_n
    local real x = -2750.0 + I2R(ModuloInteger(i, 5)) * 1300.0
    local real y = -2200.0 + I2R(i / 5) * 1100.0
    set ua_a[i] = CreateUnit(Player(0), id, x, y, 0.0)
    if acq0 then
        call SetUnitAcquireRange(ua_a[i], 0.0)
    endif
    set ua_v[i] = CreateUnit(Player(1), 'hfoo', x + dist, y, 180.0)
    call SetUnitAcquireRange(ua_v[i], 0.0)
    call BlzSetUnitMaxHP(ua_v[i], 5000)
    call SetWidgetLife(ua_v[i], 5000.0)
    call TriggerRegisterUnitEvent(t, ua_v[i], EVENT_UNIT_DAMAGED)
    set ua_name[i] = name
    set ua_hits[i] = 0
    if id == 'hsor' then
        call IssueImmediateOrder(ua_a[i], "slowoff")
    endif
    set ua_n = ua_n + 1
endfunction

function UA_Tick takes nothing returns nothing
    local integer i = 0
    set ua_tick = ua_tick + 1
    if GetUnitAbilityLevel(ua_fd, 'Bpsh') != ua_fb then
        set ua_fb = GetUnitAbilityLevel(ua_fd, 'Bpsh')
        call Preload("PROBE phase-on buff=" + I2S(ua_fb) + " mana=" + R2SW(GetUnitState(ua_fd, UNIT_STATE_MANA), 1, 0) + " t=" + I2S(ua_tick))
    endif
    if ua_tick == 10 then
        call Preload("PROBE sor-slow order=" + B2S(IssueTargetOrder(ua_a[1], "slow", ua_v[1])))
        call Preload("PROBE sor-far order=" + B2S(IssueTargetOrder(ua_a[2], "slow", ua_v[2])))
        call IssueTargetOrder(ua_a[5], "attack", ua_v[5])
        call Preload("PROBE phase-on order=" + B2S(IssueImmediateOrder(ua_fd, "phaseshifton")))
        call IssueTargetOrder(ua_fa1, "attack", ua_fd)
        call IssueTargetOrder(ua_fa2, "attack", ua_fd)
    elseif ua_tick == 30 then
        call IssueImmediateOrder(ua_a[5], "stop")
    endif
    if ua_tick == 30 or ua_tick == 60 or ua_tick == 100 then
        loop
            exitwhen i >= ua_n
            call Preload("PROBE " + ua_name[i] + " hits=" + I2S(ua_hits[i]) + " t=" + I2S(ua_tick))
            set i = i + 1
        endloop
    endif
    if ua_tick == 100 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-idle-acquire.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UA_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UA_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call UA_Add("sor-200", 'hsor', 200.0, true, t)
    call UA_Add("sor-slow", 'hsor', 200.0, true, t)
    call UA_Add("sor-far", 'hsor', 800.0, true, t)
    call UA_Add("arc-300", 'earc', 300.0, true, t)
    call UA_Add("foot-100", 'hfoo', 100.0, true, t)
    call UA_Add("arc-stop", 'earc', 300.0, true, t)
    call UA_Add("foot-def", 'hfoo', 400.0, false, t)
    call TriggerAddAction(t, function UA_Damaged)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, ua_a[0], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerRegisterUnitEvent(t, ua_a[1], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function UA_Acquired)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, ua_v[0], EVENT_UNIT_ATTACKED)
    call TriggerRegisterUnitEvent(t, ua_v[1], EVENT_UNIT_ATTACKED)
    call TriggerAddAction(t, function UA_Attacked)
    set ua_fd = CreateUnit(Player(0), 'efdr', 2000.0, -1100.0, 90.0)
    call SetUnitAcquireRange(ua_fd, 0.0)
    set ua_fa1 = CreateUnit(Player(1), 'earc', 1850.0, -700.0, 270.0)
    set ua_fa2 = CreateUnit(Player(1), 'earc', 2150.0, -700.0, 270.0)
    call SetUnitAcquireRange(ua_fa1, 0.0)
    call SetUnitAcquireRange(ua_fa2, 0.0)
    set t = null
    call TimerStart(CreateTimer(), 0.1, true, function UA_Tick)
endfunction
