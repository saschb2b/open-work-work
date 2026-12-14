//===========================================================================
// PROBE (issue #1380): the spell events of an arrow ordered at a unit. Four heroes each learn their arrow (Priestess
// of the Moon's Searing Arrows "flamingarrowstarg", Dark Ranger's Black Arrow "blackarrow", Naga Sea Witch's Frost
// Arrows "coldarrowstarg", Firelord's Incinerate "incineratearrow") and, one round each 3 s apart, are ordered by
// script at a paused enemy Footman 250 away (the last round: 900, out of range), shown only for its round, after
// which its hero stops. Logged with the seconds since the order: the order's result, every
// spell event (CHANNEL, CAST, EFFECT, FINISH, ENDCAST) with its ability and target, the caster's mana at it, and each
// damage the Footman takes. 1.29.2 fires all five events; the engine fired none.
// Run: tools/oww.py parity tools/parity/probes/arrow-spell-events.j --record
//
// globals
//         unit array ase_hero
//         unit array ase_foe
//         integer array ase_code
//         string array ase_order
//         integer ase_round = 0
//         timer ase_clock = null
// endglobals
//===========================================================================
function Ase_Now takes nothing returns string
    return R2SW(TimerGetElapsed(ase_clock), 1, 2)
endfunction

function Ase_Spell takes string what returns nothing
    local string target = "none"
    if GetSpellTargetUnit() != null then
        set target = UnitId2String(GetUnitTypeId(GetSpellTargetUnit()))
    endif
    call Preload("PROBE " + what + " t=" + Ase_Now() + " " + I2S(GetSpellAbilityId()) + " target=" + target + " mana=" + I2S(R2I(GetUnitState(GetTriggerUnit(), UNIT_STATE_MANA))))
endfunction

function Ase_Channel takes nothing returns nothing
    call Ase_Spell("channel")
endfunction

function Ase_Cast takes nothing returns nothing
    call Ase_Spell("cast")
endfunction

function Ase_Effect takes nothing returns nothing
    call Ase_Spell("effect")
endfunction

function Ase_Finish takes nothing returns nothing
    call Ase_Spell("finish")
endfunction

function Ase_EndCast takes nothing returns nothing
    call Ase_Spell("endcast")
endfunction

function Ase_Damaged takes nothing returns nothing
    call Preload("PROBE damage t=" + Ase_Now() + " amount=" + I2S(R2I(GetEventDamage() + 0.5)))
endfunction

function Ase_Round takes nothing returns nothing
    local integer i = ase_round
    local boolean ok
    if i > 0 then
        call ShowUnit(ase_foe[i - 1], false)
        call IssueImmediateOrder(ase_hero[i - 1], "stop")
    endif
    if i == 5 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("arrowspell1380.txt")
        return
    endif
    set ase_round = ase_round + 1
    call ShowUnit(ase_foe[i], true)
    call TimerStart(ase_clock, 1000.0, false, null)
    set ok = IssueTargetOrder(ase_hero[i], ase_order[i], ase_foe[i])
    call Preload("PROBE round " + ase_order[i] + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " order=" + I2S(GetUnitCurrentOrder(ase_hero[i])) + " mana=" + I2S(R2I(GetUnitState(ase_hero[i], UNIT_STATE_MANA))))
endfunction

function Ase_Hero takes integer i, integer id, integer abil, string order, real gap returns nothing
    local real x = -1600.0 + 800.0 * i
    local trigger t = CreateTrigger()
    set ase_hero[i] = CreateUnit(Player(0), id, x, -200.0, 270.0)
    set ase_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', x, -200.0 - gap, 90.0)
    set ase_code[i] = abil
    set ase_order[i] = order
    call SelectHeroSkill(ase_hero[i], abil)
    call SetUnitState(ase_hero[i], UNIT_STATE_MANA, 200.0)
    call PauseUnit(ase_foe[i], true)
    // Hidden until its round, so no hero attacks a Footman on its own before its order.
    call ShowUnit(ase_foe[i], false)
    call SetUnitInvulnerable(ase_hero[i], true)
    call TriggerRegisterUnitEvent(t, ase_foe[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Ase_Damaged)
endfunction

function Ase_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set ase_clock = CreateTimer()
    call Ase_Hero(0, 'Emoo', 'AHfa', "flamingarrowstarg", 250.0)
    call Ase_Hero(1, 'Nbrn', 'ANba', "blackarrow", 250.0)
    call Ase_Hero(2, 'Nngs', 'ANfa', "coldarrowstarg", 250.0)
    call Ase_Hero(3, 'Nfir', 'ANia', "incineratearrow", 250.0)
    call Ase_Hero(4, 'Emoo', 'AHfa', "flamingarrowstarg", 900.0)
    call Ase_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Ase_Channel)
    call Ase_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Ase_Cast)
    call Ase_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Ase_Effect)
    call Ase_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Ase_Finish)
    call Ase_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Ase_EndCast)
    call TimerStart(CreateTimer(), 3.0, true, function Ase_Round)
endfunction
