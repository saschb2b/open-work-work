// #2193. Read the spell callbacks and the first changed poll for two different timer phases.
// globals
//     timer rc_clock
//     unit array rc_hero
//     string array rc_last
//     integer rc_tick = 0
// endglobals

function RC_Read takes integer i, string tag returns nothing
    local unit u = rc_hero[i]
    local string state = " buff=" + I2S(GetUnitAbilityLevel(u, 'BNcr')) + " order=" + I2S(GetUnitCurrentOrder(u))
    if GetUnitTypeId(u) == 'Nalm' then
        set state = "rage" + state
    else
        set state = "normal" + state
    endif
    if tag != "poll" or state != rc_last[i] then
        call Preload("PROBE hero=" + I2S(i) + " " + tag + " ms=" + I2S(R2I(1000.0 * TimerGetElapsed(rc_clock) + 0.5)) + " " + state)
    endif
    if tag == "poll" then
        set rc_last[i] = state
    endif
    set u = null
endfunction

function RC_Event takes nothing returns nothing
    local integer i = 0
    if GetTriggerUnit() == rc_hero[1] then
        set i = 1
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        call RC_Read(i, "effect")
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then
        call RC_Read(i, "finish")
    else
        call RC_Read(i, "endcast")
    endif
endfunction

function RC_Tick takes nothing returns nothing
    set rc_tick = rc_tick + 1
    call RC_Read(0, "poll")
    call RC_Read(1, "poll")
    if rc_tick == 100 then
        call IssueImmediateOrder(rc_hero[0], "chemicalrage")
    elseif rc_tick == 103 then
        call IssueImmediateOrder(rc_hero[1], "chemicalrage")
    elseif rc_tick == 1700 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("rage-clock.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == 2
        set rc_hero[i] = CreateUnit(Player(0), 'Nalc', -2750.0 + I2R(i) * 1500.0, -1500.0, 0.0)
        call SetHeroLevel(rc_hero[i], 10, false)
        call SelectHeroSkill(rc_hero[i], 'ANcr')
        call SetUnitAcquireRange(rc_hero[i], 0.0)
        call SetUnitState(rc_hero[i], UNIT_STATE_MANA, 1000.0)
        set i = i + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(t, function RC_Event)
    set rc_clock = CreateTimer()
    call TimerStart(rc_clock, 30.0, false, null)
    call TimerStart(CreateTimer(), 0.01, true, function RC_Tick)
endfunction
