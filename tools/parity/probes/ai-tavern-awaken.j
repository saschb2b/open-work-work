// Retail 1.29.2 probe: does a melee computer awaken its dead Hero at a Tavern (docs/games/warcraft-3/player-ai.md)?
// Splice into a copy of a melee map's war3map.j: these globals go before endglobals, the functions before main, and
// main calls Probe_Start() instead of InitCustomTriggers()/RunInitializationTriggers(). Player 2 must be a computer
// (war3map.w3i player type 2, map flags 0x20 and 0x40 to keep its race). The Tavern goes up beside the Hero where it
// was trained, in the computer's base whichever start it got. Results: CustomMapData/awaken579.txt.
//
// globals
//     timer probe_clock = null
//     string array probe_lines
//     integer probe_n = 0
//     string probe_file = "awaken579.txt"
//     unit probe_hero = null
//     unit probe_guard = null
//     unit probe_tavern = null
//     boolean probe_alive = false
// endglobals

//===========================================================================
// PROBE (issue #579): does a computer awaken its dead Hero at a Tavern? When its first Hero is trained, the computer
// gets 2000 gold and 1000 lumber, loses its Altars and may build no other, and the Hero dies beside a Tavern put up
// next to it, with a Footman of the computer standing there. Logs revivals, Tavern sales and whether the Hero lives.
//===========================================================================
function Probe_B2I takes boolean b returns integer
    if b then
        return 1
    endif
    return 0
endfunction

function Probe_Flush takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= probe_n
        call Preload(probe_lines[i])
        set i = i + 1
    endloop
    call PreloadGenEnd(probe_file)
endfunction

function Probe_Log takes string s returns nothing
    local player p = Player(1)
    local string l = "PROBE t=" + R2S(TimerGetElapsed(probe_clock)) + " " + s + " gold=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)) + " lumber=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER))
    if probe_n < 8000 then
        set probe_lines[probe_n] = l
        set probe_n = probe_n + 1
    endif
    call BJDebugMsg(l)
endfunction

function Probe_IsAltar takes nothing returns boolean
    local integer t = GetUnitTypeId(GetFilterUnit())
    return t == 'halt' or t == 'oalt' or t == 'uaod' or t == 'eate'
endfunction

function Probe_KillEnum takes nothing returns nothing
    call Probe_Log("altar_removed " + GetUnitName(GetEnumUnit()))
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Watch takes nothing returns nothing
    local boolean alive = GetWidgetLife(probe_hero) > 0.405
    if alive != probe_alive then
        set probe_alive = alive
        call Probe_Log("hero_alive=" + I2S(Probe_B2I(alive)) + " x=" + R2S(GetUnitX(probe_hero)) + " y=" + R2S(GetUnitY(probe_hero)) + " life=" + R2S(GetWidgetLife(probe_hero)) + " mana=" + R2S(GetUnitState(probe_hero, UNIT_STATE_MANA)))
    endif
endfunction

function Probe_Kill takes nothing returns nothing
    local group g = CreateGroup()
    local real tx = GetUnitX(probe_hero) + 384.0
    local real ty = GetUnitY(probe_hero)
    call GroupEnumUnitsOfPlayer(g, Player(1), Condition(function Probe_IsAltar))
    call ForGroup(g, function Probe_KillEnum)
    call SetPlayerTechMaxAllowed(Player(1), 'halt', 0)
    call SetPlayerTechMaxAllowed(Player(1), 'oalt', 0)
    call SetPlayerTechMaxAllowed(Player(1), 'uaod', 0)
    call SetPlayerTechMaxAllowed(Player(1), 'eate', 0)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 2000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    set probe_tavern = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', tx, ty, 270.0)
    set probe_guard = CreateUnit(Player(1), 'hfoo', tx + 160.0, ty - 160.0, 90.0)
    call SetUnitPosition(probe_hero, tx + 128.0, ty - 192.0)
    call Probe_Log("kill " + GetUnitName(probe_hero) + " level=" + I2S(GetHeroLevel(probe_hero)) + " tavern=" + GetUnitName(probe_tavern) + " x=" + R2S(GetUnitX(probe_tavern)) + " y=" + R2S(GetUnitY(probe_tavern)))
    call KillUnit(probe_hero)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Watch)
endfunction

function Probe_TrainStart takes nothing returns nothing
    call Probe_Log("train_start " + GetObjectName(GetTrainedUnitType()))
endfunction

function Probe_TrainFinish takes nothing returns nothing
    local unit u = GetTrainedUnit()
    call Probe_Log("train_finish " + GetUnitName(u))
    if IsUnitType(u, UNIT_TYPE_HERO) and probe_hero == null then
        set probe_hero = u
        set probe_alive = true
        call TimerStart(CreateTimer(), 5.0, false, function Probe_Kill)
    endif
endfunction

function Probe_ConstructStart takes nothing returns nothing
    call Probe_Log("construct_start " + GetUnitName(GetConstructingStructure()))
endfunction

function Probe_ReviveStart takes nothing returns nothing
    call Probe_Log("revive_start " + GetUnitName(GetRevivingUnit()))
endfunction

function Probe_ReviveFinish takes nothing returns nothing
    call Probe_Log("revive_finish " + GetUnitName(GetRevivingUnit()) + " x=" + R2S(GetUnitX(GetRevivingUnit())) + " y=" + R2S(GetUnitY(GetRevivingUnit())))
endfunction

function Probe_Sell takes nothing returns nothing
    call Probe_Log("sell " + GetUnitName(GetSoldUnit()) + " by=" + GetUnitName(GetSellingUnit()) + " to=" + GetPlayerName(GetOwningPlayer(GetSoldUnit())))
endfunction

function Probe_Issued takes nothing returns nothing
    if GetTriggerUnit() == probe_guard or GetOrderTargetUnit() == probe_tavern then
        call Probe_Log("order " + GetUnitName(GetTriggerUnit()) + " id=" + I2S(GetIssuedOrderId()) + " " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function Probe_Sample takes nothing returns nothing
    call Probe_Log("sample hero_alive=" + I2S(Probe_B2I(probe_alive)))
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local player p = Player(1)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call MeleeStartingAI()
    call Probe_Log("init computer=" + I2S(Probe_B2I(GetPlayerController(p) == MAP_CONTROL_COMPUTER)) + " human=" + I2S(Probe_B2I(GetPlayerRace(p) == RACE_HUMAN)))
    call Probe_Event(p, EVENT_PLAYER_UNIT_TRAIN_START, function Probe_TrainStart)
    call Probe_Event(p, EVENT_PLAYER_UNIT_TRAIN_FINISH, function Probe_TrainFinish)
    call Probe_Event(p, EVENT_PLAYER_UNIT_CONSTRUCT_START, function Probe_ConstructStart)
    call Probe_Event(p, EVENT_PLAYER_HERO_REVIVE_START, function Probe_ReviveStart)
    call Probe_Event(p, EVENT_PLAYER_HERO_REVIVE_FINISH, function Probe_ReviveFinish)
    call Probe_Event(p, EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Issued)
    call Probe_Event(p, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Issued)
    call Probe_Event(Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_SELL, function Probe_Sell)
    call TimerStart(CreateTimer(), 10.0, true, function Probe_Sample)
    call TimerStart(CreateTimer(), 15.0, true, function Probe_Flush)
endfunction
