// Minimal Blizzard.j for WC3 in-engine test fixtures.
// Keep helpers only when an engine regression test needs the stock wrapper semantics.

globals
    constant integer bj_CAMPAIGN_INDEX_H = 1
    constant integer bj_CAMPAIGN_OFFSET_H = 1
    constant integer bj_MISSION_INDEX_H00 = bj_CAMPAIGN_OFFSET_H * 1000 + 0
    boolean array bj_stockAllowedPermanent
    boolean array bj_stockAllowedCharged
    boolean array bj_stockAllowedArtifact
    boolean bj_pauseAllUnitsFlag = true

    // Melee cripple reveal: retail's timeout and message duration.
    constant integer bj_MAX_PLAYERS = GetBJMaxPlayers()
    constant real bj_MELEE_CRIPPLE_TIMEOUT = 120.00
    constant real bj_MELEE_CRIPPLE_MSG_DURATION = 20.00
    boolean array bj_playerIsCrippled
    boolean array bj_playerIsExposed
    timer array bj_crippledTimer
    timerdialog array bj_crippledTimerWindows

    // config()'s player slots, as retail keeps what SetPlayerSlotAvailable is told.
    boolean array bj_slotControlReady
    boolean array bj_slotControlUsed
    mapcontrol array bj_slotControl
endglobals

// The campaign-progress tests do not inspect the selected race; retain the call
// boundary used by stock SetCampaignAvailableBJ without duplicating race globals.
function SetCampaignMenuRaceBJ takes integer campaignNumber returns nothing
endfunction

function SetMissionAvailableBJ takes boolean available, integer missionIndex returns nothing
    local integer campaignNumber = missionIndex / 1000
    local integer missionNumber = missionIndex - campaignNumber * 1000
    call SetMissionAvailable(campaignNumber, missionNumber, available)
endfunction

function SetCampaignAvailableBJ takes boolean available, integer campaignNumber returns nothing
    local integer campaignOffset

    if (campaignNumber == bj_CAMPAIGN_INDEX_H) then
        call SetTutorialCleared(true)
    endif

    set campaignOffset = campaignNumber
    call SetCampaignAvailable(campaignOffset, available)
    call SetCampaignMenuRaceBJ(campaignNumber)
    call ForceCampaignSelectScreen()
endfunction

function IsUnitAliveBJ takes unit whichUnit returns boolean
    return GetWidgetLife(whichUnit) > 0.405
endfunction

// Stock order-string wrappers: OrderId and OrderId2String know only orders, so these
// try the unit-type names next, as a train or build order's id is the unit's rawcode.
function String2OrderIdBJ takes string orderIdString returns integer
    if OrderId(orderIdString) != 0 then
        return OrderId(orderIdString)
    endif
    return UnitId(orderIdString)
endfunction

function OrderId2StringBJ takes integer orderId returns string
    if OrderId2String(orderId) != null then
        return OrderId2String(orderId)
    elseif UnitId2String(orderId) != null then
        return UnitId2String(orderId)
    endif
    return ""
endfunction

function IssueTrainOrderByIdBJ takes unit whichUnit, integer unitId returns boolean
    return IssueImmediateOrderById(whichUnit, unitId)
endfunction

// Stock PauseAllUnitsBJ enumerates through GetBJMaxPlayerSlots, including the
// neutral player slots. Keep this wrapper for the intro-pause regression test.
function PauseAllUnitsBJEnum takes nothing returns nothing
    call PauseUnit(GetEnumUnit(), bj_pauseAllUnitsFlag)
endfunction

function PauseAllUnitsBJ takes boolean pause returns nothing
    local integer index = 0
    local group units = CreateGroup()
    set bj_pauseAllUnitsFlag = pause
    loop
        exitwhen index >= GetBJMaxPlayerSlots()
        call GroupEnumUnitsOfPlayer(units, Player(index), null)
        call ForGroup(units, function PauseAllUnitsBJEnum)
        call GroupClear(units)
        set index = index + 1
    endloop
    call DestroyGroup(units)
endfunction

function RAbsBJ takes real a returns real
    if (a >= 0) then
        return a
    else
        return -a
    endif
endfunction

function SetPlayerHandicapBJ takes player whichPlayer, real handicapPercent returns nothing
    call SetPlayerHandicap(whichPlayer, handicapPercent * 0.01)
endfunction

function GetPlayerHandicapBJ takes player whichPlayer returns real
    return GetPlayerHandicap(whichPlayer) * 100
endfunction

function SetPlayerHandicapXPBJ takes player whichPlayer, real handicapPercent returns nothing
    call SetPlayerHandicapXP(whichPlayer, handicapPercent * 0.01)
endfunction

function GetPlayerHandicapXPBJ takes player whichPlayer returns real
    return GetPlayerHandicapXP(whichPlayer) * 100
endfunction

// Item drops are Blizzard.j script helpers, not native inventory drops. Keep
// their RNG, metadata, and stock update ordering identical to retail code.
function UpdateStockAvailability takes item whichItem returns nothing
    local itemtype iType = GetItemType(whichItem)
    local integer iLevel = GetItemLevel(whichItem)

    if (iType == ITEM_TYPE_PERMANENT) then
        set bj_stockAllowedPermanent[iLevel] = true
    elseif (iType == ITEM_TYPE_CHARGED) then
        set bj_stockAllowedCharged[iLevel] = true
    elseif (iType == ITEM_TYPE_ARTIFACT) then
        set bj_stockAllowedArtifact[iLevel] = true
    endif
endfunction

function UnitDropItem takes unit inUnit, integer inItemID returns item
    local real x
    local real y
    local real radius = 32.0
    local real unitX
    local real unitY
    local item droppedItem

    if (inItemID == -1) then
        return null
    endif
    set unitX = GetUnitX(inUnit)
    set unitY = GetUnitY(inUnit)
    set x = GetRandomReal(unitX - radius, unitX + radius)
    set y = GetRandomReal(unitY - radius, unitY + radius)
    set droppedItem = CreateItem(inItemID, x, y)
    call SetItemDropID(droppedItem, GetUnitTypeId(inUnit))
    call UpdateStockAvailability(droppedItem)
    return droppedItem
endfunction

function WidgetDropItem takes widget inWidget, integer inItemID returns item
    local real x
    local real y
    local real radius = 32.0
    local real widgetX
    local real widgetY

    if (inItemID == -1) then
        return null
    endif
    set widgetX = GetWidgetX(inWidget)
    set widgetY = GetWidgetY(inWidget)
    set x = GetRandomReal(widgetX - radius, widgetX + radius)
    set y = GetRandomReal(widgetY - radius, widgetY + radius)
    return CreateItem(inItemID, x, y)
endfunction

// Retail's SetPlayerSlotAvailable and ConditionalTriggerExecute, which a script World Editor (or the map editor,
// docs/editor/map-script.md) generates calls from config() and RunInitializationTriggers (Maps/Launch-generated).
function SetPlayerSlotAvailable takes player whichPlayer, mapcontrol control returns nothing
    local integer playerIndex = GetPlayerId(whichPlayer)
    set bj_slotControlReady[playerIndex] = true
    set bj_slotControlUsed[playerIndex] = true
    set bj_slotControl[playerIndex] = control
endfunction

// Retail's InitGenericPlayerSlots spreads melee players over the start locations by the game's placement; cut to
// nothing here, where the fixture maps' config() has already given each player its start location.
function InitGenericPlayerSlots takes nothing returns nothing
endfunction

function ConditionalTriggerExecute takes trigger trig returns nothing
    if TriggerEvaluate(trig) then
        call TriggerExecute(trig)
    endif
endfunction

// Retail's DoNothing, which the editor fixture's default trigger of The Frozen Throne calls
// (EditorData/War3x/UI/TriggerData.txt, Maps/Launch-generated.w3x).
function DoNothing takes nothing returns nothing
endfunction

// Shaped like retail MeleeStartingAI: only a playing slot whose controller is
// MAP_CONTROL_COMPUTER gets a melee AI. The fixture has one idle AI script
// instead of the per-race scripts.
function MeleeStartingAI takes nothing returns nothing
    local integer index = 0
    local player indexPlayer
    loop
        set indexPlayer = Player(index)
        if (GetPlayerSlotState(indexPlayer) == PLAYER_SLOT_STATE_PLAYING) then
            if (GetPlayerController(indexPlayer) == MAP_CONTROL_COMPUTER) then
                call StartMeleeAI(indexPlayer, "test_idle.ai")
            endif
        endif
        set index = index + 1
        exitwhen index == 12
    endloop
endfunction

// Melee cripple reveal, shaped like retail MeleeInitVictoryDefeat and its
// helpers but reduced to the cripple path: a playing team that still has a
// structure but no Town Hall, Great Hall, Tree of Life or Necropolis (or an
// upgrade of one) gets a reveal countdown; when it runs out the player is
// exposed to every player it is not co-allied with.
function PlayersAreCoAllied takes player playerA, player playerB returns boolean
    if (playerA == playerB) then
        return true
    endif
    return GetPlayerAlliance(playerA, playerB, ALLIANCE_PASSIVE) and GetPlayerAlliance(playerB, playerA, ALLIANCE_PASSIVE)
endfunction

function MeleeGetAllyStructureCount takes player whichPlayer returns integer
    local integer playerIndex = 0
    local integer buildingCount = 0
    local player indexPlayer
    loop
        set indexPlayer = Player(playerIndex)
        if (PlayersAreCoAllied(whichPlayer, indexPlayer)) then
            set buildingCount = buildingCount + GetPlayerStructureCount(indexPlayer, true)
        endif
        set playerIndex = playerIndex + 1
        exitwhen playerIndex == bj_MAX_PLAYERS
    endloop
    return buildingCount
endfunction

function MeleeGetAllyKeyStructureCount takes player whichPlayer returns integer
    local integer playerIndex = 0
    local integer keyStructs = 0
    local player indexPlayer
    loop
        set indexPlayer = Player(playerIndex)
        if (PlayersAreCoAllied(whichPlayer, indexPlayer)) then
            set keyStructs = keyStructs + GetPlayerTypedUnitCount(indexPlayer, "townhall", true, true)
            set keyStructs = keyStructs + GetPlayerTypedUnitCount(indexPlayer, "greathall", true, true)
            set keyStructs = keyStructs + GetPlayerTypedUnitCount(indexPlayer, "treeoflife", true, true)
            set keyStructs = keyStructs + GetPlayerTypedUnitCount(indexPlayer, "necropolis", true, true)
        endif
        set playerIndex = playerIndex + 1
        exitwhen playerIndex == bj_MAX_PLAYERS
    endloop
    return keyStructs
endfunction

function MeleePlayerIsCrippled takes player whichPlayer returns boolean
    // Dead teams are not considered to be crippled.
    return MeleeGetAllyStructureCount(whichPlayer) > 0 and MeleeGetAllyKeyStructureCount(whichPlayer) <= 0
endfunction

function MeleeGetCrippledWarningMessage takes player whichPlayer returns string
    local race r = GetPlayerRace(whichPlayer)
    if (r == RACE_HUMAN) then
        return GetLocalizedString("CRIPPLE_WARNING_HUMAN")
    elseif (r == RACE_ORC) then
        return GetLocalizedString("CRIPPLE_WARNING_ORC")
    elseif (r == RACE_NIGHTELF) then
        return GetLocalizedString("CRIPPLE_WARNING_NIGHTELF")
    elseif (r == RACE_UNDEAD) then
        return GetLocalizedString("CRIPPLE_WARNING_UNDEAD")
    endif
    return ""
endfunction

function MeleeGetCrippledTimerMessage takes player whichPlayer returns string
    local race r = GetPlayerRace(whichPlayer)
    if (r == RACE_HUMAN) then
        return GetLocalizedString("CRIPPLE_TIMER_HUMAN")
    elseif (r == RACE_ORC) then
        return GetLocalizedString("CRIPPLE_TIMER_ORC")
    elseif (r == RACE_NIGHTELF) then
        return GetLocalizedString("CRIPPLE_TIMER_NIGHTELF")
    elseif (r == RACE_UNDEAD) then
        return GetLocalizedString("CRIPPLE_TIMER_UNDEAD")
    endif
    return ""
endfunction

function MeleeGetCrippledRevealedMessage takes player whichPlayer returns string
    return GetLocalizedString("CRIPPLE_REVEALING_PREFIX") + GetPlayerName(whichPlayer) + GetLocalizedString("CRIPPLE_REVEALING_POSTFIX")
endfunction

function MeleeExposePlayer takes player whichPlayer, boolean expose returns nothing
    local integer playerIndex = 0
    local player indexPlayer
    local force toExposeTo = CreateForce()
    call CripplePlayer(whichPlayer, toExposeTo, false)
    set bj_playerIsExposed[GetPlayerId(whichPlayer)] = expose
    loop
        set indexPlayer = Player(playerIndex)
        if (not PlayersAreCoAllied(whichPlayer, indexPlayer)) then
            call ForceAddPlayer(toExposeTo, indexPlayer)
        endif
        set playerIndex = playerIndex + 1
        exitwhen playerIndex == bj_MAX_PLAYERS
    endloop
    call CripplePlayer(whichPlayer, toExposeTo, expose)
    call DestroyForce(toExposeTo)
endfunction

function MeleeCrippledPlayerTimeout takes nothing returns nothing
    local timer expiredTimer = GetExpiredTimer()
    local integer playerIndex = 0
    local player exposedPlayer
    loop
        exitwhen bj_crippledTimer[playerIndex] == expiredTimer
        set playerIndex = playerIndex + 1
        if (playerIndex == bj_MAX_PLAYERS) then
            return
        endif
    endloop
    set exposedPlayer = Player(playerIndex)
    if (GetLocalPlayer() == exposedPlayer) then
        call TimerDialogDisplay(bj_crippledTimerWindows[playerIndex], false)
    endif
    call DisplayTimedTextToPlayer(GetLocalPlayer(), 0, 0, bj_MELEE_CRIPPLE_MSG_DURATION, MeleeGetCrippledRevealedMessage(exposedPlayer))
    call MeleeExposePlayer(exposedPlayer, true)
endfunction

function MeleeCheckForCrippledPlayers takes nothing returns nothing
    local integer playerIndex = 0
    local player indexPlayer
    local boolean isNowCrippled
    loop
        set indexPlayer = Player(playerIndex)
        set isNowCrippled = MeleePlayerIsCrippled(indexPlayer)
        if (not bj_playerIsCrippled[playerIndex] and isNowCrippled) then
            set bj_playerIsCrippled[playerIndex] = true
            call TimerStart(bj_crippledTimer[playerIndex], bj_MELEE_CRIPPLE_TIMEOUT, false, function MeleeCrippledPlayerTimeout)
            if (GetLocalPlayer() == indexPlayer) then
                call TimerDialogDisplay(bj_crippledTimerWindows[playerIndex], true)
                call DisplayTimedTextToPlayer(indexPlayer, 0, 0, bj_MELEE_CRIPPLE_MSG_DURATION, MeleeGetCrippledWarningMessage(indexPlayer))
            endif
        elseif (bj_playerIsCrippled[playerIndex] and not isNowCrippled) then
            set bj_playerIsCrippled[playerIndex] = false
            call PauseTimer(bj_crippledTimer[playerIndex])
            if (GetLocalPlayer() == indexPlayer) then
                call TimerDialogDisplay(bj_crippledTimerWindows[playerIndex], false)
                if (MeleeGetAllyStructureCount(indexPlayer) > 0) then
                    if (bj_playerIsExposed[playerIndex]) then
                        call DisplayTimedTextToPlayer(indexPlayer, 0, 0, bj_MELEE_CRIPPLE_MSG_DURATION, GetLocalizedString("CRIPPLE_UNREVEALED"))
                    else
                        call DisplayTimedTextToPlayer(indexPlayer, 0, 0, bj_MELEE_CRIPPLE_MSG_DURATION, GetLocalizedString("CRIPPLE_UNCRIPPLED"))
                    endif
                endif
            endif
            call MeleeExposePlayer(indexPlayer, false)
        endif
        set playerIndex = playerIndex + 1
        exitwhen playerIndex == bj_MAX_PLAYERS
    endloop
endfunction

function MeleeTriggerActionUnitDeath takes nothing returns nothing
    if (IsUnitType(GetDyingUnit(), UNIT_TYPE_STRUCTURE)) then
        call MeleeCheckForCrippledPlayers()
    endif
endfunction

function MeleeTriggerActionCrippleCheck takes nothing returns nothing
    call MeleeCheckForCrippledPlayers()
endfunction

function MeleeInitVictoryDefeat takes nothing returns nothing
    local trigger trig
    local integer index = 0
    local player indexPlayer
    loop
        set indexPlayer = Player(index)
        if (GetPlayerSlotState(indexPlayer) == PLAYER_SLOT_STATE_PLAYING) then
            set bj_playerIsCrippled[index] = false
            set bj_playerIsExposed[index] = false
            set bj_crippledTimer[index] = CreateTimer()
            set bj_crippledTimerWindows[index] = CreateTimerDialog(bj_crippledTimer[index])
            call TimerDialogSetTitle(bj_crippledTimerWindows[index], MeleeGetCrippledTimerMessage(indexPlayer))
            set trig = CreateTrigger()
            call TriggerRegisterPlayerUnitEvent(trig, indexPlayer, EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, null)
            call TriggerAddAction(trig, function MeleeTriggerActionCrippleCheck)
            set trig = CreateTrigger()
            call TriggerRegisterPlayerUnitEvent(trig, indexPlayer, EVENT_PLAYER_UNIT_DEATH, null)
            call TriggerAddAction(trig, function MeleeTriggerActionUnitDeath)
            set trig = CreateTrigger()
            call TriggerRegisterPlayerUnitEvent(trig, indexPlayer, EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
            call TriggerAddAction(trig, function MeleeTriggerActionCrippleCheck)
        endif
        set index = index + 1
        exitwhen index == bj_MAX_PLAYERS
    endloop
    // Retail checks once two seconds in, so the map can finish loading first.
    call TimerStart(CreateTimer(), 2.0, false, function MeleeTriggerActionCrippleCheck)
endfunction

// The calls World Editor's war3map.j makes from its player, team and environment parts (w3_jassgen.c), for the
// scenario launch map (tools/wc3fixturegen.py scenario). An ally gets retail's five alliance settings.
function SetPlayerAllianceStateAllyBJ takes player sourcePlayer, player otherPlayer, boolean flag returns nothing
    call SetPlayerAlliance(sourcePlayer, otherPlayer, ALLIANCE_PASSIVE, flag)
    call SetPlayerAlliance(sourcePlayer, otherPlayer, ALLIANCE_HELP_REQUEST, flag)
    call SetPlayerAlliance(sourcePlayer, otherPlayer, ALLIANCE_HELP_RESPONSE, flag)
    call SetPlayerAlliance(sourcePlayer, otherPlayer, ALLIANCE_SHARED_XP, flag)
    call SetPlayerAlliance(sourcePlayer, otherPlayer, ALLIANCE_SHARED_SPELLS, flag)
endfunction

// The launch tests play no sound and read none of retail's start-up: these keep the call boundaries main makes.
function SetAmbientDaySound takes string inLabel returns nothing
endfunction

function SetAmbientNightSound takes string inLabel returns nothing
endfunction

function InitBlizzard takes nothing returns nothing
endfunction
