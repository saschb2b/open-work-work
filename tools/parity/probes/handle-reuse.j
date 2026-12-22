//===========================================================================
// PROBE (issue #2897): when 1.29.2 gives the number of a destroyed object to a later one. Each case makes objects,
// destroys them and drops the variables in its own way. "ids" are the numbers its objects got and "new" the numbers of
// four locations made after it, both as offsets from the last number given before the case, so a number in both was
// used again. "now" makes the four in the same thread, "later" 0.1 s after the case. "late" rows are numbers that came
// free only after that. The result is in docs/games/warcraft-3/handle-numbers.md.
//   python3 tools/oww.py parity handle-reuse --ensure
//===========================================================================
// globals
//    integer hTop = 0
//    integer hBase = 0
//    integer hCase = 0
//    integer hKeeps = 0
//    boolean hWait = false
//    string hName = ""
//    string hIds = ""
//    location array hKeep
//    location array hArr
//    location hLoc = null
//    location hLoc2 = null
//    handle hAny = null
//    unit hUnit = null
//    group hGroup = null
//    trigger hTrig = null
//    hashtable hTable = null
//    integer hSteps = 0
// endglobals

function HNop takes nothing returns nothing
endfunction
function HTrue takes nothing returns boolean
    return true
endfunction
function HTrue2 takes nothing returns boolean
    return true
endfunction
function HTrue3 takes nothing returns boolean
    return true
endfunction
function HTrue4 takes nothing returns boolean
    return true
endfunction
function HNew takes nothing returns integer
    local integer n
    set hKeep[hKeeps] = Location(0.0, 0.0)
    set n = GetHandleId(hKeep[hKeeps])
    set hKeeps = hKeeps + 1
    if n > hTop then
        set hTop = n
    endif
    return n
endfunction
function HNote takes integer n returns nothing
    set hIds = hIds + " " + I2S(n - hBase)
    if n > hTop then
        set hTop = n
    endif
endfunction
// Uses up every number that came free since the last row, so the next case starts on fresh ones.
function HDrain takes nothing returns nothing
    local integer top = hTop
    local integer n
    local string s = ""
    loop
        set n = HNew()
        exitwhen n > top
        set s = s + " " + I2S(n - hBase)
    endloop
    if s != "" then
        call Preload("PROBE " + hName + " late" + s)
    endif
    set hBase = hTop
    set hIds = ""
endfunction
function HReport takes string when returns nothing
    local string s = "PROBE " + hName + " " + when + " ids" + hIds + " new"
    set s = s + " " + I2S(HNew() - hBase)
    set s = s + " " + I2S(HNew() - hBase)
    set s = s + " " + I2S(HNew() - hBase)
    set s = s + " " + I2S(HNew() - hBase)
    call Preload(s)
endfunction

// Locations and variables.
function R_LocNull takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call RemoveLocation(l)
    set l = null
endfunction
function R_LocNoNull takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call RemoveLocation(l)
endfunction
function R_LocNoDestroy takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    set l = null
endfunction
function R_LocExpr takes nothing returns nothing
    call RemoveLocation(Location(0.0, 0.0))
endfunction
function R_LocGlobal takes nothing returns nothing
    set hLoc = Location(0.0, 0.0)
    call HNote(GetHandleId(hLoc))
    call RemoveLocation(hLoc)
endfunction
function R_LocGlobalNull takes nothing returns nothing
    set hLoc = null
endfunction
function R_LocOrder takes nothing returns nothing
    local location a = Location(0.0, 0.0)
    local location b = Location(0.0, 0.0)
    local location c = Location(0.0, 0.0)
    call HNote(GetHandleId(a))
    call HNote(GetHandleId(b))
    call HNote(GetHandleId(c))
    call RemoveLocation(a)
    call RemoveLocation(b)
    call RemoveLocation(c)
    set a = null
    set b = null
    set c = null
endfunction
function R_LocOrderBack takes nothing returns nothing
    local location a = Location(0.0, 0.0)
    local location b = Location(0.0, 0.0)
    local location c = Location(0.0, 0.0)
    call HNote(GetHandleId(a))
    call HNote(GetHandleId(b))
    call HNote(GetHandleId(c))
    call RemoveLocation(a)
    call RemoveLocation(b)
    call RemoveLocation(c)
    set c = null
    set b = null
    set a = null
endfunction
function R_LocNullFirst takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    set hLoc = l
    call HNote(GetHandleId(l))
    set l = null
    call RemoveLocation(hLoc)
    set hLoc = null
endfunction
function HTake takes location p returns nothing
    call HNote(GetHandleId(p))
    call RemoveLocation(p)
endfunction
function HTakeNull takes location p returns nothing
    call HNote(GetHandleId(p))
    call RemoveLocation(p)
    set p = null
endfunction
function HTakeSet takes location p returns nothing
    call HNote(GetHandleId(p))
    call RemoveLocation(p)
    set p = Location(0.0, 0.0)
    call HNote(GetHandleId(p))
    call RemoveLocation(p)
endfunction
function R_Arg takes nothing returns nothing
    call HTake(Location(0.0, 0.0))
endfunction
function R_ArgNull takes nothing returns nothing
    call HTakeNull(Location(0.0, 0.0))
endfunction
function R_ArgSet takes nothing returns nothing
    call HTakeSet(Location(0.0, 0.0))
endfunction
function HMake takes nothing returns location
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    return l
endfunction
function HMakeGlobal takes nothing returns location
    set hLoc = Location(0.0, 0.0)
    call HNote(GetHandleId(hLoc))
    return hLoc
endfunction
function HMakePlain takes nothing returns location
    return Location(0.0, 0.0)
endfunction
function R_ReturnLocal takes nothing returns nothing
    call RemoveLocation(HMake())
endfunction
function R_ReturnGlobal takes nothing returns nothing
    call RemoveLocation(HMakeGlobal())
    set hLoc = null
endfunction
function R_ReturnPlain takes nothing returns nothing
    call RemoveLocation(HMakePlain())
endfunction
function R_Array takes nothing returns nothing
    set hArr[5] = Location(0.0, 0.0)
    call HNote(GetHandleId(hArr[5]))
    call RemoveLocation(hArr[5])
    set hArr[5] = null
endfunction
function R_LocalArray takes nothing returns nothing
    local location array a
    set a[5] = Location(0.0, 0.0)
    call HNote(GetHandleId(a[5]))
    call RemoveLocation(a[5])
endfunction
function R_LocalArrayNull takes nothing returns nothing
    local location array a
    set a[5] = Location(0.0, 0.0)
    call HNote(GetHandleId(a[5]))
    call RemoveLocation(a[5])
    set a[5] = null
endfunction
function R_Reassign takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call RemoveLocation(l)
    set l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call RemoveLocation(l)
    set l = null
endfunction
function R_SelfSet takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    set l = l
    call RemoveLocation(l)
    set l = null
endfunction
function R_HandleVar takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    set hAny = l
    call HNote(GetHandleId(l))
    call RemoveLocation(l)
    set l = null
endfunction
function R_HandleVarNull takes nothing returns nothing
    set hAny = null
endfunction
function R_Twice takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call RemoveLocation(l)
    call RemoveLocation(l)
    set l = null
endfunction
function R_HashSave takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call SaveLocationHandle(hTable, 0, 0, l)
    call RemoveLocation(l)
    set l = null
endfunction
function R_HashRemove takes nothing returns nothing
    call RemoveSavedHandle(hTable, 0, 0)
endfunction
function R_HashOver takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call SaveLocationHandle(hTable, 0, 0, l)
    call RemoveLocation(l)
    set l = Location(0.0, 0.0)
    call HNote(GetHandleId(l))
    call SaveLocationHandle(hTable, 0, 0, l)
    call RemoveLocation(l)
    set l = null
endfunction
function R_HashFlush takes nothing returns nothing
    call FlushChildHashtable(hTable, 0)
endfunction

// One destroyed object of every other kind.
function R_Timer takes nothing returns nothing
    local timer t = CreateTimer()
    call HNote(GetHandleId(t))
    call DestroyTimer(t)
    set t = null
endfunction
function R_TimerRun takes nothing returns nothing
    local timer t = CreateTimer()
    call HNote(GetHandleId(t))
    call TimerStart(t, 50.0, false, function HNop)
    call DestroyTimer(t)
    set t = null
endfunction
function HExpired takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
endfunction
function R_TimerExpired takes nothing returns nothing
    local timer t = CreateTimer()
    call HNote(GetHandleId(t))
    call TimerStart(t, 0.01, false, function HExpired)
    set t = null
endfunction
function R_Group takes nothing returns nothing
    local group g = CreateGroup()
    call HNote(GetHandleId(g))
    call DestroyGroup(g)
    set g = null
endfunction
function R_Force takes nothing returns nothing
    local force f = CreateForce()
    call HNote(GetHandleId(f))
    call DestroyForce(f)
    set f = null
endfunction
function R_Rect takes nothing returns nothing
    local rect r = Rect(0.0, 0.0, 64.0, 64.0)
    call HNote(GetHandleId(r))
    call RemoveRect(r)
    set r = null
endfunction
function R_Region takes nothing returns nothing
    local region r = CreateRegion()
    call HNote(GetHandleId(r))
    call RemoveRegion(r)
    set r = null
endfunction
function R_Trigger takes nothing returns nothing
    local trigger t = CreateTrigger()
    call HNote(GetHandleId(t))
    call DestroyTrigger(t)
    set t = null
endfunction
function R_TriggerFull takes nothing returns nothing
    local trigger t = CreateTrigger()
    call HNote(GetHandleId(t))
    call HNote(GetHandleId(TriggerRegisterTimerEvent(t, 900.0, false)))
    call HNote(GetHandleId(TriggerAddAction(t, function HNop)))
    call HNote(GetHandleId(TriggerAddCondition(t, Condition(function HTrue))))
    call DestroyTrigger(t)
    set t = null
endfunction
function R_TriggerEvents takes nothing returns nothing
    local trigger t = CreateTrigger()
    call HNote(GetHandleId(t))
    call HNote(GetHandleId(TriggerRegisterTimerEvent(t, 900.0, false)))
    call HNote(GetHandleId(TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)))
    call HNote(GetHandleId(TriggerRegisterPlayerEvent(t, Player(0), EVENT_PLAYER_LEAVE)))
    call DestroyTrigger(t)
    set t = null
endfunction
function R_TriggerActions takes nothing returns nothing
    local trigger t = CreateTrigger()
    call HNote(GetHandleId(t))
    call HNote(GetHandleId(TriggerAddAction(t, function HNop)))
    call HNote(GetHandleId(TriggerAddAction(t, function HNop)))
    call DestroyTrigger(t)
    set t = null
endfunction
function R_TriggerRemoveAction takes nothing returns nothing
    local triggeraction a = TriggerAddAction(hTrig, function HNop)
    call HNote(GetHandleId(a))
    call TriggerRemoveAction(hTrig, a)
    set a = null
endfunction
function R_TriggerClearActions takes nothing returns nothing
    call HNote(GetHandleId(TriggerAddAction(hTrig, function HNop)))
    call HNote(GetHandleId(TriggerAddAction(hTrig, function HNop)))
    call TriggerClearActions(hTrig)
endfunction
function R_TriggerRemoveCond takes nothing returns nothing
    local triggercondition c = TriggerAddCondition(hTrig, Condition(function HTrue))
    call HNote(GetHandleId(c))
    call TriggerRemoveCondition(hTrig, c)
    set c = null
endfunction
function R_TriggerClearConds takes nothing returns nothing
    call HNote(GetHandleId(TriggerAddCondition(hTrig, Condition(function HTrue))))
    call HNote(GetHandleId(TriggerAddCondition(hTrig, Condition(function HTrue))))
    call TriggerClearConditions(hTrig)
endfunction
function R_Condition takes nothing returns nothing
    local conditionfunc c = Condition(function HTrue2)
    call HNote(GetHandleId(c))
    call DestroyCondition(c)
    set c = null
endfunction
function R_ConditionAgain takes nothing returns nothing
    call HNote(GetHandleId(Condition(function HTrue2)))
endfunction
function R_FilterDrop takes nothing returns nothing
    local filterfunc f = Filter(function HTrue3)
    call HNote(GetHandleId(f))
    set f = null
endfunction
function R_FilterAgain takes nothing returns nothing
    call HNote(GetHandleId(Filter(function HTrue3)))
endfunction
function R_AndDestroy takes nothing returns nothing
    local boolexpr b = And(Condition(function HTrue), Condition(function HTrue))
    call HNote(GetHandleId(b))
    call DestroyBoolExpr(b)
    set b = null
endfunction
function R_NotDestroy takes nothing returns nothing
    local boolexpr c = Condition(function HTrue4)
    local boolexpr b = Not(c)
    call HNote(GetHandleId(c))
    call HNote(GetHandleId(b))
    call DestroyBoolExpr(b)
    call DestroyBoolExpr(c)
    set b = null
    set c = null
endfunction
function R_Dialog takes nothing returns nothing
    local dialog d = DialogCreate()
    call HNote(GetHandleId(d))
    call HNote(GetHandleId(DialogAddButton(d, "a", 0)))
    call HNote(GetHandleId(DialogAddButton(d, "b", 0)))
    call DialogDestroy(d)
    set d = null
endfunction
function R_DialogClear takes nothing returns nothing
    local dialog d = DialogCreate()
    call HNote(GetHandleId(d))
    call HNote(GetHandleId(DialogAddButton(d, "a", 0)))
    call HNote(GetHandleId(DialogAddButton(d, "b", 0)))
    call DialogClear(d)
    set d = null
endfunction
function R_Effect takes nothing returns nothing
    local effect e = AddSpecialEffect("Abilities\\Spells\\Human\\Heal\\HealTarget.mdl", 0.0, 0.0)
    call HNote(GetHandleId(e))
    call DestroyEffect(e)
    set e = null
endfunction
function R_EffectUnit takes nothing returns nothing
    local effect e = AddSpecialEffectTarget("Abilities\\Spells\\Human\\Heal\\HealTarget.mdl", hUnit, "origin")
    call HNote(GetHandleId(e))
    call DestroyEffect(e)
    set e = null
endfunction
function R_Item takes nothing returns nothing
    local item i = CreateItem('ratc', 0.0, 0.0)
    call HNote(GetHandleId(i))
    call RemoveItem(i)
    set i = null
endfunction
function R_Destructable takes nothing returns nothing
    local destructable d = CreateDestructable('LTlt', 512.0, 512.0, 0.0, 1.0, 0)
    call HNote(GetHandleId(d))
    call RemoveDestructable(d)
    set d = null
endfunction
function R_Unit takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    call HNote(GetHandleId(u))
    call RemoveUnit(u)
    set u = null
endfunction
function R_UnitNoNull takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    call HNote(GetHandleId(u))
    call RemoveUnit(u)
endfunction
function R_UnitInGroup takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    call HNote(GetHandleId(u))
    call GroupAddUnit(hGroup, u)
    call RemoveUnit(u)
    set u = null
endfunction
function R_GroupClear takes nothing returns nothing
    call GroupClear(hGroup)
endfunction
function R_UnitInEvent takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    call HNote(GetHandleId(u))
    call HNote(GetHandleId(TriggerRegisterUnitEvent(hTrig, u, EVENT_UNIT_DEATH)))
    call RemoveUnit(u)
    set u = null
endfunction
function R_UnitDies takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'uske', 0.0, 0.0, 0.0)
    call HNote(GetHandleId(u))
    call KillUnit(u)
    set u = null
endfunction
function R_ItemHeld takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'Hpal', 0.0, 0.0, 0.0)
    local item i = CreateItem('ratc', 0.0, 0.0)
    call HNote(GetHandleId(u))
    call HNote(GetHandleId(i))
    call UnitAddItem(u, i)
    call RemoveUnit(u)
    set u = null
    set i = null
endfunction
function R_Quest takes nothing returns nothing
    local quest q = CreateQuest()
    call HNote(GetHandleId(q))
    call HNote(GetHandleId(QuestCreateItem(q)))
    call DestroyQuest(q)
    set q = null
endfunction
function R_Leaderboard takes nothing returns nothing
    local leaderboard b = CreateLeaderboard()
    call HNote(GetHandleId(b))
    call DestroyLeaderboard(b)
    set b = null
endfunction
function R_Multiboard takes nothing returns nothing
    local multiboard b = CreateMultiboard()
    call HNote(GetHandleId(b))
    call DestroyMultiboard(b)
    set b = null
endfunction
function R_MultiboardItem takes nothing returns nothing
    local multiboard b = CreateMultiboard()
    local multiboarditem i
    call HNote(GetHandleId(b))
    call MultiboardSetRowCount(b, 1)
    call MultiboardSetColumnCount(b, 1)
    set i = MultiboardGetItem(b, 0, 0)
    call HNote(GetHandleId(i))
    call MultiboardReleaseItem(i)
    set i = null
    set b = null
endfunction
function R_TimerDialog takes nothing returns nothing
    local timerdialog d = CreateTimerDialog(null)
    call HNote(GetHandleId(d))
    call DestroyTimerDialog(d)
    set d = null
endfunction
function R_FogModifier takes nothing returns nothing
    local fogmodifier f = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, 0.0, 200.0, false, false)
    call HNote(GetHandleId(f))
    call DestroyFogModifier(f)
    set f = null
endfunction
function R_DefeatCondition takes nothing returns nothing
    local defeatcondition d = CreateDefeatCondition()
    call HNote(GetHandleId(d))
    call DestroyDefeatCondition(d)
    set d = null
endfunction
function R_ItemPool takes nothing returns nothing
    local itempool p = CreateItemPool()
    call HNote(GetHandleId(p))
    call DestroyItemPool(p)
    set p = null
endfunction
function R_UnitPool takes nothing returns nothing
    local unitpool p = CreateUnitPool()
    call HNote(GetHandleId(p))
    call DestroyUnitPool(p)
    set p = null
endfunction
function R_Hashtable takes nothing returns nothing
    local hashtable t = InitHashtable()
    call HNote(GetHandleId(t))
    call FlushParentHashtable(t)
    set t = null
endfunction
function R_Sound takes nothing returns nothing
    local sound s = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    call HNote(GetHandleId(s))
    call KillSoundWhenDone(s)
    set s = null
endfunction
function R_SoundPlayed takes nothing returns nothing
    local sound s = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    call HNote(GetHandleId(s))
    call StartSound(s)
    call KillSoundWhenDone(s)
    set s = null
endfunction

function HCaseName takes integer n returns string
    if n < 40 then
        if n == 0 then
            return "LocNull"
        elseif n == 1 then
            return "LocNoNull"
        elseif n == 2 then
            return "LocNoDestroy"
        elseif n == 3 then
            return "LocExpr"
        elseif n == 4 then
            return "LocGlobal"
        elseif n == 5 then
            return "LocGlobalNull"
        elseif n == 6 then
            return "LocOrder"
        elseif n == 7 then
            return "LocOrderBack"
        elseif n == 8 then
            return "LocNullFirst"
        elseif n == 9 then
            return "Arg"
        elseif n == 10 then
            return "ArgNull"
        elseif n == 11 then
            return "ArgSet"
        elseif n == 12 then
            return "ReturnLocal"
        elseif n == 13 then
            return "ReturnGlobal"
        elseif n == 14 then
            return "ReturnPlain"
        elseif n == 15 then
            return "Array"
        elseif n == 16 then
            return "LocalArray"
        elseif n == 17 then
            return "LocalArrayNull"
        elseif n == 18 then
            return "Reassign"
        elseif n == 19 then
            return "SelfSet"
        elseif n == 20 then
            return "HandleVar"
        elseif n == 21 then
            return "HandleVarNull"
        elseif n == 22 then
            return "Twice"
        elseif n == 23 then
            return "HashSave"
        elseif n == 24 then
            return "HashRemove"
        elseif n == 25 then
            return "HashOver"
        elseif n == 26 then
            return "HashFlush"
        elseif n == 27 then
            return "Timer"
        elseif n == 28 then
            return "TimerRun"
        elseif n == 29 then
            return "TimerExpired"
        elseif n == 30 then
            return "Group"
        elseif n == 31 then
            return "Force"
        elseif n == 32 then
            return "Rect"
        elseif n == 33 then
            return "Region"
        elseif n == 34 then
            return "Trigger"
        elseif n == 35 then
            return "TriggerFull"
        elseif n == 36 then
            return "TriggerEvents"
        elseif n == 37 then
            return "TriggerActions"
        elseif n == 38 then
            return "TriggerRemoveAction"
        endif
        return "TriggerClearActions"
    endif
    if n == 40 then
        return "TriggerRemoveCond"
    elseif n == 41 then
        return "TriggerClearConds"
    elseif n == 42 then
        return "Condition"
    elseif n == 43 then
        return "ConditionAgain"
    elseif n == 44 then
        return "FilterDrop"
    elseif n == 45 then
        return "FilterAgain"
    elseif n == 46 then
        return "AndDestroy"
    elseif n == 47 then
        return "NotDestroy"
    elseif n == 48 then
        return "Dialog"
    elseif n == 49 then
        return "DialogClear"
    elseif n == 50 then
        return "Effect"
    elseif n == 51 then
        return "EffectUnit"
    elseif n == 52 then
        return "Item"
    elseif n == 53 then
        return "Destructable"
    elseif n == 54 then
        return "Unit"
    elseif n == 55 then
        return "UnitNoNull"
    elseif n == 56 then
        return "UnitInGroup"
    elseif n == 57 then
        return "GroupClear"
    elseif n == 58 then
        return "UnitInEvent"
    elseif n == 59 then
        return "UnitDies"
    elseif n == 60 then
        return "ItemHeld"
    elseif n == 61 then
        return "Quest"
    elseif n == 62 then
        return "Leaderboard"
    elseif n == 63 then
        return "Multiboard"
    elseif n == 64 then
        return "MultiboardItem"
    elseif n == 65 then
        return "TimerDialog"
    elseif n == 66 then
        return "FogModifier"
    elseif n == 67 then
        return "DefeatCondition"
    elseif n == 68 then
        return "ItemPool"
    elseif n == 69 then
        return "UnitPool"
    elseif n == 70 then
        return "Hashtable"
    elseif n == 71 then
        return "Sound"
    elseif n == 72 then
        return "SoundPlayed"
    endif
    return ""
endfunction

// Two passes over the cases: the first reports in the case's own thread, the second a tick later.
function HStep takes nothing returns nothing
    local boolean now = hCase < 100
    local integer n = hCase
    if hWait then
        call HReport("later")
        set hWait = false
    endif
    call HDrain()
    if not now then
        set n = n - 100
    endif
    set hName = HCaseName(n)
    if hName == "" then
        if now then
            set hCase = 100
            return
        endif
        // What comes free in the seconds after the last case.
        set hSteps = hSteps + 1
        set hName = "End"
        if hSteps < 200 then
            return
        endif
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("handle-reuse.txt")
        return
    endif
    call ExecuteFunc("R_" + hName)
    if now then
        call HReport("now")
    else
        set hWait = true
    endif
    set hCase = hCase + 1
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set hTable = InitHashtable()
    set hGroup = CreateGroup()
    set hTrig = CreateTrigger()
    set hUnit = CreateUnit(Player(0), 'hpea', 1000.0, 0.0, 0.0)
    set hTop = GetHandleId(Player(15))
    call HNew()
    call GetHandleId(Condition(function HTrue))
    call TimerStart(CreateTimer(), 0.10, true, function HStep)
endfunction
