//===========================================================================
// PROBE (issue #1753): what a devoured unit loses each second. Player 0's Kodo Beast (`okod`) devours a Footman of
// player 1 (acquisition range 0) 100 east at 1 s, ordered by script. Logged every 2 s to 21 s: the Footman's life.
// A second Kodo is ordered at 1 s to devour a level-3 Neutral Hostile Ogre Warrior, which Dev1 refuses below 3: the
// check that an imported table took. A third Kodo devours a Ghoul of player 1, which regenerates only on Blight, so
// its loss is the drain with no regeneration in it. Run on the stock map, then with war3map.w3a setting Adev's DataA
// (Dev1, "max creep level", 5 in the stock table) to 2, then with Advc's (Devour Cargo) DataB (Dev2) set to 2:
// tools/oww.py parity tools/parity/probes/devour-digest.j --record [--import war3map.w3a=FILE]
// 1.29.2: stock Ghoul 340, 330, 320 (5/s); Adev Dev1 2 refuses the Ogre and still drains 5/s; Advc Dev2 2 drains 2/s.
//
// globals
//         unit dg_kodo = null
//         unit dg_meal = null
//         unit dg_kodo2 = null
//         unit dg_ogre = null
//         unit dg_kodo3 = null
//         unit dg_ghoul = null
//         integer dg_tick = 0
// endglobals
//===========================================================================
function Dg_Tick takes nothing returns nothing
    set dg_tick = dg_tick + 1
    if dg_tick == 1 then
        call Preload("PROBE order ok=" + I2S(IntegerTertiaryOp(IssueTargetOrder(dg_kodo, "devour", dg_meal), 1, 0)) + " adev=" + I2S(GetUnitAbilityLevel(dg_kodo, 'Adev')))
        call Preload("PROBE ghoul ok=" + I2S(IntegerTertiaryOp(IssueTargetOrder(dg_kodo3, "devour", dg_ghoul), 1, 0)))
        call Preload("PROBE ogre ok=" + I2S(IntegerTertiaryOp(IssueTargetOrder(dg_kodo2, "devour", dg_ogre), 1, 0)) + " level=" + I2S(GetUnitLevel(dg_ogre)))
    endif
    if ModuloInteger(dg_tick, 2) == 1 then
        call Preload("PROBE t" + I2S(dg_tick) + " life=" + R2SW(GetWidgetLife(dg_meal), 1, 1) + " ghoul=" + R2SW(GetWidgetLife(dg_ghoul), 1, 1))
    endif
    if dg_tick >= 21 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("devour1753.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set dg_kodo = CreateUnit(Player(0), 'okod', -300.0, -200.0, 0.0)
    set dg_meal = CreateUnit(Player(1), 'hfoo', -200.0, -200.0, 180.0)
    call SetUnitAcquireRange(dg_kodo, 0.0)
    call SetUnitAcquireRange(dg_meal, 0.0)
    set dg_kodo2 = CreateUnit(Player(0), 'okod', -300.0, -2200.0, 0.0)
    set dg_ogre = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogr', -200.0, -2200.0, 180.0)
    call SetUnitAcquireRange(dg_kodo2, 0.0)
    call SetUnitAcquireRange(dg_ogre, 0.0)
    set dg_kodo3 = CreateUnit(Player(0), 'okod', 1700.0, -200.0, 0.0)
    set dg_ghoul = CreateUnit(Player(1), 'ugho', 1800.0, -200.0, 180.0)
    call SetUnitAcquireRange(dg_kodo3, 0.0)
    call SetUnitAcquireRange(dg_ghoul, 0.0)
    call TimerStart(CreateTimer(), 1.0, true, function Dg_Tick)
endfunction
