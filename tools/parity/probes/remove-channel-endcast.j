//===========================================================================
// PROBE (issue #1388): RemoveUnit on a channelling hero. Three heroes, one round each 4 s apart, are ordered by
// script to channel: the Archmage's Blizzard at a point, the Dark Ranger's Life Drain at a paused enemy Footman
// 300 away, the Keeper of the Grove's Tranquility (no target). 2 s into the round, with the channel running, the
// hero is removed. Logged with the seconds since the order: every spell event (CHANNEL, CAST, EFFECT, FINISH,
// ENDCAST) with its ability, its target unit and point, the trigger unit's type and current order, and one line
// before and one after the RemoveUnit call, so an event the call fires at once lands between them.
// 1.29.2 fires ENDCAST at the removal; the engine fired none.
// Run: tools/oww.py parity tools/parity/probes/remove-channel-endcast.j --record
//
// globals
//         unit array rce_hero
//         string array rce_order
//         integer rce_tick = 0
//         unit rce_foe = null
//         timer rce_clock = null
// endglobals
//===========================================================================
function Rce_Now takes nothing returns string
    return R2SW(TimerGetElapsed(rce_clock), 1, 2)
endfunction

function Rce_Spell takes string what returns nothing
    local string target = "none"
    local unit u = GetTriggerUnit()
    local string who = "null"
    if GetSpellTargetUnit() != null then
        set target = UnitId2String(GetUnitTypeId(GetSpellTargetUnit()))
    endif
    if u != null then
        set who = UnitId2String(GetUnitTypeId(u)) + " order=" + I2S(GetUnitCurrentOrder(u))
    endif
    call Preload("PROBE " + what + " t=" + Rce_Now() + " " + I2S(GetSpellAbilityId()) + " target=" + target + " x=" + I2S(R2I(GetSpellTargetX())) + " y=" + I2S(R2I(GetSpellTargetY())) + " unit=" + who)
    set u = null
endfunction

function Rce_Channel takes nothing returns nothing
    call Rce_Spell("channel")
endfunction

function Rce_Cast takes nothing returns nothing
    call Rce_Spell("cast")
endfunction

function Rce_Effect takes nothing returns nothing
    call Rce_Spell("effect")
endfunction

function Rce_Finish takes nothing returns nothing
    call Rce_Spell("finish")
endfunction

function Rce_EndCast takes nothing returns nothing
    call Rce_Spell("endcast")
endfunction

function Rce_Order takes integer i returns nothing
    local boolean ok
    local real x = GetUnitX(rce_hero[i])
    local real y = GetUnitY(rce_hero[i])
    call TimerStart(rce_clock, 1000.0, false, null)
    if i == 0 then
        set ok = IssuePointOrder(rce_hero[i], rce_order[i], x, y - 400.0)
    elseif i == 1 then
        call ShowUnit(rce_foe, true)
        set ok = IssueTargetOrder(rce_hero[i], rce_order[i], rce_foe)
    else
        set ok = IssueImmediateOrder(rce_hero[i], rce_order[i])
    endif
    call Preload("PROBE round " + rce_order[i] + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " order=" + I2S(GetUnitCurrentOrder(rce_hero[i])))
endfunction

function Rce_Remove takes integer i returns nothing
    call Preload("PROBE remove-before t=" + Rce_Now() + " order=" + I2S(GetUnitCurrentOrder(rce_hero[i])))
    call RemoveUnit(rce_hero[i])
    call Preload("PROBE remove-after t=" + Rce_Now())
endfunction

// Ticks 2 s apart: even ticks order a hero, odd ticks remove it.
function Rce_Tick takes nothing returns nothing
    local integer i = rce_tick / 2
    if i == 3 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("removechannel1388.txt")
        return
    endif
    if ModuloInteger(rce_tick, 2) == 0 then
        call Rce_Order(i)
    else
        call Rce_Remove(i)
    endif
    set rce_tick = rce_tick + 1
endfunction

function Rce_Hero takes integer i, integer id, integer abil, string order returns nothing
    set rce_hero[i] = CreateUnit(Player(0), id, -1200.0 + 1200.0 * i, 0.0, 270.0)
    set rce_order[i] = order
    call SetHeroLevel(rce_hero[i], 6, false)
    call SelectHeroSkill(rce_hero[i], abil)
    call SetUnitState(rce_hero[i], UNIT_STATE_MANA, 1000.0)
    call SetUnitInvulnerable(rce_hero[i], true)
endfunction

function Rce_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set rce_clock = CreateTimer()
    call Rce_Hero(0, 'Hamg', 'AHbz', "blizzard")
    call Rce_Hero(1, 'Nbrn', 'ANdr', "drain")
    call Rce_Hero(2, 'Ekee', 'AEtq', "tranquility")
    set rce_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 0.0, -300.0, 90.0)
    call PauseUnit(rce_foe, true)
    // Hidden until its round, so no hero attacks it on its own before its order.
    call ShowUnit(rce_foe, false)
    call Rce_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Rce_Channel)
    call Rce_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Rce_Cast)
    call Rce_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Rce_Effect)
    call Rce_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Rce_Finish)
    call Rce_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Rce_EndCast)
    call TimerStart(CreateTimer(), 2.0, true, function Rce_Tick)
endfunction
