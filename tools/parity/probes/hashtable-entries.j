//===========================================================================
// PROBE: what a hashtable gives back once no variable names the object of an entry any more. One object of each type
// that a table can hold, looked at 3 s after it was made: whether the load is null, whether GetHandleId is still the
// number, and one answer of the object. Then the lengths that a stored string keeps, a table of 100000 entries, what
// a widget that an event answered loads as, how many hashtables a map can have and whether a flushed one makes room
// for another.
//
// globals
//     hashtable ht = null
//     integer array number
//     unit footman = null
//     unit walker = null
//     unit peasant = null
//     destructable tree = null
//     integer dead = 0
//     integer filled = 0
//     hashtable array many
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

function Nothing takes nothing returns nothing
endfunction

function Yes takes nothing returns boolean
    return true
endfunction

function MadeForce takes nothing returns force
    local force f = CreateForce()
    call ForceAddPlayer(f, Player(1))
    return f
endfunction

function MadeGroup takes nothing returns group
    local group g = CreateGroup()
    call GroupAddUnit(g, footman)
    return g
endfunction

function MadeTimer takes nothing returns timer
    local timer t = CreateTimer()
    call TimerStart(t, 77.0, false, null)
    return t
endfunction

function MadeRegion takes nothing returns region
    local region r = CreateRegion()
    call RegionAddRect(r, Rect(0.0, 0.0, 256.0, 256.0))
    return r
endfunction

function MadeTable takes nothing returns hashtable
    local hashtable t = InitHashtable()
    call SaveInteger(t, 1, 1, 33)
    return t
endfunction

function MadeBoard takes nothing returns multiboard
    local multiboard m = CreateMultiboard()
    call MultiboardSetRowCount(m, 3)
    call MultiboardSetColumnCount(m, 2)
    return m
endfunction

function Row takes string name, integer n, handle load, string answer returns nothing
    call P(name + " null " + B(load == null) + " same number " + B(GetHandleId(load) == number[n]) + answer)
endfunction

function Make takes nothing returns nothing
    call SaveLocationHandle(ht, 1, 1, Location(5.0, 6.0))
    set number[1] = GetHandleId(LoadLocationHandle(ht, 1, 1))
    call SaveRectHandle(ht, 2, 1, Rect(1.0, 2.0, 3.0, 4.0))
    set number[2] = GetHandleId(LoadRectHandle(ht, 2, 1))
    call SaveForceHandle(ht, 3, 1, MadeForce())
    set number[3] = GetHandleId(LoadForceHandle(ht, 3, 1))
    call SaveGroupHandle(ht, 4, 1, MadeGroup())
    set number[4] = GetHandleId(LoadGroupHandle(ht, 4, 1))
    call SaveTimerHandle(ht, 5, 1, MadeTimer())
    set number[5] = GetHandleId(LoadTimerHandle(ht, 5, 1))
    call SaveTriggerHandle(ht, 6, 1, CreateTrigger())
    set number[6] = GetHandleId(LoadTriggerHandle(ht, 6, 1))
    call SaveUnitHandle(ht, 7, 1, CreateUnit(Player(1), 'hpea', 0.0, 0.0, 0.0))
    set number[7] = GetHandleId(LoadUnitHandle(ht, 7, 1))
    call SaveItemHandle(ht, 8, 1, CreateItem('ratf', 0.0, 0.0))
    set number[8] = GetHandleId(LoadItemHandle(ht, 8, 1))
    call SaveDestructableHandle(ht, 9, 1, CreateDestructable('LTlt', 0.0, 0.0, 0.0, 1.0, 0))
    set number[9] = GetHandleId(LoadDestructableHandle(ht, 9, 1))
    call SaveEffectHandle(ht, 10, 1, AddSpecialEffect("Abilities\\Spells\\Human\\HolyBolt\\HolyBoltSpecialArt.mdl", 0.0, 0.0))
    set number[10] = GetHandleId(LoadEffectHandle(ht, 10, 1))
    call SaveSoundHandle(ht, 11, 1, CreateSound("Sound\\Interface\\Rescue.wav", false, false, false, 10, 10, ""))
    set number[11] = GetHandleId(LoadSoundHandle(ht, 11, 1))
    call SaveRegionHandle(ht, 12, 1, MadeRegion())
    set number[12] = GetHandleId(LoadRegionHandle(ht, 12, 1))
    call SaveBooleanExprHandle(ht, 13, 1, And(Condition(function Yes), Condition(function Yes)))
    set number[13] = GetHandleId(LoadBooleanExprHandle(ht, 13, 1))
    call SaveDialogHandle(ht, 14, 1, DialogCreate())
    set number[14] = GetHandleId(LoadDialogHandle(ht, 14, 1))
    call SaveButtonHandle(ht, 15, 1, DialogAddButton(LoadDialogHandle(ht, 14, 1), "a", 0))
    set number[15] = GetHandleId(LoadButtonHandle(ht, 15, 1))
    call SaveTimerDialogHandle(ht, 16, 1, CreateTimerDialog(LoadTimerHandle(ht, 5, 1)))
    set number[16] = GetHandleId(LoadTimerDialogHandle(ht, 16, 1))
    call SaveHashtableHandle(ht, 17, 1, MadeTable())
    set number[17] = GetHandleId(LoadHashtableHandle(ht, 17, 1))
    call SaveTextTagHandle(ht, 18, 1, CreateTextTag())
    set number[18] = GetHandleId(LoadTextTagHandle(ht, 18, 1))
    call SaveLightningHandle(ht, 19, 1, AddLightning("CLPB", false, 0.0, 0.0, 9.0, 9.0))
    set number[19] = GetHandleId(LoadLightningHandle(ht, 19, 1))
    call SaveFogModifierHandle(ht, 20, 1, CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, LoadRectHandle(ht, 2, 1), false, false))
    set number[20] = GetHandleId(LoadFogModifierHandle(ht, 20, 1))
    call SaveQuestHandle(ht, 21, 1, CreateQuest())
    set number[21] = GetHandleId(LoadQuestHandle(ht, 21, 1))
    call SaveQuestItemHandle(ht, 22, 1, QuestCreateItem(LoadQuestHandle(ht, 21, 1)))
    set number[22] = GetHandleId(LoadQuestItemHandle(ht, 22, 1))
    call SaveMultiboardHandle(ht, 23, 1, MadeBoard())
    set number[23] = GetHandleId(LoadMultiboardHandle(ht, 23, 1))
    call SaveMultiboardItemHandle(ht, 24, 1, MultiboardGetItem(LoadMultiboardHandle(ht, 23, 1), 0, 0))
    set number[24] = GetHandleId(LoadMultiboardItemHandle(ht, 24, 1))
    call SaveLeaderboardHandle(ht, 25, 1, CreateLeaderboard())
    set number[25] = GetHandleId(LoadLeaderboardHandle(ht, 25, 1))
    call SaveUnitPoolHandle(ht, 26, 1, CreateUnitPool())
    set number[26] = GetHandleId(LoadUnitPoolHandle(ht, 26, 1))
    call SaveItemPoolHandle(ht, 27, 1, CreateItemPool())
    set number[27] = GetHandleId(LoadItemPoolHandle(ht, 27, 1))
    call SaveTriggerActionHandle(ht, 28, 1, TriggerAddAction(LoadTriggerHandle(ht, 6, 1), function Nothing))
    set number[28] = GetHandleId(LoadTriggerActionHandle(ht, 28, 1))
    call SaveTriggerConditionHandle(ht, 29, 1, TriggerAddCondition(LoadTriggerHandle(ht, 6, 1), Condition(function Yes)))
    set number[29] = GetHandleId(LoadTriggerConditionHandle(ht, 29, 1))
    call SaveTriggerEventHandle(ht, 30, 1, TriggerRegisterTimerEvent(LoadTriggerHandle(ht, 6, 1), 500.0, false))
    set number[30] = GetHandleId(LoadTriggerEventHandle(ht, 30, 1))
    call SaveImageHandle(ht, 31, 1, CreateImage("ReplaceableTextures\\Selection\\SelectionCircleLarge.blp", 64.0, 64.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 2))
    set number[31] = GetHandleId(LoadImageHandle(ht, 31, 1))
    call SaveUbersplatHandle(ht, 32, 1, CreateUbersplat(0.0, 0.0, "HMED", 255, 255, 255, 255, false, false))
    set number[32] = GetHandleId(LoadUbersplatHandle(ht, 32, 1))
    call SaveTrackableHandle(ht, 33, 1, CreateTrackable("units\\human\\Peasant\\Peasant.mdl", 0.0, 0.0, 0.0))
    set number[33] = GetHandleId(LoadTrackableHandle(ht, 33, 1))
    call SaveDefeatConditionHandle(ht, 34, 1, CreateDefeatCondition())
    set number[34] = GetHandleId(LoadDefeatConditionHandle(ht, 34, 1))
    call SavePlayerHandle(ht, 35, 1, Player(3))
    set number[35] = GetHandleId(LoadPlayerHandle(ht, 35, 1))
    call SaveFogStateHandle(ht, 36, 1, FOG_OF_WAR_FOGGED)
    set number[36] = GetHandleId(LoadFogStateHandle(ht, 36, 1))
endfunction

function Read takes nothing returns nothing
    call Row("location", 1, LoadLocationHandle(ht, 1, 1), " answers " + R2S(GetLocationX(LoadLocationHandle(ht, 1, 1))) + R2S(GetLocationY(LoadLocationHandle(ht, 1, 1))))
    call Row("rect", 2, LoadRectHandle(ht, 2, 1), " answers " + R2S(GetRectMaxX(LoadRectHandle(ht, 2, 1))))
    call Row("force", 3, LoadForceHandle(ht, 3, 1), " answers " + B(IsPlayerInForce(Player(1), LoadForceHandle(ht, 3, 1))) + B(IsPlayerInForce(Player(2), LoadForceHandle(ht, 3, 1))))
    call Row("group", 4, LoadGroupHandle(ht, 4, 1), " answers " + B(FirstOfGroup(LoadGroupHandle(ht, 4, 1)) == footman))
    call Row("timer", 5, LoadTimerHandle(ht, 5, 1), " answers " + R2S(TimerGetTimeout(LoadTimerHandle(ht, 5, 1))))
    call Row("trigger", 6, LoadTriggerHandle(ht, 6, 1), " answers " + B(IsTriggerEnabled(LoadTriggerHandle(ht, 6, 1))))
    call Row("unit", 7, LoadUnitHandle(ht, 7, 1), " answers " + B(GetUnitTypeId(LoadUnitHandle(ht, 7, 1)) == 'hpea'))
    call Row("item", 8, LoadItemHandle(ht, 8, 1), " answers " + B(GetItemTypeId(LoadItemHandle(ht, 8, 1)) == 'ratf'))
    call Row("destructable", 9, LoadDestructableHandle(ht, 9, 1), " answers " + B(GetDestructableTypeId(LoadDestructableHandle(ht, 9, 1)) == 'LTlt'))
    call Row("effect", 10, LoadEffectHandle(ht, 10, 1), "")
    call Row("sound", 11, LoadSoundHandle(ht, 11, 1), " answers " + I2S(GetSoundDuration(LoadSoundHandle(ht, 11, 1))))
    call Row("region", 12, LoadRegionHandle(ht, 12, 1), " answers " + B(IsPointInRegion(LoadRegionHandle(ht, 12, 1), 32.0, 32.0)))
    call Row("boolexpr", 13, LoadBooleanExprHandle(ht, 13, 1), "")
    call Row("dialog", 14, LoadDialogHandle(ht, 14, 1), "")
    call Row("button", 15, LoadButtonHandle(ht, 15, 1), "")
    call Row("timer dialog", 16, LoadTimerDialogHandle(ht, 16, 1), " answers " + B(IsTimerDialogDisplayed(LoadTimerDialogHandle(ht, 16, 1))))
    call Row("hashtable", 17, LoadHashtableHandle(ht, 17, 1), " answers " + I2S(LoadInteger(LoadHashtableHandle(ht, 17, 1), 1, 1)))
    call Row("text tag", 18, LoadTextTagHandle(ht, 18, 1), "")
    call Row("lightning", 19, LoadLightningHandle(ht, 19, 1), " answers " + R2S(GetLightningColorR(LoadLightningHandle(ht, 19, 1))))
    call Row("fog modifier", 20, LoadFogModifierHandle(ht, 20, 1), "")
    call Row("quest", 21, LoadQuestHandle(ht, 21, 1), " answers " + B(IsQuestEnabled(LoadQuestHandle(ht, 21, 1))))
    call Row("quest item", 22, LoadQuestItemHandle(ht, 22, 1), " answers " + B(IsQuestItemCompleted(LoadQuestItemHandle(ht, 22, 1))))
    call Row("multiboard", 23, LoadMultiboardHandle(ht, 23, 1), " answers " + I2S(MultiboardGetRowCount(LoadMultiboardHandle(ht, 23, 1))))
    call Row("multiboard item", 24, LoadMultiboardItemHandle(ht, 24, 1), "")
    call Row("leaderboard", 25, LoadLeaderboardHandle(ht, 25, 1), " answers " + I2S(LeaderboardGetItemCount(LoadLeaderboardHandle(ht, 25, 1))))
    call Row("unit pool", 26, LoadUnitPoolHandle(ht, 26, 1), "")
    call Row("item pool", 27, LoadItemPoolHandle(ht, 27, 1), "")
    call Row("action", 28, LoadTriggerActionHandle(ht, 28, 1), "")
    call Row("condition", 29, LoadTriggerConditionHandle(ht, 29, 1), "")
    call Row("event", 30, LoadTriggerEventHandle(ht, 30, 1), "")
    call Row("image", 31, LoadImageHandle(ht, 31, 1), "")
    call Row("ubersplat", 32, LoadUbersplatHandle(ht, 32, 1), "")
    call Row("trackable", 33, LoadTrackableHandle(ht, 33, 1), "")
    call Row("defeat condition", 34, LoadDefeatConditionHandle(ht, 34, 1), "")
    call Row("player", 35, LoadPlayerHandle(ht, 35, 1), " answers " + I2S(GetPlayerId(LoadPlayerHandle(ht, 35, 1))))
    call Row("fog state", 36, LoadFogStateHandle(ht, 36, 1), " answers " + B(LoadFogStateHandle(ht, 36, 1) == FOG_OF_WAR_FOGGED))
endfunction

function Texts takes nothing returns nothing
    local string s = "0123456789abcdef"
    local integer i = 0
    loop
        exitwhen i == 9
        call SaveStr(ht, 900, i, s)
        call P("a text of " + I2S(StringLength(s)) + " comes back with " + I2S(StringLength(LoadStr(ht, 900, i))) + " same " + B(LoadStr(ht, 900, i) == s))
        set s = s + s
        set i = i + 1
    endloop
endfunction

function Fill takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 5000
        call SaveInteger(ht, 901, filled, filled + 1)
        set filled = filled + 1
        set i = i + 1
    endloop
    if filled == 100000 then
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Filled takes integer i returns nothing
    call P("entry " + I2S(i) + " of the filled table is " + I2S(LoadInteger(ht, 901, i)))
endfunction

function Died takes nothing returns nothing
    set dead = dead + 1
    call SaveWidgetHandle(ht, 902, dead, GetTriggerWidget())
endfunction

function Ordered takes nothing returns nothing
    call SaveWidgetHandle(ht, 902, 3, GetOrderTarget())
endfunction

function MakeWidgets takes nothing returns nothing
    local trigger dying = CreateTrigger()
    local trigger ordered = CreateTrigger()
    set walker = CreateUnit(Player(15), 'hfoo', 200.0, 0.0, 0.0)
    set peasant = CreateUnit(Player(15), 'hpea', 400.0, 0.0, 0.0)
    set tree = CreateDestructable('LTlt', 600.0, 0.0, 0.0, 1.0, 0)
    call TriggerRegisterDeathEvent(dying, peasant)
    call TriggerRegisterDeathEvent(dying, tree)
    call TriggerAddAction(dying, function Died)
    call TriggerRegisterUnitEvent(ordered, walker, EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerAddAction(ordered, function Ordered)
    call IssueTargetOrder(walker, "move", peasant)
    call KillUnit(peasant)
    call KillDestructable(tree)
    call SaveWidgetHandle(ht, 902, 4, walker)
    call SaveAgentHandle(ht, 902, 5, walker)
endfunction

function Found takes string name, integer i, widget w returns nothing
    call P(name + " as a unit " + B(LoadUnitHandle(ht, 902, i) == w) + " as a destructable " + B(LoadDestructableHandle(ht, 902, i) == w) + " as an item " + B(LoadItemHandle(ht, 902, i) == w) + " as a widget " + B(LoadWidgetHandle(ht, 902, i) == w))
endfunction

function Widgets takes nothing returns nothing
    call Found("the dying unit of GetTriggerWidget loads", 1, peasant)
    call Found("the dying tree of GetTriggerWidget loads", 2, tree)
    call Found("the unit of GetOrderTarget loads", 3, peasant)
    call Found("a unit saved as a widget loads", 4, walker)
    call Found("a unit saved as an agent loads", 5, walker)
endfunction

function Tables takes nothing returns integer
    local hashtable t
    local integer n = 0
    loop
        exitwhen n == 400
        set t = InitHashtable()
        exitwhen t == null
        call SaveInteger(t, 1, 1, n)
        set many[n] = t
        set n = n + 1
    endloop
    set t = null
    return n
endfunction

function Limits takes nothing returns nothing
    local hashtable flushed
    call P("hashtables beside the two that are there " + I2S(Tables()))
    set flushed = many[3]
    call FlushParentHashtable(many[3])
    call FlushParentHashtable(many[4])
    call SaveInteger(flushed, 1, 1, 77)
    call P("a flushed one is null " + B(flushed == null) + " and gives " + I2S(LoadInteger(flushed, 1, 1)))
    call P("right after flushing two there is room for " + I2S(Tables()))
    call SaveInteger(flushed, 1, 1, 77)
    call P("then the flushed one gives " + I2S(LoadInteger(flushed, 1, 1)) + ", the new ones " + I2S(LoadInteger(many[0], 1, 1)) + " and " + I2S(LoadInteger(many[1], 1, 1)))
    set flushed = null
endfunction

function Report takes nothing returns nothing
    call ExecuteFunc("Read")
    call ExecuteFunc("Texts")
    call Filled(0)
    call Filled(65536)
    call Filled(99999)
    call ExecuteFunc("Widgets")
    call ExecuteFunc("Limits")
    call Preload("PROBE done S end")
    call PreloadGenEnd("hashtable-entries.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set ht = InitHashtable()
    set footman = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)
    call ExecuteFunc("Make")
    call ExecuteFunc("MakeWidgets")
    call TimerStart(CreateTimer(), 0.05, true, function Fill)
    call TimerStart(CreateTimer(), 3.00, false, function Report)
endfunction
