//===========================================================================
// PROBE (issue #2220): a script's Possession order for a Banshee. Each scene is player 0's Banshee (`uban`) made by
// CreateUnit with 500 mana set, its target a Footman 150 east. Scenes: Banshee Adept Training (Ruba) at 2 with the
// Footman of player 2 (an empty slot), Ruba 2 with a Neutral Hostile Footman, then Ruba at 0 with player 2's Footman
// (that Banshee belongs to player 1, so Ruba stays 0 for it). Logged at the order: its result, the current order, the
// Banshee's Apos level, mana and max mana; 5 s later the Footman's owner and whether the Banshee still exists. The
// controls for an empty slot as an enemy: a Mountain King's Storm Bolt ordered at player 2's Footman (with
// IsUnitEnemy), and a Footman of player 0 with its own acquisition 200 from another of player 2's, logged 5 s later.
// #2285: sample the King's order and x and the target's life every 0.5 s starting at 0.5 s. Setting acquisition
// to zero leaves both units free to attack. An acquired attack reads as order 0.
// Run: tools/oww.py parity tools/parity/probes/possession-order.j --record
//
// globals
//         unit array pso_c
//         unit array pso_t
//         integer pso_n = 0
//         unit pso_mk = null
//         unit pso_bolt = null
//         unit pso_guard = null
//         unit pso_prey = null
// endglobals
//===========================================================================
function Pso_B takes boolean b returns string
    return I2S(IntegerTertiaryOp(b, 1, 0))
endfunction

function Pso_Add takes player owner, player foe returns nothing
    local real x = -2400.0 + 900.0 * pso_n
    set pso_c[pso_n] = CreateUnit(owner, 'uban', x, -200.0, 0.0)
    set pso_t[pso_n] = CreateUnit(foe, 'hfoo', x + 150.0, -200.0, 180.0)
    call SetUnitState(pso_c[pso_n], UNIT_STATE_MANA, 500.0)
    call SetUnitAcquireRange(pso_c[pso_n], 0.0)
    call SetUnitAcquireRange(pso_t[pso_n], 0.0)
    set pso_n = pso_n + 1
endfunction

function Pso_Sample takes nothing returns nothing
    call Preload("PROBE sample order=" + I2S(GetUnitCurrentOrder(pso_mk)) + " life=" + I2S(R2I(GetWidgetLife(pso_bolt))) + " x=" + I2S(R2I(GetUnitX(pso_mk))))
endfunction

function Pso_Order takes nothing returns nothing
    local integer i = 0
    local boolean ok
    loop
        exitwhen i >= pso_n
        set ok = IssueTargetOrder(pso_c[i], "possession", pso_t[i])
        call Preload("PROBE order " + I2S(i) + " ok=" + Pso_B(ok) + " order=" + I2S(GetUnitCurrentOrder(pso_c[i])) + " apos=" + I2S(GetUnitAbilityLevel(pso_c[i], 'Apos')) + " mana=" + I2S(R2I(GetUnitState(pso_c[i], UNIT_STATE_MANA))) + " max=" + I2S(R2I(GetUnitState(pso_c[i], UNIT_STATE_MAX_MANA))))
        set i = i + 1
    endloop
    set ok = IssueTargetOrder(pso_mk, "thunderbolt", pso_bolt)
    call Preload("PROBE bolt ok=" + Pso_B(ok) + " order=" + I2S(GetUnitCurrentOrder(pso_mk)) + " enemy=" + Pso_B(IsUnitEnemy(pso_bolt, Player(0))))
endfunction

function Pso_After takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= pso_n
        call Preload("PROBE after " + I2S(i) + " owner=" + I2S(GetPlayerId(GetOwningPlayer(pso_t[i]))) + " banshee=" + Pso_B(GetUnitTypeId(pso_c[i]) != 0))
        set i = i + 1
    endloop
    call Preload("PROBE bolt life=" + I2S(R2I(GetWidgetLife(pso_bolt))) + " guard order=" + I2S(GetUnitCurrentOrder(pso_guard)) + " prey life=" + I2S(R2I(GetWidgetLife(pso_prey))))
    call Preload("PROBE done S end")
    call PreloadGenEnd("possession2220.txt")
endfunction

// Separate an issued point or target order from a hit by the King himself.
function Pso_Issued takes nothing returns nothing
    call Preload("PROBE king issued=" + I2S(GetIssuedOrderId()))
endfunction

function Pso_Hit takes nothing returns nothing
    if GetEventDamageSource() == pso_mk then
        call Preload("PROBE king damage=" + R2SW(GetEventDamage(), 1, 1) + " current=" + I2S(GetUnitCurrentOrder(pso_mk)))
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call Pso_Add(Player(0), Player(2))
    call Pso_Add(Player(0), Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call Pso_Add(Player(1), Player(2))
    set pso_mk = CreateUnit(Player(0), 'Hmkg', 300.0, -1200.0, 0.0)
    call SetHeroLevel(pso_mk, 3, false)
    call SelectHeroSkill(pso_mk, 'AHtb')
    call SetUnitState(pso_mk, UNIT_STATE_MANA, 500.0)
    call SetUnitAcquireRange(pso_mk, 0.0)
    set pso_bolt = CreateUnit(Player(2), 'hfoo', 500.0, -1200.0, 180.0)
    call SetUnitAcquireRange(pso_bolt, 0.0)
    call TriggerRegisterUnitEvent(t, pso_mk, EVENT_UNIT_ISSUED_POINT_ORDER)
    call TriggerRegisterUnitEvent(t, pso_mk, EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerAddAction(t, function Pso_Issued)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, pso_bolt, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Pso_Hit)
    set pso_guard = CreateUnit(Player(0), 'hfoo', 1500.0, -1200.0, 0.0)
    set pso_prey = CreateUnit(Player(2), 'hfoo', 1700.0, -1200.0, 180.0)
    call SetUnitAcquireRange(pso_prey, 0.0)
    call TimerStart(CreateTimer(), 0.5, true, function Pso_Sample)
    call TimerStart(CreateTimer(), 1.0, false, function Pso_Order)
    call TimerStart(CreateTimer(), 6.0, false, function Pso_After)
endfunction
