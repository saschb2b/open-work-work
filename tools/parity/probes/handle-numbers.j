//===========================================================================
// PROBE (issue #2897): which number GetHandleId gives in 1.29.2, as offsets from 0x100000, and how many numbers each
// native takes. Rows: "first" the first handle of main, "player <n>" each player's number (given on first use),
// "tree <n>" type and place of the trees numbered first, in the middle and last, then one row per call with the
// numbers it took. Every call runs in one tick, so no freed number is used again. The result is in
// docs/games/warcraft-3/handle-numbers.md.
//   python3 tools/oww.py parity handle-numbers --ensure
//===========================================================================
// globals
//    integer z = 0
//    integer cz = 0
//    boolean cb = false
//    real cr = 0.0
//    location cl = null
//    location cl2 = null
//    unit cu4 = null
//    unit cu = null
//    unit cu2 = null
//    unit cu3 = null
//    item ci = null
//    destructable cd = null
//    trigger ct = null
//    conditionfunc cx0 = null
//    boolexpr cx = null
//    boolexpr cf = null
//    timer cm = null
//    timerdialog cmd = null
//    group cgr = null
//    force cfo = null
//    rect crc = null
//    rect crc2 = null
//    region crg = null
//    dialog cg = null
//    button cbt = null
//    hashtable cht = null
//    gamecache cgc = null
//    quest cq = null
//    questitem cqi = null
//    defeatcondition cdc = null
//    leaderboard clb = null
//    multiboard cmb = null
//    multiboarditem cmi = null
//    sound cs = null
//    camerasetup ccs = null
//    effect ce = null
//    fogmodifier cfm = null
//    unitpool cup = null
//    itempool cip = null
//    trackable ctr = null
//    texttag ctt = null
//    integer hFirst = 0
//    destructable array hTree
// endglobals

function CNop takes nothing returns nothing
endfunction
function CTrue takes nothing returns boolean
    return true
endfunction
function CTrue2 takes nothing returns boolean
    return true
endfunction
function CTrue3 takes nothing returns boolean
    return true
endfunction
function CRow takes string s returns nothing
    local integer n = GetHandleId(Location(0.0, 0.0))
    call Preload("PROBE " + s + " " + I2S(n - cz - 1))
    set cz = GetHandleId(Location(0.0, 0.0))
endfunction
function C_CreateUnit takes nothing returns nothing
    set cu = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)
    call CRow("CreateUnit")
endfunction
function C_CreateHall takes nothing returns nothing
    set cu4 = CreateUnit(Player(0), 'htow', 0.0, 0.0, 0.0)
    call CRow("CreateHall")
endfunction
function C_CreateHero takes nothing returns nothing
    set cu2 = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)
    call CRow("CreateHero")
endfunction
function C_Location takes nothing returns nothing
    set cl = Location(1.0, 2.0)
    call CRow("Location")
endfunction
function C_Timer takes nothing returns nothing
    set cm = CreateTimer()
    call CRow("Timer")
endfunction
function C_CreateTrigger takes nothing returns nothing
    set ct = CreateTrigger()
    call CRow("CreateTrigger")
endfunction
function C_Dialog takes nothing returns nothing
    set cg = DialogCreate()
    call CRow("Dialog")
endfunction
function C_DialogAddButton takes nothing returns nothing
    set cbt = DialogAddButton(cg, "x", 0)
    call CRow("DialogAddButton")
endfunction
function C_Rect takes nothing returns nothing
    set crc = Rect(0.0, 0.0, 64.0, 64.0)
    call CRow("Rect")
endfunction
function C_Region takes nothing returns nothing
    set crg = CreateRegion()
    call CRow("Region")
endfunction
function C_Trackable takes nothing returns nothing
    set ctr = CreateTrackable("Doodads\\x.mdl", 0.0, 0.0, 0.0)
    call CRow("Trackable")
endfunction
function C_PlayerAgain takes nothing returns nothing
    call GetPlayerId(Player(0))
    call CRow("PlayerAgain")
endfunction
function C_PlayerState takes nothing returns nothing
    call GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    call CRow("PlayerState")
endfunction
function C_PlayerRace takes nothing returns nothing
    set z = GetHandleId(GetPlayerRace(Player(0)))
    call CRow("PlayerRace")
endfunction
function C_PlayerSlot takes nothing returns nothing
    set z = GetHandleId(GetPlayerSlotState(Player(0)))
    call CRow("PlayerSlot")
endfunction
function C_PlayerStartLoc takes nothing returns nothing
    set z = GetPlayerStartLocation(Player(0))
    call CRow("PlayerStartLoc")
endfunction
function C_StartLocLoc takes nothing returns nothing
    set cl = GetStartLocationLoc(0)
    call CRow("StartLocLoc")
endfunction
function C_LocRemove takes nothing returns nothing
    call RemoveLocation(Location(1.0, 2.0))
    call CRow("LocRemove")
endfunction
function C_UnitLoc takes nothing returns nothing
    set cl = GetUnitLoc(cu)
    call CRow("UnitLoc")
endfunction
function C_RallyPointNone takes nothing returns nothing
    set cl2 = GetUnitRallyPoint(cu)
    call CRow("RallyPointNone")
endfunction
function C_RallyPointHall takes nothing returns nothing
    set cl2 = GetUnitRallyPoint(cu4)
    call CRow("RallyPointHall")
endfunction
function C_RallyUnit takes nothing returns nothing
    set cu3 = GetUnitRallyUnit(cu4)
    call CRow("RallyUnit")
endfunction
function C_CreateUnitLoc takes nothing returns nothing
    set cu = CreateUnitAtLoc(Player(0), 'hpea', cl, 0.0)
    call CRow("CreateUnitLoc")
endfunction
function C_CreateMine takes nothing returns nothing
    set cu3 = CreateUnit(Player(15), 'ngol', 1000.0, 0.0, 0.0)
    call CRow("CreateMine")
endfunction
function C_CreateGhoul takes nothing returns nothing
    set cu3 = CreateUnit(Player(0), 'ugho', 0.0, 0.0, 0.0)
    call CRow("CreateGhoul")
endfunction
function C_RemoveUnit takes nothing returns nothing
    call RemoveUnit(cu3)
    call CRow("RemoveUnit")
endfunction
function C_CreateItem takes nothing returns nothing
    set ci = CreateItem('ratc', 0.0, 0.0)
    call CRow("CreateItem")
endfunction
function C_UnitAddItem takes nothing returns nothing
    set cb = UnitAddItem(cu2, ci)
    call CRow("UnitAddItem")
endfunction
function C_UnitAddItemById takes nothing returns nothing
    set ci = UnitAddItemById(cu2, 'ratc')
    call CRow("UnitAddItemById")
endfunction
function C_UnitItemInSlot takes nothing returns nothing
    set ci = UnitItemInSlot(cu2, 0)
    call CRow("UnitItemInSlot")
endfunction
function C_UnitItemInSlotNone takes nothing returns nothing
    set ci = UnitItemInSlot(cu2, 5)
    call CRow("UnitItemInSlotNone")
endfunction
function C_RemoveItem takes nothing returns nothing
    call RemoveItem(CreateItem('ratc', 0.0, 0.0))
    call CRow("RemoveItem")
endfunction
function C_CreateDestructable takes nothing returns nothing
    set cd = CreateDestructable('LTlt', 512.0, 512.0, 0.0, 1.0, 0)
    call CRow("CreateDestructable")
endfunction
function C_RemoveDestructable takes nothing returns nothing
    call RemoveDestructable(cd)
    call CRow("RemoveDestructable")
endfunction
function C_AddAction takes nothing returns nothing
    call TriggerAddAction(ct, function CNop)
    call CRow("AddAction")
endfunction
function C_AddCondition takes nothing returns nothing
    call TriggerAddCondition(ct, Condition(function CTrue))
    call CRow("AddCondition")
endfunction
function C_ConditionAgain takes nothing returns nothing
    set cx = Condition(function CTrue)
    call CRow("ConditionAgain")
endfunction
function C_FilterAgain takes nothing returns nothing
    set cf = Filter(function CTrue)
    call CRow("FilterAgain")
endfunction
function C_FilterOther takes nothing returns nothing
    set cf = Filter(function CTrue2)
    call CRow("FilterOther")
endfunction
function C_ConditionOther takes nothing returns nothing
    set cx = Condition(function CTrue2)
    call CRow("ConditionOther")
endfunction
function C_And takes nothing returns nothing
    set cx = And(cx, cx)
    call CRow("And")
endfunction
function C_Not takes nothing returns nothing
    set cx = Not(cx)
    call CRow("Not")
endfunction
function C_DestroyCondition takes nothing returns nothing
    call DestroyCondition(Condition(function CTrue3))
    call CRow("DestroyCondition")
endfunction
function C_GameEvent takes nothing returns nothing
    call TriggerRegisterGameEvent(ct, EVENT_GAME_TOURNAMENT_FINISH_SOON)
    call CRow("GameEvent")
endfunction
function C_GameEventVictory takes nothing returns nothing
    call TriggerRegisterGameEvent(ct, EVENT_GAME_VICTORY)
    call CRow("GameEventVictory")
endfunction
function C_GameState takes nothing returns nothing
    call TriggerRegisterGameStateEvent(ct, GAME_STATE_TIME_OF_DAY, EQUAL, 5.0)
    call CRow("GameState")
endfunction
function C_PlayerUnitEvent takes nothing returns nothing
    call TriggerRegisterPlayerUnitEvent(ct, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call CRow("PlayerUnitEvent")
endfunction
function C_PlayerUnitEventF takes nothing returns nothing
    call TriggerRegisterPlayerUnitEvent(ct, Player(0), EVENT_PLAYER_UNIT_DEATH, cf)
    call CRow("PlayerUnitEventF")
endfunction
function C_PlayerEvent takes nothing returns nothing
    call TriggerRegisterPlayerEvent(ct, Player(0), EVENT_PLAYER_LEAVE)
    call CRow("PlayerEvent")
endfunction
function C_PlayerDefeat takes nothing returns nothing
    call TriggerRegisterPlayerEvent(ct, Player(0), EVENT_PLAYER_DEFEAT)
    call CRow("PlayerDefeat")
endfunction
function C_PlayerAlliance takes nothing returns nothing
    call TriggerRegisterPlayerAllianceChange(ct, Player(0), ALLIANCE_PASSIVE)
    call CRow("PlayerAlliance")
endfunction
function C_PlayerStateEvent takes nothing returns nothing
    call TriggerRegisterPlayerStateEvent(ct, Player(0), PLAYER_STATE_ALLIED_VICTORY, EQUAL, 1.0)
    call CRow("PlayerStateEvent")
endfunction
function C_PlayerChat takes nothing returns nothing
    call TriggerRegisterPlayerChatEvent(ct, Player(0), "-x", true)
    call CRow("PlayerChat")
endfunction
function C_TimerEvent takes nothing returns nothing
    call TriggerRegisterTimerEvent(ct, 900.0, false)
    call CRow("TimerEvent")
endfunction
function C_TimerExpire takes nothing returns nothing
    call TriggerRegisterTimerExpireEvent(ct, cm)
    call CRow("TimerExpire")
endfunction
function C_UnitEvent takes nothing returns nothing
    call TriggerRegisterUnitEvent(ct, cu, EVENT_UNIT_DEATH)
    call CRow("UnitEvent")
endfunction
function C_FilterUnitEvent takes nothing returns nothing
    call TriggerRegisterFilterUnitEvent(ct, cu, EVENT_UNIT_ACQUIRED_TARGET, null)
    call CRow("FilterUnitEvent")
endfunction
function C_UnitState takes nothing returns nothing
    call TriggerRegisterUnitStateEvent(ct, cu, UNIT_STATE_LIFE, LESS_THAN, 5.0)
    call CRow("UnitState")
endfunction
function C_UnitInRange takes nothing returns nothing
    call TriggerRegisterUnitInRange(ct, cu, 100.0, null)
    call CRow("UnitInRange")
endfunction
function C_DeathEvent takes nothing returns nothing
    call TriggerRegisterDeathEvent(ct, cu)
    call CRow("DeathEvent")
endfunction
function C_Variable takes nothing returns nothing
    call TriggerRegisterVariableEvent(ct, "cr", EQUAL, 5.0)
    call CRow("Variable")
endfunction
function C_DialogEvent takes nothing returns nothing
    call TriggerRegisterDialogEvent(ct, cg)
    call CRow("DialogEvent")
endfunction
function C_DialogButton takes nothing returns nothing
    call TriggerRegisterDialogButtonEvent(ct, cbt)
    call CRow("DialogButton")
endfunction
function C_EnterRegion takes nothing returns nothing
    call TriggerRegisterEnterRegion(ct, crg, null)
    call CRow("EnterRegion")
endfunction
function C_EnterRectSimple takes nothing returns nothing
    call TriggerRegisterEnterRectSimple(ct, crc)
    call CRow("EnterRectSimple")
endfunction
function C_LeaveRectSimple takes nothing returns nothing
    call TriggerRegisterLeaveRectSimple(ct, crc)
    call CRow("LeaveRectSimple")
endfunction
function C_AnyUnitEventBJ takes nothing returns nothing
    call TriggerRegisterAnyUnitEventBJ(ct, EVENT_PLAYER_UNIT_DEATH)
    call CRow("AnyUnitEventBJ")
endfunction
function C_TimerSingleBJ takes nothing returns nothing
    call TriggerRegisterTimerEventSingle(ct, 900.0)
    call CRow("TimerSingleBJ")
endfunction
function C_TimerPeriodicBJ takes nothing returns nothing
    call TriggerRegisterTimerEventPeriodic(ct, 900.0)
    call CRow("TimerPeriodicBJ")
endfunction
function C_TrackableHit takes nothing returns nothing
    call TriggerRegisterTrackableHitEvent(ct, ctr)
    call CRow("TrackableHit")
endfunction
function C_TimerStart takes nothing returns nothing
    call TimerStart(cm, 900.0, false, function CNop)
    call CRow("TimerStart")
endfunction
function C_TimerDialog takes nothing returns nothing
    set cmd = CreateTimerDialog(cm)
    call CRow("TimerDialog")
endfunction
function C_TimerDialogNull takes nothing returns nothing
    set cmd = CreateTimerDialog(null)
    call CRow("TimerDialogNull")
endfunction
function C_TimerDialogTitle takes nothing returns nothing
    call TimerDialogSetTitle(cmd, "x")
    call CRow("TimerDialogTitle")
endfunction
function C_TimerDialogBJ takes nothing returns nothing
    call CreateTimerDialogBJ(cm, "x")
    call CRow("TimerDialogBJ")
endfunction
function C_Group takes nothing returns nothing
    set cgr = CreateGroup()
    call CRow("Group")
endfunction
function C_GroupEnum takes nothing returns nothing
    call GroupEnumUnitsOfPlayer(cgr, Player(0), null)
    call CRow("GroupEnum")
endfunction
function C_GroupEnumF takes nothing returns nothing
    call GroupEnumUnitsInRange(cgr, 0.0, 0.0, 500.0, cf)
    call CRow("GroupEnumF")
endfunction
function C_FirstOfGroup takes nothing returns nothing
    set cu3 = FirstOfGroup(cgr)
    call CRow("FirstOfGroup")
endfunction
function C_GroupBJ takes nothing returns nothing
    call GetUnitsInRectAll(crc)
    call CRow("GroupBJ")
endfunction
function C_Force takes nothing returns nothing
    set cfo = CreateForce()
    call CRow("Force")
endfunction
function C_ForceEnum takes nothing returns nothing
    call ForceEnumPlayers(cfo, null)
    call CRow("ForceEnum")
endfunction
function C_ForceOfPlayer takes nothing returns nothing
    call GetForceOfPlayer(Player(1))
    call CRow("ForceOfPlayer")
endfunction
function C_PlayersAll takes nothing returns nothing
    call GetPlayersAll()
    call CRow("PlayersAll")
endfunction
function C_RectFromLoc takes nothing returns nothing
    set crc = RectFromLoc(cl, cl)
    call CRow("RectFromLoc")
endfunction
function C_RectCenter takes nothing returns nothing
    set cl = GetRectCenter(crc)
    call CRow("RectCenter")
endfunction
function C_WorldBounds takes nothing returns nothing
    set crc2 = GetWorldBounds()
    call CRow("WorldBounds")
endfunction
function C_PlayableArea takes nothing returns nothing
    set crc2 = GetPlayableMapRect()
    call CRow("PlayableArea")
endfunction
function C_RegionAdd takes nothing returns nothing
    call RegionAddRect(crg, crc)
    call CRow("RegionAdd")
endfunction
function C_Hashtable takes nothing returns nothing
    set cht = InitHashtable()
    call CRow("Hashtable")
endfunction
function C_HashSave takes nothing returns nothing
    call SaveUnitHandle(cht, 1, 1, cu)
    call CRow("HashSave")
endfunction
function C_HashLoad takes nothing returns nothing
    set cu3 = LoadUnitHandle(cht, 1, 1)
    call CRow("HashLoad")
endfunction
function C_GameCache takes nothing returns nothing
    set cgc = InitGameCache("x.w3v")
    call CRow("GameCache")
endfunction
function C_Quest takes nothing returns nothing
    set cq = CreateQuest()
    call CRow("Quest")
endfunction
function C_QuestItem takes nothing returns nothing
    set cqi = QuestCreateItem(cq)
    call CRow("QuestItem")
endfunction
function C_QuestBJ takes nothing returns nothing
    call CreateQuestBJ(bj_QUESTTYPE_REQ_DISCOVERED, "a", "b", "c")
    call CRow("QuestBJ")
endfunction
function C_DefeatCondition takes nothing returns nothing
    set cdc = CreateDefeatCondition()
    call CRow("DefeatCondition")
endfunction
function C_Leaderboard takes nothing returns nothing
    set clb = CreateLeaderboard()
    call CRow("Leaderboard")
endfunction
function C_PlayerSetLeaderboard takes nothing returns nothing
    call PlayerSetLeaderboard(Player(0), clb)
    call CRow("PlayerSetLeaderboard")
endfunction
function C_LeaderboardAdd takes nothing returns nothing
    call LeaderboardAddItem(clb, "x", 1, Player(0))
    call CRow("LeaderboardAdd")
endfunction
function C_LeaderboardBJ takes nothing returns nothing
    call CreateLeaderboardBJ(GetPlayersAll(), "x")
    call CRow("LeaderboardBJ")
endfunction
function C_Multiboard takes nothing returns nothing
    set cmb = CreateMultiboard()
    call CRow("Multiboard")
endfunction
function C_MultiboardRows takes nothing returns nothing
    call MultiboardSetRowCount(cmb, 3)
    call CRow("MultiboardRows")
endfunction
function C_MultiboardCols takes nothing returns nothing
    call MultiboardSetColumnCount(cmb, 3)
    call CRow("MultiboardCols")
endfunction
function C_MultiboardItem takes nothing returns nothing
    set cmi = MultiboardGetItem(cmb, 0, 0)
    call CRow("MultiboardItem")
endfunction
function C_MultiboardItemAgain takes nothing returns nothing
    set cmi = MultiboardGetItem(cmb, 0, 0)
    call CRow("MultiboardItemAgain")
endfunction
function C_MultiboardRelease takes nothing returns nothing
    call MultiboardReleaseItem(cmi)
    call CRow("MultiboardRelease")
endfunction
function C_MultiboardBJ takes nothing returns nothing
    call CreateMultiboardBJ(2, 2, "x")
    call CRow("MultiboardBJ")
endfunction
function C_Sound takes nothing returns nothing
    set cs = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    call CRow("Sound")
endfunction
function C_SoundLabel takes nothing returns nothing
    set cs = CreateSoundFromLabel("QuestNew", false, false, false, 10, 10)
    call CRow("SoundLabel")
endfunction
function C_MIDISound takes nothing returns nothing
    set cs = CreateMIDISound("x", 10, 10)
    call CRow("MIDISound")
endfunction
function C_AmbientDay takes nothing returns nothing
    call SetAmbientDaySound("LordaeronSummerDay")
    call CRow("AmbientDay")
endfunction
function C_AmbientNight takes nothing returns nothing
    call SetAmbientNightSound("LordaeronSummerNight")
    call CRow("AmbientNight")
endfunction
function C_AmbientDayAgain takes nothing returns nothing
    call SetAmbientDaySound("LordaeronSummerDay")
    call CRow("AmbientDayAgain")
endfunction
function C_NewSoundEnv takes nothing returns nothing
    call NewSoundEnvironment("Default")
    call CRow("NewSoundEnv")
endfunction
function C_DNC takes nothing returns nothing
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call CRow("DNC")
endfunction
function C_MapMusic takes nothing returns nothing
    call SetMapMusic("Music", true, 0)
    call CRow("MapMusic")
endfunction
function C_CameraSetup takes nothing returns nothing
    set ccs = CreateCameraSetup()
    call CRow("CameraSetup")
endfunction
function C_CameraSetupDest takes nothing returns nothing
    set cl = CameraSetupGetDestPositionLoc(ccs)
    call CRow("CameraSetupDest")
endfunction
function C_Effect takes nothing returns nothing
    set ce = AddSpecialEffect("Abilities\\Spells\\Human\\Heal\\HealTarget.mdl", 0.0, 0.0)
    call CRow("Effect")
endfunction
function C_EffectTarget takes nothing returns nothing
    set ce = AddSpecialEffectTarget("Abilities\\Spells\\Human\\Heal\\HealTarget.mdl", cu, "origin")
    call CRow("EffectTarget")
endfunction
function C_DestroyEffect takes nothing returns nothing
    call DestroyEffect(ce)
    call CRow("DestroyEffect")
endfunction
function C_WeatherEffect takes nothing returns nothing
    call AddWeatherEffect(crc, 'RAhr')
    call CRow("WeatherEffect")
endfunction
function C_FogModifier takes nothing returns nothing
    set cfm = CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, crc, true, false)
    call CRow("FogModifier")
endfunction
function C_UnitPool takes nothing returns nothing
    set cup = CreateUnitPool()
    call CRow("UnitPool")
endfunction
function C_ItemPool takes nothing returns nothing
    set cip = CreateItemPool()
    call CRow("ItemPool")
endfunction
function C_TextTag takes nothing returns nothing
    set ctt = CreateTextTag()
    call CRow("TextTag")
endfunction
function C_Lightning takes nothing returns nothing
    call AddLightning("CLPB", true, 0.0, 0.0, 9.0, 9.0)
    call CRow("Lightning")
endfunction
function C_AddAbility takes nothing returns nothing
    call UnitAddAbility(cu, 'AInv')
    call CRow("AddAbility")
endfunction
function C_RemoveAbility takes nothing returns nothing
    call UnitRemoveAbility(cu, 'AInv')
    call CRow("RemoveAbility")
endfunction
function C_AddAbility2 takes nothing returns nothing
    call UnitAddAbility(cu, 'Aloc')
    call CRow("AddAbility2")
endfunction
function C_SetOwner takes nothing returns nothing
    call SetUnitOwner(cu, Player(1), true)
    call CRow("SetOwner")
endfunction
function C_GetOwner takes nothing returns nothing
    set z = GetPlayerId(GetOwningPlayer(cu))
    call CRow("GetOwner")
endfunction
function C_PlayerColor takes nothing returns nothing
    call SetPlayerColor(Player(0), PLAYER_COLOR_RED)
    call CRow("PlayerColor")
endfunction
function C_Tech takes nothing returns nothing
    call SetPlayerTechResearched(Player(0), 'Rhme', 1)
    call CRow("Tech")
endfunction
function C_TechMax takes nothing returns nothing
    call SetPlayerTechMaxAllowed(Player(0), 'hfoo', 5)
    call CRow("TechMax")
endfunction
function C_Alliance takes nothing returns nothing
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
    call CRow("Alliance")
endfunction
function C_OrderTarget takes nothing returns nothing
    call IssueTargetOrder(cu, "smart", cu2)
    call CRow("OrderTarget")
endfunction
function C_OrderImmediate takes nothing returns nothing
    call IssueImmediateOrder(cu, "stop")
    call CRow("OrderImmediate")
endfunction
function C_KillUnit takes nothing returns nothing
    call KillUnit(CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0))
    call CRow("KillUnit")
endfunction
function C_ReviveHero takes nothing returns nothing
    call SetHeroLevel(cu2, 3, false)
    call CRow("ReviveHero")
endfunction
function C_Preloader takes nothing returns nothing
    call Preloader("scripts\\SharedMelee.pld")
    call CRow("Preloader")
endfunction
function C_TriggerExecute takes nothing returns nothing
    call TriggerExecute(ct)
    call CRow("TriggerExecute")
endfunction
function C_DestroyTrigger takes nothing returns nothing
    call DestroyTrigger(CreateTrigger())
    call CRow("DestroyTrigger")
endfunction
function C_DestroyGroup takes nothing returns nothing
    call DestroyGroup(CreateGroup())
    call CRow("DestroyGroup")
endfunction
function C_DestroyTimer takes nothing returns nothing
    call DestroyTimer(CreateTimer())
    call CRow("DestroyTimer")
endfunction
function C_VersionGet takes nothing returns nothing
    set z = GetHandleId(VersionGet())
    call CRow("VersionGet")
endfunction
function C_LocalPlayer takes nothing returns nothing
    set z = GetPlayerId(GetLocalPlayer())
    call CRow("LocalPlayer")
endfunction
function C_PauseGame takes nothing returns nothing
    call PauseGame(false)
    call CRow("PauseGame")
endfunction
function C_MapSetup takes nothing returns nothing
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 8.0)
    call CRow("MapSetup")
endfunction
function C_NearestMine takes nothing returns nothing
    set cu3 = MeleeFindNearestMine(cl, 4000.0)
    call CRow("NearestMine")
endfunction
function C_ProjectedLoc takes nothing returns nothing
    set cl2 = MeleeGetProjectedLoc(cl, cl, 5.0, 0.0)
    call CRow("ProjectedLoc")
endfunction
function C_RandomHeroLoc takes nothing returns nothing
    set cu3 = MeleeRandomHeroLoc(Player(0), 'Hamg', 'Hmkg', 'Hpal', 'Hblm', cl)
    call CRow("RandomHeroLoc")
endfunction
function C_ClearNearby takes nothing returns nothing
    call MeleeClearNearbyUnits(0.0, 0.0, 100.0)
    call CRow("ClearNearby")
endfunction
function C_MeleeHuman takes nothing returns nothing
    call MeleeStartingUnitsHuman(Player(0), cl, true, true, true)
    call CRow("MeleeHuman")
endfunction
function C_MeleeOrc takes nothing returns nothing
    call MeleeStartingUnitsOrc(Player(0), cl, true, true, true)
    call CRow("MeleeOrc")
endfunction
function C_MeleeUndead takes nothing returns nothing
    call MeleeStartingUnitsUndead(Player(0), cl, true, true, true)
    call CRow("MeleeUndead")
endfunction
function C_MeleeElf takes nothing returns nothing
    call MeleeStartingUnitsNightElf(Player(0), cl, true, true, true)
    call CRow("MeleeElf")
endfunction
function C_Observer takes nothing returns nothing
    set cb = IsPlayerObserver(Player(0))
    call CRow("Observer")
endfunction
function C_Defeated takes nothing returns nothing
    call GetPlayerStructureCount(Player(0), true)
    call CRow("Defeated")
endfunction
function C_TimerStartNew takes nothing returns nothing
    call TimerStart(CreateTimer(), 900.0, false, function CNop)
    call CRow("TimerStartNew")
endfunction
function C_FinishSoonMsg takes nothing returns nothing
    call MeleeGetCrippledTimerMessage(Player(0))
    call CRow("FinishSoonMsg")
endfunction
function HTreeSeen takes nothing returns nothing
    set hTree[GetHandleId(GetEnumDestructable()) - 1048576] = GetEnumDestructable()
endfunction
function HTreeRow takes integer n returns nothing
    call Preload("PROBE tree " + I2S(n) + " " + I2S(GetDestructableTypeId(hTree[n])) + " " + I2S(R2I(GetDestructableX(hTree[n]))) + " " + I2S(R2I(GetDestructableY(hTree[n]))))
endfunction
function HReport takes nothing returns nothing
    local integer n = 0
    call Preload("PROBE first " + I2S(hFirst - 1048576))
    loop
        exitwhen n > 27
        call Preload("PROBE player " + I2S(n) + " " + I2S(GetHandleId(Player(n)) - 1048576))
        set n = n + 1
    endloop
    call EnumDestructablesInRect(GetWorldBounds(), null, function HTreeSeen)
    call HTreeRow(14)
    call HTreeRow(15)
    call HTreeRow(1600)
    call HTreeRow(3190)
    set cz = GetHandleId(Location(0.0, 0.0))
    call ExecuteFunc("C_CreateUnit")
    call ExecuteFunc("C_CreateHall")
    call ExecuteFunc("C_CreateHero")
    call ExecuteFunc("C_Location")
    call ExecuteFunc("C_Timer")
    call ExecuteFunc("C_CreateTrigger")
    call ExecuteFunc("C_Dialog")
    call ExecuteFunc("C_DialogAddButton")
    call ExecuteFunc("C_Rect")
    call ExecuteFunc("C_Region")
    call ExecuteFunc("C_Trackable")
    call ExecuteFunc("C_PlayerAgain")
    call ExecuteFunc("C_PlayerState")
    call ExecuteFunc("C_PlayerRace")
    call ExecuteFunc("C_PlayerSlot")
    call ExecuteFunc("C_PlayerStartLoc")
    call ExecuteFunc("C_StartLocLoc")
    call ExecuteFunc("C_LocRemove")
    call ExecuteFunc("C_UnitLoc")
    call ExecuteFunc("C_RallyPointNone")
    call ExecuteFunc("C_RallyPointHall")
    call ExecuteFunc("C_RallyUnit")
    call ExecuteFunc("C_CreateUnitLoc")
    call ExecuteFunc("C_CreateMine")
    call ExecuteFunc("C_CreateGhoul")
    call ExecuteFunc("C_RemoveUnit")
    call ExecuteFunc("C_CreateItem")
    call ExecuteFunc("C_UnitAddItem")
    call ExecuteFunc("C_UnitAddItemById")
    call ExecuteFunc("C_UnitItemInSlot")
    call ExecuteFunc("C_UnitItemInSlotNone")
    call ExecuteFunc("C_RemoveItem")
    call ExecuteFunc("C_CreateDestructable")
    call ExecuteFunc("C_RemoveDestructable")
    call ExecuteFunc("C_AddAction")
    call ExecuteFunc("C_AddCondition")
    call ExecuteFunc("C_ConditionAgain")
    call ExecuteFunc("C_FilterAgain")
    call ExecuteFunc("C_FilterOther")
    call ExecuteFunc("C_ConditionOther")
    call ExecuteFunc("C_And")
    call ExecuteFunc("C_Not")
    call ExecuteFunc("C_DestroyCondition")
    call ExecuteFunc("C_GameEvent")
    call ExecuteFunc("C_GameEventVictory")
    call ExecuteFunc("C_GameState")
    call ExecuteFunc("C_PlayerUnitEvent")
    call ExecuteFunc("C_PlayerUnitEventF")
    call ExecuteFunc("C_PlayerEvent")
    call ExecuteFunc("C_PlayerDefeat")
    call ExecuteFunc("C_PlayerAlliance")
    call ExecuteFunc("C_PlayerStateEvent")
    call ExecuteFunc("C_PlayerChat")
    call ExecuteFunc("C_TimerEvent")
    call ExecuteFunc("C_TimerExpire")
    call ExecuteFunc("C_UnitEvent")
    call ExecuteFunc("C_FilterUnitEvent")
    call ExecuteFunc("C_UnitState")
    call ExecuteFunc("C_UnitInRange")
    call ExecuteFunc("C_DeathEvent")
    call ExecuteFunc("C_Variable")
    call ExecuteFunc("C_DialogEvent")
    call ExecuteFunc("C_DialogButton")
    call ExecuteFunc("C_EnterRegion")
    call ExecuteFunc("C_EnterRectSimple")
    call ExecuteFunc("C_LeaveRectSimple")
    call ExecuteFunc("C_AnyUnitEventBJ")
    call ExecuteFunc("C_TimerSingleBJ")
    call ExecuteFunc("C_TimerPeriodicBJ")
    call ExecuteFunc("C_TrackableHit")
    call ExecuteFunc("C_TimerStart")
    call ExecuteFunc("C_TimerDialog")
    call ExecuteFunc("C_TimerDialogNull")
    call ExecuteFunc("C_TimerDialogTitle")
    call ExecuteFunc("C_TimerDialogBJ")
    call ExecuteFunc("C_Group")
    call ExecuteFunc("C_GroupEnum")
    call ExecuteFunc("C_GroupEnumF")
    call ExecuteFunc("C_FirstOfGroup")
    call ExecuteFunc("C_GroupBJ")
    call ExecuteFunc("C_Force")
    call ExecuteFunc("C_ForceEnum")
    call ExecuteFunc("C_ForceOfPlayer")
    call ExecuteFunc("C_PlayersAll")
    call ExecuteFunc("C_RectFromLoc")
    call ExecuteFunc("C_RectCenter")
    call ExecuteFunc("C_WorldBounds")
    call ExecuteFunc("C_PlayableArea")
    call ExecuteFunc("C_RegionAdd")
    call ExecuteFunc("C_Hashtable")
    call ExecuteFunc("C_HashSave")
    call ExecuteFunc("C_HashLoad")
    call ExecuteFunc("C_GameCache")
    call ExecuteFunc("C_Quest")
    call ExecuteFunc("C_QuestItem")
    call ExecuteFunc("C_QuestBJ")
    call ExecuteFunc("C_DefeatCondition")
    call ExecuteFunc("C_Leaderboard")
    call ExecuteFunc("C_PlayerSetLeaderboard")
    call ExecuteFunc("C_LeaderboardAdd")
    call ExecuteFunc("C_LeaderboardBJ")
    call ExecuteFunc("C_Multiboard")
    call ExecuteFunc("C_MultiboardRows")
    call ExecuteFunc("C_MultiboardCols")
    call ExecuteFunc("C_MultiboardItem")
    call ExecuteFunc("C_MultiboardItemAgain")
    call ExecuteFunc("C_MultiboardRelease")
    call ExecuteFunc("C_MultiboardBJ")
    call ExecuteFunc("C_Sound")
    call ExecuteFunc("C_SoundLabel")
    call ExecuteFunc("C_MIDISound")
    call ExecuteFunc("C_AmbientDay")
    call ExecuteFunc("C_AmbientNight")
    call ExecuteFunc("C_AmbientDayAgain")
    call ExecuteFunc("C_NewSoundEnv")
    call ExecuteFunc("C_DNC")
    call ExecuteFunc("C_MapMusic")
    call ExecuteFunc("C_CameraSetup")
    call ExecuteFunc("C_CameraSetupDest")
    call ExecuteFunc("C_Effect")
    call ExecuteFunc("C_EffectTarget")
    call ExecuteFunc("C_DestroyEffect")
    call ExecuteFunc("C_WeatherEffect")
    call ExecuteFunc("C_FogModifier")
    call ExecuteFunc("C_UnitPool")
    call ExecuteFunc("C_ItemPool")
    call ExecuteFunc("C_TextTag")
    call ExecuteFunc("C_Lightning")
    call ExecuteFunc("C_AddAbility")
    call ExecuteFunc("C_RemoveAbility")
    call ExecuteFunc("C_AddAbility2")
    call ExecuteFunc("C_SetOwner")
    call ExecuteFunc("C_GetOwner")
    call ExecuteFunc("C_PlayerColor")
    call ExecuteFunc("C_Tech")
    call ExecuteFunc("C_TechMax")
    call ExecuteFunc("C_Alliance")
    call ExecuteFunc("C_OrderTarget")
    call ExecuteFunc("C_OrderImmediate")
    call ExecuteFunc("C_KillUnit")
    call ExecuteFunc("C_ReviveHero")
    call ExecuteFunc("C_Preloader")
    call ExecuteFunc("C_TriggerExecute")
    call ExecuteFunc("C_DestroyTrigger")
    call ExecuteFunc("C_DestroyGroup")
    call ExecuteFunc("C_DestroyTimer")
    call ExecuteFunc("C_VersionGet")
    call ExecuteFunc("C_LocalPlayer")
    call ExecuteFunc("C_PauseGame")
    call ExecuteFunc("C_MapSetup")
    call ExecuteFunc("C_NearestMine")
    call ExecuteFunc("C_ProjectedLoc")
    call ExecuteFunc("C_RandomHeroLoc")
    call ExecuteFunc("C_ClearNearby")
    call ExecuteFunc("C_MeleeHuman")
    call ExecuteFunc("C_MeleeOrc")
    call ExecuteFunc("C_MeleeUndead")
    call ExecuteFunc("C_MeleeElf")
    call ExecuteFunc("C_Observer")
    call ExecuteFunc("C_Defeated")
    call ExecuteFunc("C_TimerStartNew")
    call ExecuteFunc("C_FinishSoonMsg")
    call Preload("PROBE done S end")
    call PreloadGenEnd("handle-numbers.txt")
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set hFirst = GetHandleId(Location(0.0, 0.0))
    call TimerStart(CreateTimer(), 0.5, false, function HReport)
endfunction
