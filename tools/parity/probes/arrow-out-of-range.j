//===========================================================================
// PROBE (issue #1436): an arrow ordered at a unit out of range. Each round orders one hero by script at a paused
// enemy Footman, shown 1 s before the order while the hero is paused (so it acquires nothing), with the hero unpaused
// just before the order. Rounds: Priestess of the Moon's Searing Arrows ("flamingarrowstarg", level 1 Rng 600, level 2
// Rng 700, weapon range 600) at 900 and 650, at level 1 and level 2; a plain "attack" at 900 as the control; Black
// Arrow, Frost Arrows and Incinerate at 900. Logged: the order's result, the current order and the Footman's
// visibility at the order, then 2 s later the current order and the distance left, and every spell event.
// Run: tools/oww.py parity tools/parity/probes/arrow-out-of-range.j --record
//
// globals
//         unit array aor_hero
//         unit array aor_foe
//         string array aor_order
//         integer aor_round = 0
//         timer aor_clock = null
// endglobals
//===========================================================================
function Aor_Now takes nothing returns string
    return R2SW(TimerGetElapsed(aor_clock), 1, 2)
endfunction

function Aor_Spell takes nothing returns nothing
    call Preload("PROBE spell " + I2S(GetHandleId(GetTriggerEventId())) + " t=" + Aor_Now() + " " + I2S(GetSpellAbilityId()))
endfunction

function Aor_Dist takes integer i returns string
    return I2S(R2I(SquareRoot(Pow(GetUnitX(aor_hero[i]) - GetUnitX(aor_foe[i]), 2) + Pow(GetUnitY(aor_hero[i]) - GetUnitY(aor_foe[i]), 2)) + 0.5))
endfunction

function Aor_Order takes nothing returns nothing
    local integer i = aor_round - 1
    local boolean ok
    call PauseUnit(aor_hero[i], false)
    call TimerStart(aor_clock, 1000.0, false, null)
    set ok = IssueTargetOrder(aor_hero[i], aor_order[i], aor_foe[i])
    call Preload("PROBE round " + I2S(i) + " " + aor_order[i] + " dist=" + Aor_Dist(i) + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " order=" + I2S(GetUnitCurrentOrder(aor_hero[i])) + " visible=" + I2S(IntegerTertiaryOp(IsUnitVisible(aor_foe[i], Player(0)), 1, 0)))
endfunction

function Aor_Round takes nothing returns nothing
    local integer i = aor_round
    if i > 0 then
        call Preload("PROBE after " + I2S(i - 1) + " t=" + Aor_Now() + " order=" + I2S(GetUnitCurrentOrder(aor_hero[i - 1])) + " dist=" + Aor_Dist(i - 1))
        call ShowUnit(aor_foe[i - 1], false)
        call IssueImmediateOrder(aor_hero[i - 1], "stop")
        call PauseUnit(aor_hero[i - 1], true)
    endif
    if i == 7 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("arrowrange1436.txt")
        return
    endif
    set aor_round = aor_round + 1
    call ShowUnit(aor_foe[i], true)
    call TimerStart(CreateTimer(), 1.0, false, function Aor_Order)
endfunction

function Aor_Hero takes integer i, integer id, integer abil, integer level, string order, real gap returns nothing
    local real x = -2400.0 + 800.0 * i
    local integer n = 0
    set aor_hero[i] = CreateUnit(Player(0), id, x, -200.0, 270.0)
    set aor_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', x, -200.0 - gap, 90.0)
    set aor_order[i] = order
    call SetHeroLevel(aor_hero[i], 3, false)
    loop
        exitwhen n == level
        call SelectHeroSkill(aor_hero[i], abil)
        set n = n + 1
    endloop
    call SetUnitState(aor_hero[i], UNIT_STATE_MANA, 200.0)
    call SetUnitInvulnerable(aor_hero[i], true)
    call PauseUnit(aor_hero[i], true)
    call PauseUnit(aor_foe[i], true)
    call ShowUnit(aor_foe[i], false)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set aor_clock = CreateTimer()
    call Aor_Hero(0, 'Emoo', 'AHfa', 1, "flamingarrowstarg", 900.0)
    call Aor_Hero(1, 'Emoo', 'AHfa', 1, "attack", 900.0)
    call Aor_Hero(2, 'Emoo', 'AHfa', 1, "flamingarrowstarg", 650.0)
    call Aor_Hero(3, 'Emoo', 'AHfa', 2, "flamingarrowstarg", 650.0)
    call Aor_Hero(4, 'Nbrn', 'ANba', 1, "blackarrow", 900.0)
    call Aor_Hero(5, 'Nngs', 'ANfa', 1, "coldarrowstarg", 900.0)
    call Aor_Hero(6, 'Nfir', 'ANia', 1, "incineratearrow", 900.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function Aor_Spell)
    call TimerStart(CreateTimer(), 3.0, true, function Aor_Round)
endfunction
