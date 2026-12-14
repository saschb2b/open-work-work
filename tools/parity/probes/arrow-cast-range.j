//===========================================================================
// PROBE (issue #1445): the range an arrow ordered at a unit is cast from, and the order after it. Fog is off, so every
// Footman is seen. Each round orders one hero by script at a paused enemy Footman, shown 1 s before the order while
// the hero is paused (so it acquires nothing): Searing Arrows ("flamingarrowstarg") at level 2 (Rng2 700, weapon range
// 600) and level 1 (Rng1 600) 715 away, Black Arrow at level 2 (Rng2 700) 715 away, and Searing Arrows at level 2
// 250 away. Logged: the order's result, every spell event with the hero's current order and its distance to the
// Footman (center to center), and the order and distance 1, 2 and 3 s after the order.
// Run: tools/oww.py parity tools/parity/probes/arrow-cast-range.j --record
//
// globals
//         unit array acr_hero
//         unit array acr_foe
//         string array acr_order
//         integer acr_round = 0
//         integer acr_tick = 0
//         timer acr_clock = null
// endglobals
//===========================================================================
function Acr_Now takes nothing returns string
    return R2SW(TimerGetElapsed(acr_clock), 1, 2)
endfunction

function Acr_Dist takes integer i returns string
    return I2S(R2I(SquareRoot(Pow(GetUnitX(acr_hero[i]) - GetUnitX(acr_foe[i]), 2) + Pow(GetUnitY(acr_hero[i]) - GetUnitY(acr_foe[i]), 2)) + 0.5))
endfunction

function Acr_State takes integer i returns string
    return " order=" + I2S(GetUnitCurrentOrder(acr_hero[i])) + " dist=" + Acr_Dist(i)
endfunction

function Acr_Spell takes nothing returns nothing
    call Preload("PROBE spell " + I2S(GetHandleId(GetTriggerEventId())) + " t=" + Acr_Now() + Acr_State(acr_round - 1))
endfunction

function Acr_Tick takes nothing returns nothing
    set acr_tick = acr_tick + 1
    call Preload("PROBE tick " + I2S(acr_tick) + " t=" + Acr_Now() + Acr_State(acr_round - 1))
    if acr_tick == 3 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Acr_Order takes nothing returns nothing
    local integer i = acr_round - 1
    local boolean ok
    call PauseUnit(acr_hero[i], false)
    call TimerStart(acr_clock, 1000.0, false, null)
    set ok = IssueTargetOrder(acr_hero[i], acr_order[i], acr_foe[i])
    call Preload("PROBE round " + I2S(i) + " " + acr_order[i] + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + Acr_State(i))
    set acr_tick = 0
    call TimerStart(CreateTimer(), 1.0, true, function Acr_Tick)
endfunction

function Acr_Round takes nothing returns nothing
    local integer i = acr_round
    if i > 0 then
        call ShowUnit(acr_foe[i - 1], false)
        call IssueImmediateOrder(acr_hero[i - 1], "stop")
        call PauseUnit(acr_hero[i - 1], true)
    endif
    if i == 4 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("arrowcastrange1445.txt")
        return
    endif
    set acr_round = acr_round + 1
    call ShowUnit(acr_foe[i], true)
    call TimerStart(CreateTimer(), 1.0, false, function Acr_Order)
endfunction

function Acr_Hero takes integer i, integer id, integer abil, integer level, string order, real gap returns nothing
    local real x = -1600.0 + 800.0 * i
    local integer n = 0
    set acr_hero[i] = CreateUnit(Player(0), id, x, -200.0, 270.0)
    set acr_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', x, -200.0 - gap, 90.0)
    set acr_order[i] = order
    call SetHeroLevel(acr_hero[i], 3, false)
    loop
        exitwhen n == level
        call SelectHeroSkill(acr_hero[i], abil)
        set n = n + 1
    endloop
    call SetUnitState(acr_hero[i], UNIT_STATE_MANA, 200.0)
    call SetUnitInvulnerable(acr_hero[i], true)
    call PauseUnit(acr_hero[i], true)
    call PauseUnit(acr_foe[i], true)
    call ShowUnit(acr_foe[i], false)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    set acr_clock = CreateTimer()
    call Acr_Hero(0, 'Emoo', 'AHfa', 2, "flamingarrowstarg", 715.0)
    call Acr_Hero(1, 'Emoo', 'AHfa', 1, "flamingarrowstarg", 715.0)
    call Acr_Hero(2, 'Nbrn', 'ANba', 2, "blackarrow", 715.0)
    call Acr_Hero(3, 'Emoo', 'AHfa', 2, "flamingarrowstarg", 250.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(t, function Acr_Spell)
    call TimerStart(CreateTimer(), 4.0, true, function Acr_Round)
endfunction
