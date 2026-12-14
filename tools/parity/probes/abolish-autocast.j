//===========================================================================
// PROBE: whom 1.29.2's Dryad casts Abolish Magic on by itself (#2270). On (4)LostTemple eight player-0 Dryads with
// Abolish Magic researched (without Resi every order is refused), its autocast as the type has it (on), 1000 mana and
// free to move, each 300 from what it might dispel; every other unit held (holdposition). Scenes: 0 a player-1 Water
// Elemental marked summoned (UnitAddType); 1 one with a 60 s timed life (UnitApplyTimedLife); 2 a player-1 Footman a
// player-1 Priest gives Inner Fire at 0.5 s; 3 a player-0 Footman a player-1 Sorceress slows at 0.5 s; 4 a player-1
// Footman with nothing on it; 5 and 6 as 0 and 1, the Dryad ordered "autodispel" at it at 1 s; 7 a Water Elemental a
// player-1 Archmage 450 away summons at 0.5 s (held once summoned). Logged: each Abolish Magic effect (scene, time in
// 0.1 s ticks, whether its target is the scene's) and each scene's target's life every 2 s, until 12 s.
// `python3 tools/oww.py parity tools/parity/probes/abolish-autocast.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer aa_tick = 0
//     unit array aa_d
//     unit array aa_t
//     unit array aa_c
// endglobals
//===========================================================================
function AA_Put takes unit u, real x, real y returns unit
    call SetUnitPathing(u, false)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call IssueImmediateOrder(u, "holdposition")
    return u
endfunction

function AA_Effect takes nothing returns nothing
    local integer s = 0
    loop
        exitwhen s >= 8
        if aa_d[s] == GetTriggerUnit() then
            call Preload("PROBE s" + I2S(s) + " effect t=" + I2S(aa_tick) + " own=" + I2S(IntegerTertiaryOp(GetSpellTargetUnit() == aa_t[s], 1, 0)))
        endif
        set s = s + 1
    endloop
endfunction

function AA_Tick takes nothing returns nothing
    local integer s = 0
    set aa_tick = aa_tick + 1
    if aa_tick == 10 then
        call Preload("PROBE s5 order=" + I2S(IntegerTertiaryOp(IssueTargetOrder(aa_d[5], "autodispel", aa_t[5]), 1, 0)))
        call Preload("PROBE s6 order=" + I2S(IntegerTertiaryOp(IssueTargetOrder(aa_d[6], "autodispel", aa_t[6]), 1, 0)))
    endif
    if aa_tick == 5 then
        call Preload("PROBE s7 summon=" + I2S(IntegerTertiaryOp(IssueImmediateOrder(aa_c[7], "waterelemental"), 1, 0)))
        call Preload("PROBE s2 innerfire=" + I2S(IntegerTertiaryOp(IssueTargetOrder(aa_c[2], "innerfire", aa_t[2]), 1, 0)))
        call Preload("PROBE s3 slow=" + I2S(IntegerTertiaryOp(IssueTargetOrder(aa_c[3], "slow", aa_t[3]), 1, 0)))
    endif
    if ModuloInteger(aa_tick, 20) == 0 then
        loop
            exitwhen s >= 8
            call Preload("PROBE s" + I2S(s) + " t=" + I2S(aa_tick) + " life=" + I2S(R2I(GetWidgetLife(aa_t[s]) + 0.5)) + " Binf=" + I2S(GetUnitAbilityLevel(aa_t[s], 'Binf')) + " Bslo=" + I2S(GetUnitAbilityLevel(aa_t[s], 'Bslo')))
            set s = s + 1
        endloop
    endif
    if aa_tick >= 120 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("abolish-autocast.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function AA_Summoned takes nothing returns nothing
    if GetSummoningUnit() == aa_c[7] then
        set aa_t[7] = AA_Put(GetSummonedUnit(), GetUnitX(GetSummonedUnit()), GetUnitY(GetSummonedUnit()))
        call Preload("PROBE s7 summoned d=" + I2S(R2I(SquareRoot((GetUnitX(aa_t[7]) - GetUnitX(aa_d[7])) * (GetUnitX(aa_t[7]) - GetUnitX(aa_d[7])) + (GetUnitY(aa_t[7]) - GetUnitY(aa_d[7])) * (GetUnitY(aa_t[7]) - GetUnitY(aa_d[7]))))))
    endif
endfunction

function AA_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AA_Scene takes integer s, real x, real y returns nothing
    set aa_d[s] = CreateUnit(Player(0), 'edry', x, y, 0.0)
    call BlzSetUnitMaxMana(aa_d[s], 1000)
    call SetUnitState(aa_d[s], UNIT_STATE_MANA, 1000.0)
    if s <= 1 or s >= 5 then
        set aa_t[s] = AA_Put(CreateUnit(Player(1), 'hwat', x + 300.0, y, 180.0), x + 300.0, y)
        if s == 0 or s == 5 then
            call UnitAddType(aa_t[s], UNIT_TYPE_SUMMONED)
        else
            call UnitApplyTimedLife(aa_t[s], 'BTLF', 60.0)
        endif
    elseif s == 3 then
        set aa_t[s] = AA_Put(CreateUnit(Player(0), 'hfoo', x + 300.0, y, 180.0), x + 300.0, y)
    else
        set aa_t[s] = AA_Put(CreateUnit(Player(1), 'hfoo', x + 300.0, y, 180.0), x + 300.0, y)
    endif
    if s == 7 then
        call RemoveUnit(aa_t[s])
        set aa_t[s] = null
        set aa_c[s] = AA_Put(CreateUnit(Player(1), 'Hamg', x + 450.0, y, 180.0), x + 450.0, y)
        call SelectHeroSkill(aa_c[s], 'AHwe')
        call SetUnitState(aa_c[s], UNIT_STATE_MANA, 1000.0)
    elseif s == 2 then
        set aa_c[s] = AA_Put(CreateUnit(Player(1), 'hmpr', x + 450.0, y + 150.0, 180.0), x + 450.0, y + 150.0)
        call IssueImmediateOrder(aa_c[s], "innerfireoff")
    elseif s == 3 then
        set aa_c[s] = AA_Put(CreateUnit(Player(1), 'hsor', x + 450.0, y + 150.0, 180.0), x + 450.0, y + 150.0)
        call IssueImmediateOrder(aa_c[s], "slowoff")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function AA_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0), 'Resi', 1)
    call SetPlayerTechResearched(Player(1), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(1), 'Rhst', 2)
    call AA_Scene(0, -2600.0, -2400.0)
    call AA_Scene(1, -500.0, -2400.0)
    call AA_Scene(2, 1600.0, -2400.0)
    call AA_Scene(3, -2600.0, -600.0)
    call AA_Scene(4, 1600.0, -600.0)
    call AA_Scene(5, -2600.0, 1200.0)
    call AA_Scene(6, 1600.0, 1200.0)
    call AA_Scene(7, -500.0, 1200.0)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerAddAction(t, function AA_Summoned)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function AA_Effect)
    call TimerStart(CreateTimer(), 0.1, true, function AA_Tick)
endfunction
