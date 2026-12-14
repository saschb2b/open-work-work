//===========================================================================
// PROBE (issue #1379): which spells fire EVENT_PLAYER_UNIT_SUMMON, how often and when. Five level-6 heroes each cast
// one spell by script from idle, one round every 5 s, 600 apart: Paladin Resurrection over three Footman corpses of
// its own, Blood Mage Phoenix, Death Knight Animate Dead over three enemy Footman corpses, Crypt Lord Locust Swarm
// beside an enemy Footman, Tinker Pocket Factory at a point 200 ahead and its goblins for 15 s. Logged with the seconds
// since the order: the order's result, the caster's SPELL_EFFECT, and each SUMMON with the summoning and the summoned
// unit's type ids.
// Run: tools/oww.py parity tools/parity/probes/summon-events.j --record
//
// globals
//         unit array sme_hero
//         string array sme_order
//         integer sme_round = 0
//         timer sme_clock = null
// endglobals
//===========================================================================
function Sme_Now takes nothing returns string
    return R2SW(TimerGetElapsed(sme_clock), 1, 2)
endfunction

function Sme_Summon takes nothing returns nothing
    call Preload("PROBE summon t=" + Sme_Now() + " by=" + UnitId2String(GetUnitTypeId(GetSummoningUnit())) + " unit=" + UnitId2String(GetUnitTypeId(GetSummonedUnit())))
endfunction

function Sme_Effect takes nothing returns nothing
    call Preload("PROBE effect t=" + Sme_Now() + " " + I2S(GetSpellAbilityId()))
endfunction

function Sme_Round takes nothing returns nothing
    local integer i = sme_round
    local boolean ok
    // Two quiet rounds after the factory: its Clockwerk Goblins come every 5 s (ANsy DataA1).
    if i == 5 or i == 6 then
        set sme_round = sme_round + 1
        return
    endif
    if i == 7 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("summonevents1379.txt")
        return
    endif
    set sme_round = sme_round + 1
    call TimerStart(sme_clock, 1000.0, false, null)
    if i == 4 then
        set ok = IssuePointOrder(sme_hero[i], sme_order[i], GetUnitX(sme_hero[i]), GetUnitY(sme_hero[i]) - 200.0)
    else
        set ok = IssueImmediateOrder(sme_hero[i], sme_order[i])
    endif
    call Preload("PROBE round " + sme_order[i] + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)))
endfunction

function Sme_Corpses takes player p, real x, real y returns nothing
    local integer n = 0
    loop
        exitwhen n == 3
        call KillUnit(CreateUnit(p, 'hfoo', x - 100.0 + 100.0 * n, y - 150.0, 90.0))
        set n = n + 1
    endloop
endfunction

function Sme_Hero takes integer i, integer id, integer abil, string order returns nothing
    local real x = -1200.0 + 600.0 * i
    set sme_hero[i] = CreateUnit(Player(0), id, x, -200.0, 270.0)
    set sme_order[i] = order
    call SetHeroLevel(sme_hero[i], 6, false)
    call SelectHeroSkill(sme_hero[i], abil)
    call SetUnitState(sme_hero[i], UNIT_STATE_MANA, 1000.0)
    call SetUnitInvulnerable(sme_hero[i], true)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger e = CreateTrigger()
    local unit foe
    call PreloadGenClear()
    call PreloadGenStart()
    set sme_clock = CreateTimer()
    call Sme_Hero(0, 'Hpal', 'AHre', "resurrection")
    call Sme_Hero(1, 'Hblm', 'AHpx', "summonphoenix")
    call Sme_Hero(2, 'Udea', 'AUan', "animatedead")
    call Sme_Hero(3, 'Ucrl', 'AUls', "locustswarm")
    call Sme_Hero(4, 'Ntin', 'ANsy', "summonfactory")
    call Sme_Corpses(Player(0), -1200.0, -200.0)
    call Sme_Corpses(Player(PLAYER_NEUTRAL_AGGRESSIVE), 0.0, -200.0)
    set foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 600.0, -450.0, 90.0)
    call PauseUnit(foe, true)
    call SetUnitInvulnerable(foe, true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerAddAction(t, function Sme_Summon)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(e, function Sme_Effect)
    call TimerStart(CreateTimer(), 5.0, true, function Sme_Round)
endfunction
