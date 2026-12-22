//===========================================================================
// PROBE (issue #2897): when in 1.29.2 a destroyed object's number comes free. "tick" rows: one timer callback destroys
// a location and callbacks at the same moment and up to 0.1 s later each make a new one. "free" rows: how many 0.05 s
// after its destruction each named object's number came back, in the order the numbers came back. "never" rows: objects
// whose number did not come back by the end. "dropped-" objects are not destroyed, only their last variable is set to
// null; "at once" is a number the next object of the same thread got. The result is in
// docs/games/warcraft-3/handle-numbers.md.
//   python3 tools/oww.py parity handle-reuse-when --ensure --timeout 240
//===========================================================================
// globals
//    integer hTop = 0
//    integer hFirst = 0
//    integer hKeeps = 0
//    location array hKeep
//    string array hName
//    integer array hStep
//    boolean array hFree
//    integer hNow = 0
//    integer aId = 0
//    integer aRun = 0
//    string aRow = ""
//    integer aMain = 0
//    trigger hTrig = null
//    unit hUnit = null
//    unit hHero = null
//    timer hTimer = null
//    timer hTimer2 = null
// endglobals

function HNop takes nothing returns nothing
endfunction
function HTrue1 takes nothing returns boolean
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
function HTrue5 takes nothing returns boolean
    return true
endfunction
function HTrue6 takes nothing returns boolean
    return true
endfunction
function HTrue7 takes nothing returns boolean
    return true
endfunction
function HNew takes nothing returns integer
    set hKeep[hKeeps] = Location(0.0, 0.0)
    set hKeeps = hKeeps + 1
    return GetHandleId(hKeep[hKeeps - 1])
endfunction
// Names the object with this number, destroyed now.
function HWatch takes string name, integer id returns nothing
    set hName[id - hFirst] = name
    set hStep[id - hFirst] = hNow
    set hFree[id - hFirst] = false
    if id > hTop then
        set hTop = id
    endif
endfunction
function HPoll takes nothing returns nothing
    local integer n
    local integer i
    set hNow = hNow + 1
    loop
        set n = HNew()
        exitwhen n > hTop
        set i = n - hFirst
        if hName[i] != "" and hName[i] != null then
            call Preload("PROBE free " + hName[i] + " after " + I2S(hNow - hStep[i]))
            set hName[i] = ""
            set hFree[i] = true
        endif
    endloop
    set hTop = n
endfunction

// Which callback after the destroying one gets the number.
function ANote takes string when returns nothing
    local integer n = HNew()
    if n == aId then
        set aRow = aRow + " " + when
    endif
endfunction
function ADestroy takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    set aRun = aRun + 1
    set aId = GetHandleId(l)
    call RemoveLocation(l)
    set l = null
    call ANote("thread")
endfunction
function ASame takes nothing returns nothing
    call ANote("same")
endfunction
function A001 takes nothing returns nothing
    call ANote("1ms")
endfunction
function A005 takes nothing returns nothing
    call ANote("5ms")
endfunction
function A010 takes nothing returns nothing
    call ANote("10ms")
endfunction
function A020 takes nothing returns nothing
    call ANote("20ms")
endfunction
function A030 takes nothing returns nothing
    call ANote("30ms")
endfunction
function A040 takes nothing returns nothing
    call ANote("40ms")
endfunction
function A050 takes nothing returns nothing
    call ANote("50ms")
endfunction
function A100 takes nothing returns nothing
    call ANote("100ms")
    call Preload("PROBE tick " + I2S(aRun) + aRow)
    set aRow = ""
endfunction
function AStart takes real at returns nothing
    call TimerStart(CreateTimer(), at, false, function ADestroy)
    call TimerStart(CreateTimer(), at, false, function ASame)
    call TimerStart(CreateTimer(), at + 0.001, false, function A001)
    call TimerStart(CreateTimer(), at + 0.005, false, function A005)
    call TimerStart(CreateTimer(), at + 0.010, false, function A010)
    call TimerStart(CreateTimer(), at + 0.020, false, function A020)
    call TimerStart(CreateTimer(), at + 0.030, false, function A030)
    call TimerStart(CreateTimer(), at + 0.040, false, function A040)
    call TimerStart(CreateTimer(), at + 0.050, false, function A050)
    call TimerStart(CreateTimer(), at + 0.100, false, function A100)
endfunction
function AMain takes nothing returns nothing
    if HNew() == aMain then
        call Preload("PROBE tick main free at 0.00")
    else
        call Preload("PROBE tick main not free at 0.00")
    endif
endfunction

// Objects of many kinds destroyed one after the other in one thread.
function BMixed takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    local timer t = CreateTimer()
    local group g = CreateGroup()
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    local item i = CreateItem('ratc', 0.0, 0.0)
    local trigger tr = CreateTrigger()
    local force f = CreateForce()
    local destructable d = CreateDestructable('LTlt', 512.0, 512.0, 0.0, 1.0, 0)
    local rect r = Rect(0.0, 0.0, 64.0, 64.0)
    local region rg = CreateRegion()
    local dialog dl = DialogCreate()
    local location l2 = Location(0.0, 0.0)
    call HWatch("mixed-1-location", GetHandleId(l))
    call HWatch("mixed-2-timer", GetHandleId(t))
    call HWatch("mixed-3-group", GetHandleId(g))
    call HWatch("mixed-4-unit", GetHandleId(u))
    call HWatch("mixed-5-item", GetHandleId(i))
    call HWatch("mixed-6-trigger", GetHandleId(tr))
    call HWatch("mixed-7-force", GetHandleId(f))
    call HWatch("mixed-8-destructable", GetHandleId(d))
    call HWatch("mixed-9-rect", GetHandleId(r))
    call HWatch("mixed-10-region", GetHandleId(rg))
    call HWatch("mixed-11-dialog", GetHandleId(dl))
    call HWatch("mixed-12-location", GetHandleId(l2))
    call RemoveLocation(l)
    call DestroyTimer(t)
    call DestroyGroup(g)
    call RemoveUnit(u)
    call RemoveItem(i)
    call DestroyTrigger(tr)
    call DestroyForce(f)
    call RemoveDestructable(d)
    call RemoveRect(r)
    call RemoveRegion(rg)
    call DialogDestroy(dl)
    call RemoveLocation(l2)
    set l = null
    set t = null
    set g = null
    set u = null
    set i = null
    set tr = null
    set f = null
    set d = null
    set r = null
    set rg = null
    set dl = null
    set l2 = null
endfunction

// Condition and filter functions, each destroyed by another native.
function CBool takes nothing returns nothing
    local conditionfunc c = Condition(function HTrue1)
    local filterfunc f = Filter(function HTrue2)
    local boolexpr b = Condition(function HTrue3)
    local conditionfunc c2 = Condition(function HTrue4)
    local boolexpr n
    local triggercondition tc
    call HWatch("bool-DestroyCondition", GetHandleId(c))
    call HWatch("bool-DestroyFilter", GetHandleId(f))
    call HWatch("bool-DestroyBoolExpr", GetHandleId(b))
    call HWatch("bool-DestroyBoolExpr-conditionfunc", GetHandleId(c2))
    call DestroyCondition(c)
    call DestroyFilter(f)
    call DestroyBoolExpr(b)
    call DestroyBoolExpr(c2)
    set c = null
    set f = null
    set b = null
    set c2 = null
    set b = Condition(function HTrue5)
    call HWatch("bool-expression", GetHandleId(Condition(function HTrue6)))
    call DestroyCondition(Condition(function HTrue6))
    set tc = TriggerAddCondition(hTrig, b)
    call HWatch("bool-in-trigger", GetHandleId(b))
    call DestroyBoolExpr(b)
    set b = null
    set tc = null
    set b = Condition(function HTrue7)
    set n = Or(b, b)
    call HWatch("bool-or", GetHandleId(n))
    call DestroyBoolExpr(n)
    set b = null
    set n = null
endfunction

function DSounds takes nothing returns nothing
    local sound s = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    call HWatch("sound-kill-unplayed", GetHandleId(s))
    call KillSoundWhenDone(s)
    set s = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    call HWatch("sound-kill-played", GetHandleId(s))
    call StartSound(s)
    call KillSoundWhenDone(s)
    set s = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    call HWatch("sound-stop-kill", GetHandleId(s))
    call StartSound(s)
    call StopSound(s, true, false)
    set s = null
endfunction

function EEffect takes string name, string model returns nothing
    local effect e = AddSpecialEffect(model, 0.0, 0.0)
    call HWatch("effect-" + name, GetHandleId(e))
    call DestroyEffect(e)
    set e = null
endfunction
function EEffects takes nothing returns nothing
    local effect e
    call EEffect("HealTarget", "Abilities\\Spells\\Human\\Heal\\HealTarget.mdl")
    call EEffect("ThunderClap", "Abilities\\Spells\\Human\\ThunderClap\\ThunderClapCaster.mdl")
    call EEffect("Doom", "Abilities\\Spells\\Other\\Doom\\DoomTarget.mdl")
    call EEffect("Footman", "units\\human\\Footman\\Footman.mdl")
    call EEffect("missing", "none.mdl")
    call EEffect("empty", "")
    set e = AddSpecialEffectTarget("Abilities\\Spells\\Human\\Heal\\HealTarget.mdl", hUnit, "origin")
    call HWatch("effect-on-unit", GetHandleId(e))
    call DestroyEffect(e)
    set e = null
endfunction

function FKill takes string name, integer id, player p returns nothing
    local unit u = CreateUnit(p, id, 0.0, 0.0, 0.0)
    call HWatch("dead-" + name, GetHandleId(u))
    call KillUnit(u)
    set u = null
endfunction
function FUnits takes nothing returns nothing
    local unit u
    call FKill("peasant", 'hpea', Player(15))
    call FKill("skeleton", 'uske', Player(15))
    call FKill("farm", 'hhou', Player(15))
    call FKill("water-elemental", 'hwat', Player(15))
    call FKill("hero", 'Hpal', Player(15))
    set u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    call KillUnit(u)
    call HWatch("dead-then-removed", GetHandleId(u))
    call RemoveUnit(u)
    set u = CreateUnit(Player(15), 'hwat', 0.0, 0.0, 0.0)
    call HWatch("timed-life", GetHandleId(u))
    call UnitApplyTimedLife(u, 'BHwe', 1.0)
    set u = null
endfunction

function GItems takes nothing returns nothing
    local item i = CreateItem('phea', 0.0, 0.0)
    call HWatch("item-last-charge", GetHandleId(i))
    call SetWidgetLife(hHero, 10.0)
    call UnitAddItem(hHero, i)
    call UnitUseItem(hHero, i)
    set i = CreateItem('tkno', 0.0, 0.0)
    call HWatch("item-tome", GetHandleId(i))
    call UnitAddItem(hHero, i)
    set i = CreateItem('ratc', 0.0, 0.0)
    call HWatch("item-killed", GetHandleId(i))
    call SetWidgetLife(i, 0.0)
    set i = null
endfunction
function GTree takes nothing returns nothing
    local destructable d = CreateDestructable('LTlt', 640.0, 640.0, 0.0, 1.0, 0)
    call HWatch("tree-killed", GetHandleId(d))
    call KillDestructable(d)
    set d = null
endfunction

// An object that is dead and dropped by its variables but still named by another one.
function HRefs takes nothing returns nothing
    local timer t = CreateTimer()
    local timerdialog d = CreateTimerDialog(t)
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    local trigger tr = CreateTrigger()
    call HWatch("timer-of-a-dialog", GetHandleId(t))
    call DestroyTimer(t)
    call TriggerRegisterUnitEvent(tr, u, EVENT_UNIT_DEATH)
    call HWatch("unit-of-an-event", GetHandleId(u))
    call RemoveUnit(u)
    set t = CreateTimer()
    call TriggerRegisterTimerExpireEvent(tr, t)
    call HWatch("timer-of-an-event", GetHandleId(t))
    call DestroyTimer(t)
    set t = null
    set d = null
    set u = null
    set tr = null
endfunction
function HRunOnce takes nothing returns nothing
    call HWatch("trigger-destroys-itself", GetHandleId(GetTriggeringTrigger()))
    call DestroyTrigger(GetTriggeringTrigger())
endfunction
function HOnce takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterTimerEvent(t, 0.01, false)
    call TriggerAddAction(t, function HRunOnce)
    set t = null
endfunction
function HSleeper takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call RemoveLocation(l)
    call TriggerSleepAction(1.0)
    call HWatch("local-over-a-sleep", GetHandleId(l))
    set l = null
endfunction
function HSleep takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerAddAction(t, function HSleeper)
    call TriggerExecute(t)
    set t = null
endfunction

// Objects nobody destroys, whose last variable is dropped. Called right after the drop.
function IDrop takes string name, integer id returns nothing
    if HNew() == id then
        call Preload("PROBE dropped-" + name + " at once")
    else
        call HWatch("dropped-" + name, id)
    endif
endfunction
function IDropTimers takes nothing returns nothing
    local integer id
    local timer t = CreateTimer()
    set id = GetHandleId(t)
    set t = null
    call IDrop("timer", id)
    set hTimer = CreateTimer()
    set id = GetHandleId(hTimer)
    set hTimer = CreateTimer()
    call IDrop("timer-overwritten", id)
    set t = CreateTimer()
    set id = GetHandleId(t)
    call TimerStart(t, 1.0, false, null)
    set t = null
    call IDrop("timer-one-shot-1s", id)
    set t = CreateTimer()
    set id = GetHandleId(t)
    call TimerStart(t, 1.0, false, function HNop)
    set t = null
    call IDrop("timer-one-shot-1s-callback", id)
    set t = CreateTimer()
    set id = GetHandleId(t)
    call TimerStart(t, 1.0, true, function HNop)
    set t = null
    call IDrop("timer-periodic", id)
    set t = CreateTimer()
    set id = GetHandleId(t)
    call TimerStart(t, 1.0, false, function HNop)
    call PauseTimer(t)
    set t = null
    call IDrop("timer-paused", id)
    set hTimer2 = CreateTimer()
    call TimerStart(hTimer2, 0.5, false, function HNop)
    set t = CreateTimer()
    set id = GetHandleId(t)
    call TriggerRegisterTimerExpireEvent(hTrig, t)
    set t = null
    call IDrop("timer-with-an-event", id)
    set t = CreateTimer()
    set id = GetHandleId(t)
    call CreateTimerDialog(t)
    set t = null
    call IDrop("timer-with-a-dialog", id)
    set t = CreateTimer()
    call IDrop("timer-local-not-null", GetHandleId(t))
endfunction
function IDropExpired takes nothing returns nothing
    local integer id = GetHandleId(hTimer2)
    set hTimer2 = null
    call IDrop("timer-expired", id)
endfunction
function IDropAgents takes nothing returns nothing
    local integer id
    local location l = Location(0.0, 0.0)
    local group g = CreateGroup()
    local force f = CreateForce()
    local rect r = Rect(0.0, 0.0, 64.0, 64.0)
    local region rg = CreateRegion()
    local trigger t = CreateTrigger()
    local boolexpr b = And(Condition(function HTrue7), Condition(function HTrue7))
    local dialog d = DialogCreate()
    local quest q = CreateQuest()
    local leaderboard lb = CreateLeaderboard()
    local multiboard mb = CreateMultiboard()
    local timerdialog td = CreateTimerDialog(null)
    local hashtable ht = InitHashtable()
    set id = GetHandleId(l)
    set l = null
    call IDrop("location", id)
    set id = GetHandleId(g)
    set g = null
    call IDrop("group", id)
    set id = GetHandleId(f)
    set f = null
    call IDrop("force", id)
    set id = GetHandleId(r)
    set r = null
    call IDrop("rect", id)
    set id = GetHandleId(rg)
    set rg = null
    call IDrop("region", id)
    set id = GetHandleId(t)
    set t = null
    call IDrop("trigger", id)
    set id = GetHandleId(b)
    set b = null
    call IDrop("boolexpr", id)
    set id = GetHandleId(d)
    set d = null
    call IDrop("dialog", id)
    set id = GetHandleId(q)
    set q = null
    call IDrop("quest", id)
    set id = GetHandleId(lb)
    set lb = null
    call IDrop("leaderboard", id)
    set id = GetHandleId(mb)
    set mb = null
    call IDrop("multiboard", id)
    set id = GetHandleId(td)
    set td = null
    call IDrop("timerdialog", id)
    set id = GetHandleId(ht)
    set ht = null
    call IDrop("hashtable", id)
endfunction
function IDropMore takes nothing returns nothing
    local integer id
    local defeatcondition c = CreateDefeatCondition()
    local itempool ip = CreateItemPool()
    local unitpool up = CreateUnitPool()
    local camerasetup cs = CreateCameraSetup()
    local sound s = CreateSound("Sound\\Interface\\Warning.wav", false, false, false, 10, 10, "")
    local fogmodifier fm = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, 0.0, 200.0, false, false)
    local event e = TriggerRegisterTimerEvent(hTrig, 900.0, false)
    local triggeraction a = TriggerAddAction(hTrig, function HNop)
    local gamecache gc = InitGameCache("reuse.w3v")
    set id = GetHandleId(c)
    set c = null
    call IDrop("defeatcondition", id)
    set id = GetHandleId(ip)
    set ip = null
    call IDrop("itempool", id)
    set id = GetHandleId(up)
    set up = null
    call IDrop("unitpool", id)
    set id = GetHandleId(cs)
    set cs = null
    call IDrop("camerasetup", id)
    set id = GetHandleId(s)
    set s = null
    call IDrop("sound", id)
    set id = GetHandleId(fm)
    set fm = null
    call IDrop("fogmodifier", id)
    set id = GetHandleId(e)
    set e = null
    call IDrop("event", id)
    set id = GetHandleId(a)
    set a = null
    call IDrop("triggeraction", id)
    set id = GetHandleId(gc)
    set gc = null
    call IDrop("gamecache", id)
endfunction

function HEnd takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > hTop - hFirst
        if hName[i] != "" and hName[i] != null then
            call Preload("PROBE never " + hName[i])
        endif
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("handle-reuse-when.txt")
endfunction

function HGo takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.05, true, function HPoll)
    call TimerStart(CreateTimer(), 1.02, false, function BMixed)
    call TimerStart(CreateTimer(), 2.02, false, function CBool)
    call TimerStart(CreateTimer(), 3.02, false, function DSounds)
    call TimerStart(CreateTimer(), 4.02, false, function EEffects)
    call TimerStart(CreateTimer(), 5.02, false, function FUnits)
    call TimerStart(CreateTimer(), 6.02, false, function GItems)
    call TimerStart(CreateTimer(), 6.52, false, function GTree)
    call TimerStart(CreateTimer(), 7.02, false, function HRefs)
    call TimerStart(CreateTimer(), 8.02, false, function HOnce)
    call TimerStart(CreateTimer(), 9.02, false, function HSleep)
    call TimerStart(CreateTimer(), 12.02, false, function IDropTimers)
    call TimerStart(CreateTimer(), 13.02, false, function IDropExpired)
    call TimerStart(CreateTimer(), 14.02, false, function IDropAgents)
    call TimerStart(CreateTimer(), 15.02, false, function IDropMore)
    call TimerStart(CreateTimer(), 110.02, false, function HEnd)
endfunction
function Probe_Start takes nothing returns nothing
    local location l
    call PreloadGenClear()
    call PreloadGenStart()
    set hTrig = CreateTrigger()
    set hUnit = CreateUnit(Player(0), 'hpea', 1000.0, 0.0, 0.0)
    set hHero = CreateUnit(Player(0), 'Hpal', 900.0, 0.0, 0.0)
    set hTop = GetHandleId(Player(15))
    set hFirst = HNew()
    set hTop = hFirst
    set l = Location(0.0, 0.0)
    set aMain = GetHandleId(l)
    call RemoveLocation(l)
    set l = null
    call TimerStart(CreateTimer(), 0.0, false, function AMain)
    call AStart(1.0)
    call AStart(1.313)
    call AStart(1.627)
    call AStart(1.941)
    call TimerStart(CreateTimer(), 3.0, false, function HGo)
endfunction
