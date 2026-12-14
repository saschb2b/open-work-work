//===========================================================================
// PROBE (issue #1485): GetSpellTargetX/Y and GetSpellTargetLoc for a spell ordered at a unit. Three rounds 4 s
// apart, each ordered by script: a Mountain King's Storm Bolt at a paused Footman 400 away, the same at a Footman
// walking east across his front, and a Dark Ranger's Life Drain at a paused Footman 300 away, stopped 1.5 s in. Every
// spell event (CHANNEL, CAST, EFFECT, FINISH, ENDCAST) logs the target point it reads, the location's, and the target
// unit's own position, with the seconds since the order. 1.29.2 read x=48 y=-336 for Life Drain at a Footman made
// at (0, -300); the engine read 0, 0.
// Run: tools/oww.py parity tools/parity/probes/spell-target-xy.j --record
//
// globals
//         unit array stx_hero
//         unit array stx_foe
//         integer stx_tick = 0
//         timer stx_clock = null
// endglobals
//===========================================================================
function Stx_Spell takes string what returns nothing
    local unit t = GetSpellTargetUnit()
    local location l = GetSpellTargetLoc()
    local string at = "unit=none"
    if t != null then
        set at = "unit=" + I2S(R2I(GetUnitX(t))) + "," + I2S(R2I(GetUnitY(t)))
    endif
    call Preload("PROBE " + what + " t=" + R2SW(TimerGetElapsed(stx_clock), 1, 2) + " xy=" + I2S(R2I(GetSpellTargetX())) + "," + I2S(R2I(GetSpellTargetY())) + " loc=" + I2S(R2I(GetLocationX(l))) + "," + I2S(R2I(GetLocationY(l))) + " " + at)
    call RemoveLocation(l)
    set l = null
    set t = null
endfunction

function Stx_Channel takes nothing returns nothing
    call Stx_Spell("channel")
endfunction

function Stx_Cast takes nothing returns nothing
    call Stx_Spell("cast")
endfunction

function Stx_Effect takes nothing returns nothing
    call Stx_Spell("effect")
endfunction

function Stx_Finish takes nothing returns nothing
    call Stx_Spell("finish")
endfunction

function Stx_EndCast takes nothing returns nothing
    call Stx_Spell("endcast")
endfunction

function Stx_Order takes integer i returns nothing
    local boolean ok
    call ShowUnit(stx_foe[i], true)
    if i == 1 then
        call PauseUnit(stx_foe[i], false)
        call IssuePointOrder(stx_foe[i], "move", GetUnitX(stx_foe[i]) + 2000.0, GetUnitY(stx_foe[i]))
    endif
    call TimerStart(stx_clock, 1000.0, false, null)
    if i == 2 then
        set ok = IssueTargetOrder(stx_hero[i], "drain", stx_foe[i])
    else
        set ok = IssueTargetOrder(stx_hero[i], "thunderbolt", stx_foe[i])
    endif
    call Preload("PROBE round " + I2S(i) + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " foe=" + I2S(R2I(GetUnitX(stx_foe[i]))) + "," + I2S(R2I(GetUnitY(stx_foe[i]))))
endfunction

// Ticks 0.5 s apart: every 8th orders a round, the 3rd after round 2's order stops the drain, the 24th ends.
function Stx_Tick takes nothing returns nothing
    if stx_tick == 24 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("spelltargetxy1485.txt")
        return
    endif
    if ModuloInteger(stx_tick, 8) == 0 then
        call Stx_Order(stx_tick / 8)
    elseif stx_tick == 19 then
        call Preload("PROBE stop t=" + R2SW(TimerGetElapsed(stx_clock), 1, 2))
        call IssueImmediateOrder(stx_hero[2], "stop")
    endif
    set stx_tick = stx_tick + 1
endfunction

function Stx_Round takes integer i, integer id, integer abil, real gap returns nothing
    local real x = -1600.0 + 1600.0 * i
    set stx_hero[i] = CreateUnit(Player(0), id, x, 0.0, 270.0)
    call SetHeroLevel(stx_hero[i], 6, false)
    call SelectHeroSkill(stx_hero[i], abil)
    call SetUnitState(stx_hero[i], UNIT_STATE_MANA, 1000.0)
    call SetUnitInvulnerable(stx_hero[i], true)
    set stx_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', x, -gap, 90.0)
    call PauseUnit(stx_foe[i], true)
    // Hidden until its round, so no hero attacks it on its own before its order.
    call ShowUnit(stx_foe[i], false)
endfunction

function Stx_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set stx_clock = CreateTimer()
    call Stx_Round(0, 'Hmkg', 'AHtb', 400.0)
    call Stx_Round(1, 'Hmkg', 'AHtb', 400.0)
    call Stx_Round(2, 'Nbrn', 'ANdr', 300.0)
    call Stx_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Stx_Channel)
    call Stx_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Stx_Cast)
    call Stx_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Stx_Effect)
    call Stx_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Stx_Finish)
    call Stx_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Stx_EndCast)
    call TimerStart(CreateTimer(), 0.5, true, function Stx_Tick)
endfunction
