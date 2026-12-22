//===========================================================================
// PROBE: when the hashtable entry of an object that ends loads as null, for each way an object ends. A variable still
// holds each one. "now" is right after the call, then one look every 2 ms until 14 ms, then at 1 s, 4.9 s, 5.1 s and
// 7 s. Only changes are written: N null, S the same object as the variable, O something else. Every entry is still
// there at the end (HaveSavedHandle). Then what Save*Handle does with an object that is gone. Then in which order
// the numbers of destroyed triggers and their parts, of removed heroes and their items and of locations come back.
//
// globals
//     hashtable ht = null
//     handle array held
//     string array last
//     integer looks = 0
//     timer clock = null
//     trigger other = null
//     unit hero = null
//     unit courier = null
//     conditionfunc third = null
//     filterfunc fourth = null
//     dialog menu = null
//     multiboard board = null
//     rect area = null
//     string array part
//     integer first = 0
//     integer top = 0
//     integer polls = 0
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Yes takes nothing returns boolean
    return true
endfunction

function Yes2 takes nothing returns boolean
    return true
endfunction

function Yes3 takes nothing returns boolean
    return true
endfunction

function Yes4 takes nothing returns boolean
    return true
endfunction

function Act takes nothing returns nothing
endfunction

function MadeBoard takes nothing returns multiboard
    local multiboard m = CreateMultiboard()
    call MultiboardSetRowCount(m, 2)
    call MultiboardSetColumnCount(m, 2)
    return m
endfunction

function Note takes string when, integer n, string name, handle load returns nothing
    local string is = "O"
    if load == null then
        set is = "N"
    elseif load == held[n] then
        set is = "S"
    endif
    if last[n] != is then
        set last[n] = is
        call P(name + " " + when + " " + is)
    endif
endfunction

function Look takes string when returns nothing
    call Note(when, 1, "unit removed", LoadUnitHandle(ht, 1, 1))
    call Note(when, 2, "unit removed, saved as a widget", LoadWidgetHandle(ht, 1, 2))
    call Note(when, 3, "unit killed", LoadUnitHandle(ht, 1, 3))
    call Note(when, 4, "unit without a corpse killed", LoadUnitHandle(ht, 1, 4))
    call Note(when, 5, "hero killed", LoadUnitHandle(ht, 1, 5))
    call Note(when, 6, "item removed", LoadItemHandle(ht, 1, 6))
    call Note(when, 7, "item of a removed hero", LoadItemHandle(ht, 1, 7))
    call Note(when, 8, "item killed", LoadItemHandle(ht, 1, 8))
    call Note(when, 9, "tome picked up", LoadItemHandle(ht, 1, 9))
    call Note(when, 10, "potion drunk", LoadItemHandle(ht, 1, 10))
    call Note(when, 11, "destructable removed", LoadDestructableHandle(ht, 1, 11))
    call Note(when, 12, "tree killed", LoadDestructableHandle(ht, 1, 12))
    call Note(when, 13, "group", LoadGroupHandle(ht, 1, 13))
    call Note(when, 14, "location", LoadLocationHandle(ht, 1, 14))
    call Note(when, 15, "rect", LoadRectHandle(ht, 1, 15))
    call Note(when, 16, "region", LoadRegionHandle(ht, 1, 16))
    call Note(when, 17, "force", LoadForceHandle(ht, 1, 17))
    call Note(when, 18, "timer", LoadTimerHandle(ht, 1, 18))
    call Note(when, 19, "trigger", LoadTriggerHandle(ht, 1, 19))
    call Note(when, 20, "event of a destroyed trigger", LoadTriggerEventHandle(ht, 1, 20))
    call Note(when, 21, "condition of a destroyed trigger", LoadTriggerConditionHandle(ht, 1, 21))
    call Note(when, 22, "action of a destroyed trigger", LoadTriggerActionHandle(ht, 1, 22))
    call Note(when, 23, "removed condition", LoadTriggerConditionHandle(ht, 1, 23))
    call Note(when, 24, "removed action", LoadTriggerActionHandle(ht, 1, 24))
    call Note(when, 25, "cleared condition", LoadTriggerConditionHandle(ht, 1, 25))
    call Note(when, 26, "cleared action", LoadTriggerActionHandle(ht, 1, 26))
    call Note(when, 27, "effect", LoadEffectHandle(ht, 1, 27))
    call Note(when, 28, "DestroyBoolExpr", LoadBooleanExprHandle(ht, 1, 28))
    call Note(when, 29, "DestroyCondition", LoadBooleanExprHandle(ht, 1, 29))
    call Note(when, 30, "DestroyFilter", LoadBooleanExprHandle(ht, 1, 30))
    call Note(when, 31, "DestroyBoolExpr of And", LoadBooleanExprHandle(ht, 1, 31))
    call Note(when, 32, "dialog", LoadDialogHandle(ht, 1, 32))
    call Note(when, 33, "button of a destroyed dialog", LoadButtonHandle(ht, 1, 33))
    call Note(when, 34, "button of a cleared dialog", LoadButtonHandle(ht, 1, 34))
    call Note(when, 35, "timer dialog", LoadTimerDialogHandle(ht, 1, 35))
    call Note(when, 36, "leaderboard", LoadLeaderboardHandle(ht, 1, 36))
    call Note(when, 37, "multiboard", LoadMultiboardHandle(ht, 1, 37))
    call Note(when, 38, "item of a destroyed multiboard", LoadMultiboardItemHandle(ht, 1, 38))
    call Note(when, 39, "multiboard item released", LoadMultiboardItemHandle(ht, 1, 39))
    call Note(when, 40, "quest", LoadQuestHandle(ht, 1, 40))
    call Note(when, 41, "item of a destroyed quest", LoadQuestItemHandle(ht, 1, 41))
    call Note(when, 42, "defeat condition", LoadDefeatConditionHandle(ht, 1, 42))
    call Note(when, 43, "fog modifier", LoadFogModifierHandle(ht, 1, 43))
    call Note(when, 44, "hashtable", LoadHashtableHandle(ht, 1, 44))
    call Note(when, 45, "unit pool", LoadUnitPoolHandle(ht, 1, 45))
    call Note(when, 46, "item pool", LoadItemPoolHandle(ht, 1, 46))
    call Note(when, 47, "sound", LoadSoundHandle(ht, 1, 47))
    call Note(when, 48, "text tag", LoadTextTagHandle(ht, 1, 48))
    call Note(when, 49, "lightning", LoadLightningHandle(ht, 1, 49))
    call Note(when, 50, "image", LoadImageHandle(ht, 1, 50))
    call Note(when, 51, "ubersplat", LoadUbersplatHandle(ht, 1, 51))
endfunction

function Ticks takes nothing returns nothing
    set looks = looks + 1
    call Look("+" + I2S(looks * 2) + "ms")
    if looks == 7 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Late takes nothing returns nothing
    call Look("+1s")
endfunction

function Later takes nothing returns nothing
    call Look("+4.9s")
endfunction

function Latest takes nothing returns nothing
    call Look("+5.1s")
endfunction

function Saves takes nothing returns nothing
    local unit living = CreateUnit(Player(1), 'hfoo', 200.0, 0.0, 0.0)
    local unit gone = CreateUnit(Player(1), 'hfoo', 200.0, 0.0, 0.0)
    local location l = Location(1.0, 2.0)
    call RemoveUnit(gone)
    call P("save right after RemoveUnit " + B(SaveUnitHandle(ht, 2, 1, gone)) + " same " + B(LoadUnitHandle(ht, 2, 1) == gone))
    call RemoveLocation(l)
    call P("save removed location " + B(SaveLocationHandle(ht, 2, 2, l)) + " have " + B(HaveSavedHandle(ht, 2, 2)))
    call SaveUnitHandle(ht, 2, 3, living)
    call P("save null over a unit " + B(SaveUnitHandle(ht, 2, 3, null)) + " have " + B(HaveSavedHandle(ht, 2, 3)) + " same " + B(LoadUnitHandle(ht, 2, 3) == living))
    call P("save removed location over a unit " + B(SaveLocationHandle(ht, 2, 3, l)) + " same " + B(LoadUnitHandle(ht, 2, 3) == living))
    call P("save null as an agent " + B(SaveAgentHandle(ht, 2, 4, null)) + " have " + B(HaveSavedHandle(ht, 2, 4)))
    call P("save as an agent " + B(SaveAgentHandle(ht, 2, 4, living)) + " unit " + B(LoadUnitHandle(ht, 2, 4) == living) + " widget " + B(LoadWidgetHandle(ht, 2, 4) == living) + " item " + B(LoadItemHandle(ht, 2, 4) == null) + " timer " + B(LoadTimerHandle(ht, 2, 4) == null))
    set held[100] = gone
    set living = null
    set gone = null
    set l = null
endfunction

function Watch takes string name, integer id returns nothing
    set part[id - first] = name
    if id > top then
        set top = id
    endif
endfunction

function Poll takes nothing returns nothing
    local location l
    local integer id
    set polls = polls + 1
    loop
        set l = Location(0.0, 0.0)
        set id = GetHandleId(l)
        exitwhen id > top
        if id >= first and part[id - first] != null then
            call P("number of the " + part[id - first] + " back at +" + I2S(polls) + "ms")
            set part[id - first] = null
        endif
    endloop
    set top = id
    set l = null
    if polls == 20 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("hashtable-ended.txt")
    endif
endfunction

function EndTrigger takes string name, boolean held returns nothing
    local trigger t = CreateTrigger()
    local event e = TriggerRegisterTimerEvent(t, 500.0, false)
    local triggercondition c = TriggerAddCondition(t, Condition(function Yes))
    call Watch(name + " trigger", GetHandleId(t))
    call Watch("event of the " + name + " trigger", GetHandleId(e))
    call Watch("condition of the " + name + " trigger", GetHandleId(c))
    if held then
        set other = t
    endif
    call DestroyTrigger(t)
    set e = null
    set c = null
    set t = null
endfunction

function EndLocation takes string name returns nothing
    local location l = Location(0.0, 0.0)
    call Watch(name + " location", GetHandleId(l))
    call RemoveLocation(l)
    set l = null
endfunction

function EndHero takes string name returns nothing
    local unit u = CreateUnit(Player(0), 'Hpal', 600.0, 600.0, 0.0)
    local item i = UnitAddItemById(u, 'ratf')
    call Watch(name + " hero", GetHandleId(u))
    call Watch("item of the " + name + " hero", GetHandleId(i))
    call RemoveUnit(u)
    set u = null
    set i = null
endfunction

function Parts takes nothing returns nothing
    local location l
    local integer i = 0
    // Use up what is free, so that the numbers from here on are new.
    loop
        exitwhen i == 300
        set l = Location(0.0, 0.0)
        set top = IMaxBJ(top, GetHandleId(l))
        set i = i + 1
    endloop
    set l = null
    set first = top + 1
    call EndTrigger("first", false)
    call EndLocation("first")
    call EndHero("first")
    call EndHero("second")
    call EndTrigger("held", true)
    call EndLocation("second")
    call TimerStart(CreateTimer(), 0.001, true, function Poll)
endfunction

function Report takes nothing returns nothing
    local integer i = 1
    local integer n = 0
    call Look("+7s")
    loop
        exitwhen i > 51
        if HaveSavedHandle(ht, 1, i) then
            set n = n + 1
        endif
        set i = i + 1
    endloop
    call P("entries left " + I2S(n))
    call P("saved right after RemoveUnit, later " + B(LoadUnitHandle(ht, 2, 1) == null) + " have " + B(HaveSavedHandle(ht, 2, 1)))
    call P("its variable is null " + B(held[100] == null) + ", saving it again " + B(SaveUnitHandle(ht, 2, 5, LoadUnitHandle(ht, 2, 1))))
    call TimerStart(CreateTimer(), 0.50, false, function Parts)
endfunction

function Probe_Run takes nothing returns nothing
    call Look("before")
    call RemoveUnit(LoadUnitHandle(ht, 1, 1))
    call KillUnit(LoadUnitHandle(ht, 1, 3))
    call KillUnit(LoadUnitHandle(ht, 1, 4))
    call KillUnit(LoadUnitHandle(ht, 1, 5))
    call RemoveItem(LoadItemHandle(ht, 1, 6))
    call RemoveUnit(courier)
    call SetWidgetLife(LoadItemHandle(ht, 1, 8), 0.0)
    call UnitAddItem(hero, LoadItemHandle(ht, 1, 9))
    call UnitUseItem(hero, LoadItemHandle(ht, 1, 10))
    call RemoveDestructable(LoadDestructableHandle(ht, 1, 11))
    call KillDestructable(LoadDestructableHandle(ht, 1, 12))
    call DestroyGroup(LoadGroupHandle(ht, 1, 13))
    call RemoveLocation(LoadLocationHandle(ht, 1, 14))
    call RemoveRect(LoadRectHandle(ht, 1, 15))
    call RemoveRegion(LoadRegionHandle(ht, 1, 16))
    call DestroyForce(LoadForceHandle(ht, 1, 17))
    call DestroyTimer(LoadTimerHandle(ht, 1, 18))
    call DestroyTrigger(LoadTriggerHandle(ht, 1, 19))
    call TriggerRemoveCondition(other, LoadTriggerConditionHandle(ht, 1, 23))
    call TriggerRemoveAction(other, LoadTriggerActionHandle(ht, 1, 24))
    call TriggerClearConditions(other)
    call TriggerClearActions(other)
    call DestroyEffect(LoadEffectHandle(ht, 1, 27))
    call DestroyBoolExpr(LoadBooleanExprHandle(ht, 1, 28))
    call DestroyCondition(third)
    call DestroyFilter(fourth)
    call DestroyBoolExpr(LoadBooleanExprHandle(ht, 1, 31))
    call DialogDestroy(LoadDialogHandle(ht, 1, 32))
    call DialogClear(menu)
    call DestroyTimerDialog(LoadTimerDialogHandle(ht, 1, 35))
    call DestroyLeaderboard(LoadLeaderboardHandle(ht, 1, 36))
    call DestroyMultiboard(LoadMultiboardHandle(ht, 1, 37))
    call MultiboardReleaseItem(LoadMultiboardItemHandle(ht, 1, 39))
    call DestroyQuest(LoadQuestHandle(ht, 1, 40))
    call DestroyDefeatCondition(LoadDefeatConditionHandle(ht, 1, 42))
    call DestroyFogModifier(LoadFogModifierHandle(ht, 1, 43))
    call FlushParentHashtable(LoadHashtableHandle(ht, 1, 44))
    call DestroyUnitPool(LoadUnitPoolHandle(ht, 1, 45))
    call DestroyItemPool(LoadItemPoolHandle(ht, 1, 46))
    call KillSoundWhenDone(LoadSoundHandle(ht, 1, 47))
    call DestroyTextTag(LoadTextTagHandle(ht, 1, 48))
    call DestroyLightning(LoadLightningHandle(ht, 1, 49))
    call DestroyImage(LoadImageHandle(ht, 1, 50))
    call DestroyUbersplat(LoadUbersplatHandle(ht, 1, 51))
    call Look("now")
    call TimerStart(clock, 0.002, true, function Ticks)
    call TimerStart(CreateTimer(), 1.00, false, function Late)
    call TimerStart(CreateTimer(), 3.00, false, function Saves)
    call TimerStart(CreateTimer(), 4.90, false, function Later)
    call TimerStart(CreateTimer(), 5.10, false, function Latest)
    call TimerStart(CreateTimer(), 7.00, false, function Report)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set ht = InitHashtable()
    set clock = CreateTimer()
    set other = CreateTrigger()
    set hero = CreateUnit(Player(0), 'Hpal', 400.0, 200.0, 0.0)
    call SetWidgetLife(hero, 10.0)
    set courier = CreateUnit(Player(1), 'Hpal', 400.0, 400.0, 0.0)
    set third = Condition(function Yes3)
    set fourth = Filter(function Yes4)
    set menu = DialogCreate()
    set board = MadeBoard()
    set area = Rect(0.0, 0.0, 256.0, 256.0)
    call SaveUnitHandle(ht, 1, 1, CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0))
    set held[1] = LoadUnitHandle(ht, 1, 1)
    call SaveWidgetHandle(ht, 1, 2, LoadUnitHandle(ht, 1, 1))
    set held[2] = LoadWidgetHandle(ht, 1, 2)
    call SaveUnitHandle(ht, 1, 3, CreateUnit(Player(1), 'hfoo', 100.0, 0.0, 0.0))
    set held[3] = LoadUnitHandle(ht, 1, 3)
    call SaveUnitHandle(ht, 1, 4, CreateUnit(Player(1), 'hwat', 200.0, 0.0, 0.0))
    set held[4] = LoadUnitHandle(ht, 1, 4)
    call SaveUnitHandle(ht, 1, 5, CreateUnit(Player(1), 'Hpal', 300.0, 0.0, 0.0))
    set held[5] = LoadUnitHandle(ht, 1, 5)
    call SaveItemHandle(ht, 1, 6, CreateItem('ratf', 0.0, 100.0))
    set held[6] = LoadItemHandle(ht, 1, 6)
    call SaveItemHandle(ht, 1, 7, UnitAddItemById(courier, 'ratf'))
    set held[7] = LoadItemHandle(ht, 1, 7)
    call SaveItemHandle(ht, 1, 8, CreateItem('ratf', 100.0, 100.0))
    set held[8] = LoadItemHandle(ht, 1, 8)
    call SaveItemHandle(ht, 1, 9, CreateItem('tstr', 0.0, 200.0))
    set held[9] = LoadItemHandle(ht, 1, 9)
    call SaveItemHandle(ht, 1, 10, UnitAddItemById(hero, 'phea'))
    set held[10] = LoadItemHandle(ht, 1, 10)
    call SaveDestructableHandle(ht, 1, 11, CreateDestructable('LTlt', 0.0, 300.0, 0.0, 1.0, 0))
    set held[11] = LoadDestructableHandle(ht, 1, 11)
    call SaveDestructableHandle(ht, 1, 12, CreateDestructable('LTlt', 0.0, 500.0, 0.0, 1.0, 0))
    set held[12] = LoadDestructableHandle(ht, 1, 12)
    call SaveGroupHandle(ht, 1, 13, CreateGroup())
    set held[13] = LoadGroupHandle(ht, 1, 13)
    call SaveLocationHandle(ht, 1, 14, Location(1.0, 2.0))
    set held[14] = LoadLocationHandle(ht, 1, 14)
    call SaveRectHandle(ht, 1, 15, Rect(0.0, 0.0, 9.0, 9.0))
    set held[15] = LoadRectHandle(ht, 1, 15)
    call SaveRegionHandle(ht, 1, 16, CreateRegion())
    set held[16] = LoadRegionHandle(ht, 1, 16)
    call SaveForceHandle(ht, 1, 17, CreateForce())
    set held[17] = LoadForceHandle(ht, 1, 17)
    call SaveTimerHandle(ht, 1, 18, CreateTimer())
    set held[18] = LoadTimerHandle(ht, 1, 18)
    call SaveTriggerHandle(ht, 1, 19, CreateTrigger())
    set held[19] = LoadTriggerHandle(ht, 1, 19)
    call SaveTriggerEventHandle(ht, 1, 20, TriggerRegisterTimerEvent(LoadTriggerHandle(ht, 1, 19), 500.0, false))
    set held[20] = LoadTriggerEventHandle(ht, 1, 20)
    call SaveTriggerConditionHandle(ht, 1, 21, TriggerAddCondition(LoadTriggerHandle(ht, 1, 19), Condition(function Yes)))
    set held[21] = LoadTriggerConditionHandle(ht, 1, 21)
    call SaveTriggerActionHandle(ht, 1, 22, TriggerAddAction(LoadTriggerHandle(ht, 1, 19), function Act))
    set held[22] = LoadTriggerActionHandle(ht, 1, 22)
    call SaveTriggerConditionHandle(ht, 1, 23, TriggerAddCondition(other, Condition(function Yes)))
    set held[23] = LoadTriggerConditionHandle(ht, 1, 23)
    call SaveTriggerActionHandle(ht, 1, 24, TriggerAddAction(other, function Act))
    set held[24] = LoadTriggerActionHandle(ht, 1, 24)
    call SaveTriggerConditionHandle(ht, 1, 25, TriggerAddCondition(other, Condition(function Yes)))
    set held[25] = LoadTriggerConditionHandle(ht, 1, 25)
    call SaveTriggerActionHandle(ht, 1, 26, TriggerAddAction(other, function Act))
    set held[26] = LoadTriggerActionHandle(ht, 1, 26)
    call SaveEffectHandle(ht, 1, 27, AddSpecialEffect("Abilities\\Spells\\Human\\HolyBolt\\HolyBoltSpecialArt.mdl", 0.0, 0.0))
    set held[27] = LoadEffectHandle(ht, 1, 27)
    call SaveBooleanExprHandle(ht, 1, 28, Condition(function Yes2))
    set held[28] = LoadBooleanExprHandle(ht, 1, 28)
    call SaveBooleanExprHandle(ht, 1, 29, third)
    set held[29] = LoadBooleanExprHandle(ht, 1, 29)
    call SaveBooleanExprHandle(ht, 1, 30, fourth)
    set held[30] = LoadBooleanExprHandle(ht, 1, 30)
    call SaveBooleanExprHandle(ht, 1, 31, And(Condition(function Yes), Condition(function Yes)))
    set held[31] = LoadBooleanExprHandle(ht, 1, 31)
    call SaveDialogHandle(ht, 1, 32, DialogCreate())
    set held[32] = LoadDialogHandle(ht, 1, 32)
    call SaveButtonHandle(ht, 1, 33, DialogAddButton(LoadDialogHandle(ht, 1, 32), "a", 0))
    set held[33] = LoadButtonHandle(ht, 1, 33)
    call SaveButtonHandle(ht, 1, 34, DialogAddButton(menu, "b", 0))
    set held[34] = LoadButtonHandle(ht, 1, 34)
    call SaveTimerDialogHandle(ht, 1, 35, CreateTimerDialog(clock))
    set held[35] = LoadTimerDialogHandle(ht, 1, 35)
    call SaveLeaderboardHandle(ht, 1, 36, CreateLeaderboard())
    set held[36] = LoadLeaderboardHandle(ht, 1, 36)
    call SaveMultiboardHandle(ht, 1, 37, MadeBoard())
    set held[37] = LoadMultiboardHandle(ht, 1, 37)
    call SaveMultiboardItemHandle(ht, 1, 38, MultiboardGetItem(LoadMultiboardHandle(ht, 1, 37), 0, 0))
    set held[38] = LoadMultiboardItemHandle(ht, 1, 38)
    call SaveMultiboardItemHandle(ht, 1, 39, MultiboardGetItem(board, 0, 0))
    set held[39] = LoadMultiboardItemHandle(ht, 1, 39)
    call SaveQuestHandle(ht, 1, 40, CreateQuest())
    set held[40] = LoadQuestHandle(ht, 1, 40)
    call SaveQuestItemHandle(ht, 1, 41, QuestCreateItem(LoadQuestHandle(ht, 1, 40)))
    set held[41] = LoadQuestItemHandle(ht, 1, 41)
    call SaveDefeatConditionHandle(ht, 1, 42, CreateDefeatCondition())
    set held[42] = LoadDefeatConditionHandle(ht, 1, 42)
    call SaveFogModifierHandle(ht, 1, 43, CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, area, false, false))
    set held[43] = LoadFogModifierHandle(ht, 1, 43)
    call SaveHashtableHandle(ht, 1, 44, InitHashtable())
    set held[44] = LoadHashtableHandle(ht, 1, 44)
    call SaveUnitPoolHandle(ht, 1, 45, CreateUnitPool())
    set held[45] = LoadUnitPoolHandle(ht, 1, 45)
    call SaveItemPoolHandle(ht, 1, 46, CreateItemPool())
    set held[46] = LoadItemPoolHandle(ht, 1, 46)
    call SaveSoundHandle(ht, 1, 47, CreateSound("Sound\\Interface\\Rescue.wav", false, false, false, 10, 10, ""))
    set held[47] = LoadSoundHandle(ht, 1, 47)
    call SaveTextTagHandle(ht, 1, 48, CreateTextTag())
    set held[48] = LoadTextTagHandle(ht, 1, 48)
    call SaveLightningHandle(ht, 1, 49, AddLightning("CLPB", false, 0.0, 0.0, 9.0, 9.0))
    set held[49] = LoadLightningHandle(ht, 1, 49)
    call SaveImageHandle(ht, 1, 50, CreateImage("ReplaceableTextures\\Selection\\SelectionCircleLarge.blp", 64.0, 64.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 2))
    set held[50] = LoadImageHandle(ht, 1, 50)
    call SaveUbersplatHandle(ht, 1, 51, CreateUbersplat(0.0, 0.0, "HMED", 255, 255, 255, 255, false, false))
    set held[51] = LoadUbersplatHandle(ht, 1, 51)
    call TimerStart(CreateTimer(), 1.00, false, function Probe_Run)
endfunction
