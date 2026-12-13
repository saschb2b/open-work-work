// Retail 1.29.2 probe (issue #601): does reviving a Hero at an Altar, or awakening one at a Tavern, need free food?
// Splice into a copy of a melee map's war3map.j as tools/parity/route_probe.py splices routes.j: these globals before
// endglobals, the functions before main, and main calls Probe_Start() instead of the melee triggers. Measured on
// (4)LostTemple.w3m (Open Work Work with -tft). Player 0 gets a Town Hall (12 food), an Altar, 5000 gold and lumber,
// a Paladin, an Archmage, a Mountain King and a Blood Mage set to use no food, all dying at once, and six Footmen, so
// its food stands at 12 of 12. At 3 s the Tavern is ordered to awaken the Archmage and the Altar to revive the
// Paladin, each in the forms a script could use, and ReviveHero brings the Mountain King back; at 20 s five Footmen
// die, freeing 10 food, at 22 s the orders are given again and at 23 s the Altar is ordered to revive the Blood Mage.
// Results: CustomMapData/revivefood.txt, PROBE <t> <what> ... lines: each order's result, the Hero revive events, and
// every 2 s food used/cap, gold, lumber, whether each Hero lives and the Altar's current order. Measured: the orders
// are refused at 12 of 12, the Blood Mage's too, and accepted with the food free (the Altar's takes the food as it
// queues); ReviveHero is not held back. Run without the Mountain King's revival, food at 6 of 12 lets the Paladin's
// revival queue: food 11 at once, 170 gold, the Hero up 35 s later.
//
// globals
//     timer probe_clock = null
//     integer probe_tick = 0
//     unit probe_altar = null
//     unit probe_tavern = null
//     unit probe_paladin = null
//     unit probe_archmage = null
//     unit probe_king = null
//     unit probe_mage = null
//     unit array probe_foot
// endglobals

function Probe_Log takes string s returns nothing
    call Preload("PROBE " + I2S(probe_tick) + " " + s)
endfunction

function Probe_State takes nothing returns nothing
    local player p = Player(0)
    call Probe_Log("state food=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED)) + "/" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP)) + " gold=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)) + " lumber=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)) + " paladin=" + R2S(GetWidgetLife(probe_paladin)) + " archmage=" + R2S(GetWidgetLife(probe_archmage)) + " king=" + R2S(GetWidgetLife(probe_king)) + " mage=" + R2S(GetWidgetLife(probe_mage)) + " altar_order=" + I2S(GetUnitCurrentOrder(probe_altar)))
endfunction

function Probe_B2S takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function Probe_Revive takes nothing returns nothing
    local string kind = "finish"
    if GetTriggerEventId() == EVENT_PLAYER_HERO_REVIVE_START then
        set kind = "start"
    elseif GetTriggerEventId() == EVENT_PLAYER_HERO_REVIVE_CANCEL then
        set kind = "cancel"
    endif
    call Probe_Log("event revive_" + kind + " " + GetUnitName(GetRevivingUnit()))
    call Probe_State()
endfunction

function Probe_Tick takes nothing returns nothing
    local integer i
    set probe_tick = probe_tick + 1
    if probe_tick == 1 then
        call KillUnit(probe_paladin)
        call KillUnit(probe_archmage)
        call KillUnit(probe_king)
        call SetUnitUseFood(probe_mage, false)
        call KillUnit(probe_mage)
    elseif probe_tick == 2 then
        set i = 0
        loop
            exitwhen i >= 6
            set probe_foot[i] = CreateUnit(Player(0), 'hfoo', -2200.0 + 70.0 * i, -1750.0, 270.0)
            set i = i + 1
        endloop
    elseif probe_tick == 3 or probe_tick == 22 then
        call Probe_State()
        call Probe_Log("order tavern_awaken_target " + Probe_B2S(IssueNeutralTargetOrderById(Player(0), probe_tavern, 852466, probe_archmage)))
        call Probe_Log("order tavern_awaken_immediate " + Probe_B2S(IssueNeutralImmediateOrderById(Player(0), probe_tavern, 852466)))
        call Probe_Log("order tavern_type " + Probe_B2S(IssueNeutralImmediateOrderById(Player(0), probe_tavern, 'Hamg')))
        call Probe_State()
        call Probe_Log("order altar_type " + Probe_B2S(IssueImmediateOrderById(probe_altar, 'Hpal')))
        call Probe_Log("order altar_revive_target " + Probe_B2S(IssueTargetOrderById(probe_altar, 852039, probe_paladin)))
        call Probe_Log("order altar_revive_immediate " + Probe_B2S(IssueImmediateOrderById(probe_altar, 852039)))
        call Probe_State()
        if probe_tick == 3 then
            call Probe_Log("revivehero " + Probe_B2S(ReviveHero(probe_king, -3200.0, -2000.0, false)))
            call Probe_State()
        endif
    elseif probe_tick == 20 then
        set i = 0
        loop
            exitwhen i >= 5
            call KillUnit(probe_foot[i])
            set i = i + 1
        endloop
        call Probe_Log("freed")
    elseif probe_tick == 23 then
        call Probe_Log("order altar_revive_nofood " + Probe_B2S(IssueTargetOrderById(probe_altar, 852039, probe_mage)))
        call Probe_State()
    elseif probe_tick == 100 then
        call Probe_State()
        call Preload("PROBE done S end")
        call PreloadGenEnd("revivefood.txt")
        call PauseTimer(probe_clock)
        return
    endif
    if probe_tick - (probe_tick / 2) * 2 == 0 then
        call Probe_State()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
    local player p = Player(0)
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if not IsUnitType(u, UNIT_TYPE_STRUCTURE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call CreateUnit(p, 'htow', -3200.0, -1600.0, 270.0)
    set probe_altar = CreateUnit(p, 'halt', -2600.0, -1600.0, 270.0)
    set probe_tavern = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', -2000.0, -1600.0, 270.0)
    set probe_paladin = CreateUnit(p, 'Hpal', -2600.0, -2000.0, 270.0)
    set probe_archmage = CreateUnit(p, 'Hamg', -2000.0, -2000.0, 270.0)
    set probe_king = CreateUnit(p, 'Hmkg', -3200.0, -2000.0, 270.0)
    set probe_mage = CreateUnit(p, 'Hblm', -3200.0, -2200.0, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_HERO_REVIVE_START, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_HERO_REVIVE_CANCEL, null)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_HERO_REVIVE_FINISH, null)
    call TriggerAddAction(t, function Probe_Revive)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1.0, true, function Probe_Tick)
endfunction
