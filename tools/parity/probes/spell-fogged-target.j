//===========================================================================
// PROBE (issue #1446): an ordinary unit-target spell ordered at a unit hidden in the fog of war. Each round orders one
// hero by script at a paused enemy, shown 1 s before the order. A "fogged" round keeps the hero paused until just
// before the order (a paused hero reveals nothing, so the target is in fog, as in arrow-out-of-range.j); a "seen"
// round unpauses the hero when the target is shown, so the hero sees it. Rounds: Mountain King's Storm Bolt
// ("thunderbolt", Rng 600) at a Footman 900 away fogged, then a plain "attack" there as the control, then Storm Bolt
// at 300 seen; Paladin's Holy Light ("holybolt", Rng 800) at a Ghoul 900 fogged and 300 seen; Dark Ranger's Life
// Drain ("drain", a channel, Rng 500) at a Footman 900 fogged and 300 seen. Logged: the order's result, the current
// order and the target's visibility at the order, then 2 s later the current order and the distance left, and every
// spell event.
// Run: tools/oww.py parity tools/parity/probes/spell-fogged-target.j --record
//
// globals
//         unit array sft_hero
//         unit array sft_foe
//         string array sft_order
//         boolean array sft_seen
//         integer sft_round = 0
//         timer sft_clock = null
// endglobals
//===========================================================================
function Sft_Now takes nothing returns string
    return R2SW(TimerGetElapsed(sft_clock), 1, 2)
endfunction

function Sft_Spell takes nothing returns nothing
    call Preload("PROBE spell " + I2S(GetHandleId(GetTriggerEventId())) + " t=" + Sft_Now() + " " + I2S(GetSpellAbilityId()))
endfunction

function Sft_Dist takes integer i returns string
    return I2S(R2I(SquareRoot(Pow(GetUnitX(sft_hero[i]) - GetUnitX(sft_foe[i]), 2) + Pow(GetUnitY(sft_hero[i]) - GetUnitY(sft_foe[i]), 2)) + 0.5))
endfunction

function Sft_Order takes nothing returns nothing
    local integer i = sft_round - 1
    local boolean ok
    call PauseUnit(sft_hero[i], false)
    call TimerStart(sft_clock, 1000.0, false, null)
    set ok = IssueTargetOrder(sft_hero[i], sft_order[i], sft_foe[i])
    call Preload("PROBE round " + I2S(i) + " " + sft_order[i] + " dist=" + Sft_Dist(i) + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " order=" + I2S(GetUnitCurrentOrder(sft_hero[i])) + " visible=" + I2S(IntegerTertiaryOp(IsUnitVisible(sft_foe[i], Player(0)), 1, 0)))
endfunction

function Sft_Round takes nothing returns nothing
    local integer i = sft_round
    if i > 0 then
        call Preload("PROBE after " + I2S(i - 1) + " t=" + Sft_Now() + " order=" + I2S(GetUnitCurrentOrder(sft_hero[i - 1])) + " dist=" + Sft_Dist(i - 1))
        call ShowUnit(sft_foe[i - 1], false)
        call IssueImmediateOrder(sft_hero[i - 1], "stop")
        call PauseUnit(sft_hero[i - 1], true)
    endif
    if i == 7 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("spellfog1446.txt")
        return
    endif
    set sft_round = sft_round + 1
    call ShowUnit(sft_foe[i], true)
    if sft_seen[i] then
        call PauseUnit(sft_hero[i], false)
    endif
    call TimerStart(CreateTimer(), 1.0, false, function Sft_Order)
endfunction

function Sft_Hero takes integer i, integer id, integer abil, string order, integer foe, real gap, boolean seen returns nothing
    local real x = -2400.0 + 800.0 * i
    set sft_hero[i] = CreateUnit(Player(0), id, x, -200.0, 270.0)
    set sft_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), foe, x, -200.0 - gap, 90.0)
    set sft_order[i] = order
    set sft_seen[i] = seen
    call SetHeroLevel(sft_hero[i], 3, false)
    call SelectHeroSkill(sft_hero[i], abil)
    call SetUnitState(sft_hero[i], UNIT_STATE_MANA, 200.0)
    call SetUnitInvulnerable(sft_hero[i], true)
    call SetUnitAcquireRange(sft_hero[i], 0.0)
    call PauseUnit(sft_hero[i], true)
    call PauseUnit(sft_foe[i], true)
    call ShowUnit(sft_foe[i], false)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set sft_clock = CreateTimer()
    call Sft_Hero(0, 'Hmkg', 'AHtb', "thunderbolt", 'hfoo', 900.0, false)
    call Sft_Hero(1, 'Hmkg', 'AHtb', "attack", 'hfoo', 900.0, false)
    call Sft_Hero(2, 'Hmkg', 'AHtb', "thunderbolt", 'hfoo', 300.0, true)
    call Sft_Hero(3, 'Hpal', 'AHhb', "holybolt", 'ugho', 900.0, false)
    call Sft_Hero(4, 'Hpal', 'AHhb', "holybolt", 'ugho', 300.0, true)
    call Sft_Hero(5, 'Nbrn', 'ANdr', "drain", 'hfoo', 900.0, false)
    call Sft_Hero(6, 'Nbrn', 'ANdr', "drain", 'hfoo', 300.0, true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function Sft_Spell)
    call TimerStart(CreateTimer(), 3.0, true, function Sft_Round)
endfunction
