//===========================================================================
// PROBE (issue #1743): whether Neutral Hostile, which has no ordinary terrain sight, takes a script's unit-target
// spell order at an enemy, near and far. Each round orders a Neutral Hostile Kobold Geomancer ("slow") by script at a
// Footman of player 0: 200 away with Slow's autocast on and the Footman paused, then with autocast off ("slowoff" at
// 1 s), then with the Footman not paused, then 1000 and 3000 away (past any creep's sight). A last round orders a
// Footman of player 1 to "attack" a Footman of player 0 3000 away, the fogged control for a player that has sight.
// From round 6 on it is noon, as in unit-creep-spells.j (creeps sleep at night and refuse orders): the Footman east
// of the caster 200 away (invulnerable), 200 (vulnerable), 1000 and 3000. Each round also logs the time of day and
// UnitIsSleeping of the caster.
// The casters are never paused: a paused unit's "stunned" order outlasts PauseUnit false within the same call and
// refuses the order. Logged per round: the order's result, the current order, and the target's visibility, fog and
// mask for the caster's owner at the order, then 2 s later the current order and the distance left, and every spell
// event.
// Run: tools/oww.py parity tools/parity/probes/neutral-fogged-target.j --record
//
// globals
//         unit array nft_c
//         unit array nft_t
//         string array nft_order
//         boolean array nft_auto
//         integer nft_round = 0
//         timer nft_clock = null
// endglobals
//===========================================================================
function Nft_Now takes nothing returns string
    return R2SW(TimerGetElapsed(nft_clock), 1, 2)
endfunction

function Nft_Spell takes nothing returns nothing
    call Preload("PROBE spell " + I2S(GetHandleId(GetTriggerEventId())) + " t=" + Nft_Now() + " " + I2S(GetSpellAbilityId()))
endfunction

function Nft_Dist takes integer i returns string
    return I2S(R2I(SquareRoot(Pow(GetUnitX(nft_c[i]) - GetUnitX(nft_t[i]), 2) + Pow(GetUnitY(nft_c[i]) - GetUnitY(nft_t[i]), 2)) + 0.5))
endfunction

function Nft_B takes boolean b returns string
    return I2S(IntegerTertiaryOp(b, 1, 0))
endfunction

function Nft_Round takes nothing returns nothing
    local integer i = nft_round
    local player p
    local boolean ok
    if i > 0 then
        call Preload("PROBE after " + I2S(i - 1) + " t=" + Nft_Now() + " order=" + I2S(GetUnitCurrentOrder(nft_c[i - 1])) + " dist=" + Nft_Dist(i - 1))
        call IssueImmediateOrder(nft_c[i - 1], "stop")
    endif
    if i == 10 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("neutralfog1743.txt")
        return
    endif
    if i == 6 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
        call SetTimeOfDayScale(0.0)
    endif
    set nft_round = i + 1
    set p = GetOwningPlayer(nft_c[i])
    call TimerStart(nft_clock, 1000.0, false, null)
    set ok = IssueTargetOrder(nft_c[i], nft_order[i], nft_t[i])
    call Preload("PROBE round " + I2S(i) + " " + nft_order[i] + " dist=" + Nft_Dist(i) + " ok=" + Nft_B(ok) + " order=" + I2S(GetUnitCurrentOrder(nft_c[i])) + " visible=" + Nft_B(IsUnitVisible(nft_t[i], p)) + " fogged=" + Nft_B(IsUnitFogged(nft_t[i], p)) + " masked=" + Nft_B(IsUnitMasked(nft_t[i], p)) + " tod=" + I2S(R2I(GetFloatGameState(GAME_STATE_TIME_OF_DAY))) + " sleeping=" + Nft_B(UnitIsSleeping(nft_c[i])))
endfunction

function Nft_Pair takes integer i, player owner, integer id, string order, real gap, boolean auto, boolean held returns nothing
    local real x = -2700.0 + 900.0 * i
    local real y = 2000.0
    if i >= 6 then
        set x = -2750.0 + 1100.0 * ModuloInteger(i - 6, 2)
        set y = -2200.0 + 900.0 * ((i - 6) / 2)
    endif
    set nft_c[i] = CreateUnit(owner, id, x, y, 270.0)
    if i >= 6 then
        set nft_t[i] = CreateUnit(Player(0), 'hfoo', x + gap, y, 180.0)
    else
        set nft_t[i] = CreateUnit(Player(0), 'hfoo', x, y - gap, 90.0)
    endif
    set nft_order[i] = order
    set nft_auto[i] = auto
    call BlzSetUnitMaxMana(nft_c[i], 1000)
    call SetUnitState(nft_c[i], UNIT_STATE_MANA, 1000.0)
    if i != 7 then
        call SetUnitInvulnerable(nft_c[i], true)
    endif
    call SetUnitAcquireRange(nft_c[i], 0.0)
    call SetUnitAcquireRange(nft_t[i], 0.0)
    if held then
        call PauseUnit(nft_t[i], true)
    endif
endfunction

function Nft_AutoOff takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 10
        if not nft_auto[i] then
            call IssueImmediateOrder(nft_c[i], "slowoff")
        endif
        set i = i + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    set nft_clock = CreateTimer()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call Nft_Pair(0, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 200.0, true, true)
    call Nft_Pair(1, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 200.0, false, true)
    call Nft_Pair(2, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 200.0, false, false)
    call Nft_Pair(3, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 1000.0, false, false)
    call Nft_Pair(4, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 3000.0, false, false)
    call Nft_Pair(5, Player(1), 'hfoo', "attack", 3000.0, false, false)
    call Nft_Pair(6, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 200.0, false, false)
    call Nft_Pair(7, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 200.0, false, false)
    call Nft_Pair(8, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 1000.0, false, false)
    call Nft_Pair(9, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkog', "slow", 3000.0, false, false)
    call TimerStart(CreateTimer(), 1.0, false, function Nft_AutoOff)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function Nft_Spell)
    call TimerStart(CreateTimer(), 3.0, true, function Nft_Round)
endfunction
