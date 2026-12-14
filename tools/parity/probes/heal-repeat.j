// PROBE (issue #1247): how long a cast's order lasts after its effect, and whether Heal repeats on its target.
// Casters of player 0, each beside a paused unit 150 east; at 1 s:
//   0 Priest, autocast off, ordered to Heal a Footman of 100/420 life (needs several heals)
//   1 Priest, autocast off, ordered to Heal a Footman of 400/420 (one heal fills it)
//   2 Priest, autocast off, ordered to Heal a Footman of 100/420, which a script fills 0.3 s after the first heal
//   3 Priest (Master Training), autocast off, ordered to Inner Fire a Footman of full life
//   4 Priest with Heal's autocast on, standing, no order; its Footman drops to 100/420
//   5 Sorceress, autocast off, ordered to Slow a Neutral Hostile Footman
//   6 Priest with Heal's autocast on, ordered to attack-move 1500 east; its Footman drops to 100/420
// Heal, Inner Fire and Slow all cool down in 1 s; the Priest's castbsw is 0.67, the Sorceress' 1.08. The first
// recording (2026-12-14) also had a Druid of the Claw's Rejuvenation: order 0 at effect + 1.18 s.
// Logged, in seconds since the orders (10 ms samples): every change of each caster's current order and each effect.
// Run: tools/oww.py parity tools/parity/probes/heal-repeat.j --record
// globals
//     unit array hr_caster
//     unit array hr_target
//     string array hr_order
//     integer array hr_last
//     integer array hr_effects
//     timer hr_clock = null
//     integer hr_ticks = 0
// endglobals

function Hr_Now takes nothing returns string
    return R2SW(TimerGetElapsed(hr_clock), 1, 2)
endfunction

function Hr_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i > 6 or hr_caster[i] == u
        set i = i + 1
    endloop
    return i
endfunction

function Hr_Fill takes nothing returns nothing
    call SetWidgetLife(hr_target[2], GetUnitState(hr_target[2], UNIT_STATE_MAX_LIFE))
    call Preload("PROBE 2 filled t=" + Hr_Now())
    call DestroyTimer(GetExpiredTimer())
endfunction

function Hr_Effect takes nothing returns nothing
    local integer i = Hr_Index(GetTriggerUnit())
    set hr_effects[i] = hr_effects[i] + 1
    call Preload("PROBE " + I2S(i) + " effect " + I2S(hr_effects[i]) + " t=" + Hr_Now())
    if i == 2 and hr_effects[i] == 1 then
        call TimerStart(CreateTimer(), 0.3, false, function Hr_Fill)
    endif
endfunction

function Hr_Tick takes nothing returns nothing
    local integer i = 0
    local integer order
    set hr_ticks = hr_ticks + 1
    loop
        exitwhen i > 6
        set order = GetUnitCurrentOrder(hr_caster[i])
        if order != hr_last[i] then
            set hr_last[i] = order
            call Preload("PROBE " + I2S(i) + " order " + I2S(order) + " t=" + Hr_Now())
        endif
        set i = i + 1
    endloop
    if hr_ticks == 700 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("heal-repeat.txt")
    endif
endfunction

function Hr_Go takes nothing returns nothing
    local integer i = 0
    call TimerStart(hr_clock, 1000.0, false, null)
    loop
        exitwhen i > 6
        if hr_order[i] == "wound" then
            call SetWidgetLife(hr_target[i], 100.0)
        else
            call Preload("PROBE " + I2S(i) + " ordered " + I2S(IntegerTertiaryOp(IssueTargetOrder(hr_caster[i], hr_order[i], hr_target[i]), 1, 0)))
        endif
        set i = i + 1
    endloop
    call Preload("PROBE 6 ordered " + I2S(IntegerTertiaryOp(IssuePointOrder(hr_caster[6], "attack", -2200.0, -1480.0), 1, 0)))
    set i = 0
    loop
        exitwhen i > 6
        set hr_last[i] = GetUnitCurrentOrder(hr_caster[i])
        call Preload("PROBE " + I2S(i) + " order " + I2S(hr_last[i]) + " t=" + Hr_Now())
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.01, true, function Hr_Tick)
endfunction

function Hr_Scene takes integer i, integer id, real x, real y, string order, integer owner, real life returns nothing
    set hr_caster[i] = CreateUnit(Player(0), id, x, y, 0.0)
    set hr_target[i] = CreateUnit(Player(owner), 'hfoo', x + 150.0, y, 180.0)
    set hr_order[i] = order
    set hr_effects[i] = 0
    call SetUnitState(hr_caster[i], UNIT_STATE_MANA, GetUnitState(hr_caster[i], UNIT_STATE_MAX_MANA))
    call SetWidgetLife(hr_target[i], life)
    call PauseUnit(hr_target[i], true)
    if order != "wound" then
        call IssueImmediateOrder(hr_caster[i], "healoff")
        call IssueImmediateOrder(hr_caster[i], "innerfireoff")
        call IssueImmediateOrder(hr_caster[i], "slowoff")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger effect = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set hr_clock = CreateTimer()
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call Hr_Scene(0, 'hmpr', -3700.0, -3280.0, "heal", 0, 100.0)
    call Hr_Scene(1, 'hmpr', -3700.0, -2880.0, "heal", 0, 400.0)
    call Hr_Scene(2, 'hmpr', -3700.0, -2480.0, "heal", 0, 100.0)
    call Hr_Scene(3, 'hmpr', -3700.0, -2080.0, "innerfire", 0, 420.0)
    call Hr_Scene(4, 'hmpr', -2500.0, -3280.0, "wound", 0, 420.0)
    call Hr_Scene(5, 'hsor', -2500.0, -2280.0, "slow", PLAYER_NEUTRAL_AGGRESSIVE, 420.0)
    call Hr_Scene(6, 'hmpr', -3700.0, -1480.0, "wound", 0, 420.0)
    loop
        exitwhen i > 6
        call TriggerRegisterUnitEvent(effect, hr_caster[i], EVENT_UNIT_SPELL_EFFECT)
        set i = i + 1
    endloop
    call TriggerAddAction(effect, function Hr_Effect)
    call TimerStart(CreateTimer(), 1.0, false, function Hr_Go)
endfunction
