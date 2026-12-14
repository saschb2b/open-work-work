//===========================================================================
// PROBE (issue #1657): GetSpellTargetUnit in the spell events of a spell with no unit target. Four rounds 3 s apart,
// each ordered by script: a Mountain King's Thunder Clap, a Paladin's Divine Shield (a no-target spell with an
// unorder), a Mountain King's Avatar and an Archmage's Blizzard at a point. Every spell event (CHANNEL, CAST, EFFECT,
// FINISH, ENDCAST) logs tgt=1 for the caster, 0 for null, 2 for another unit, and the target point it reads.
// 1.29.2 named the caster for Thunder Clap on all five; the engine named null.
// Run: tools/oww.py parity tools/parity/probes/spell-target-self.j --record
//
// globals
//         unit array sts_hero
//         integer sts_tick = 0
// endglobals
//===========================================================================
function Sts_Spell takes string what returns nothing
    local unit t = GetSpellTargetUnit()
    local integer id = 2
    if t == null then
        set id = 0
    elseif t == GetTriggerUnit() then
        set id = 1
    endif
    call Preload("PROBE " + what + " abil=" + I2S(GetSpellAbilityId()) + " tgt=" + I2S(id) + " xy=" + I2S(R2I(GetSpellTargetX())) + "," + I2S(R2I(GetSpellTargetY())))
    set t = null
endfunction

function Sts_Channel takes nothing returns nothing
    call Sts_Spell("channel")
endfunction

function Sts_Cast takes nothing returns nothing
    call Sts_Spell("cast")
endfunction

function Sts_Effect takes nothing returns nothing
    call Sts_Spell("effect")
endfunction

function Sts_Finish takes nothing returns nothing
    call Sts_Spell("finish")
endfunction

function Sts_EndCast takes nothing returns nothing
    call Sts_Spell("endcast")
endfunction

function Sts_Order takes integer i returns nothing
    local boolean ok
    if i == 0 then
        set ok = IssueImmediateOrder(sts_hero[i], "thunderclap")
    elseif i == 1 then
        set ok = IssueImmediateOrder(sts_hero[i], "divineshield")
    elseif i == 2 then
        set ok = IssueImmediateOrder(sts_hero[i], "avatar")
    else
        set ok = IssuePointOrder(sts_hero[i], "blizzard", GetUnitX(sts_hero[i]), GetUnitY(sts_hero[i]) - 400.0)
    endif
    call Preload("PROBE round " + I2S(i) + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)))
endfunction

// Ticks 0.5 s apart: every 6th orders a round, the 34th ends, 5 s after Blizzard's order (it channels 6 s; its end may not show).
function Sts_Tick takes nothing returns nothing
    if sts_tick == 34 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("spelltargetself1657.txt")
        return
    endif
    if ModuloInteger(sts_tick, 6) == 0 and sts_tick < 24 then
        call Sts_Order(sts_tick / 6)
    endif
    set sts_tick = sts_tick + 1
endfunction

function Sts_Hero takes integer i, integer id, integer abil returns nothing
    set sts_hero[i] = CreateUnit(Player(0), id, -2400.0 + 1600.0 * i, 0.0, 270.0)
    call SetHeroLevel(sts_hero[i], 6, false)
    call SelectHeroSkill(sts_hero[i], abil)
    call SetUnitState(sts_hero[i], UNIT_STATE_MANA, 1000.0)
endfunction

function Sts_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Sts_Hero(0, 'Hmkg', 'AHtc')
    call Sts_Hero(1, 'Hpal', 'AHds')
    call Sts_Hero(2, 'Hmkg', 'AHav')
    call Sts_Hero(3, 'Hamg', 'AHbz')
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Sts_Channel)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Sts_Cast)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Sts_Effect)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Sts_Finish)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Sts_EndCast)
    call TimerStart(CreateTimer(), 0.5, true, function Sts_Tick)
endfunction
