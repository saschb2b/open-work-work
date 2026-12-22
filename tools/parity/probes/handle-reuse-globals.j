//===========================================================================
// PROBE (issue #2897): when 1.29.2 gives out the number of an object that a globals block made, such as Blizzard.j's
// `timer bj_lastStartedTimer = CreateTimer()`, and when that of a trigger that destroys itself. "at once": the next
// object of the same thread got the number. "free" rows: it came back that many 0.01 s later. "never" rows: it did not
// come back by the end. "start" rows: the first ms at which what main() or an early callback removed came back. "grid"
// rows: how many ms after its removal, at five places in the clock's 5 ms steps, a number came back. "live" rows: what
// still works of an object whose number was given away. The result is in docs/games/warcraft-3/handle-numbers.md.
//   python3 tools/oww.py parity handle-reuse-globals --ensure
//===========================================================================
// globals
//    integer hTop = 0
//    integer hFirst = 0
//    integer hKeeps = 0
//    location array hKeep
//    string array hName
//    integer array hStep
//    integer hNow = 0
//    integer sTop = 0
//    integer sStep = 0
//    timer sTimer = null
//    string array sName
//    integer sPhaseId = 0
//    integer sPhase = -1
//    boolean gRan = false
//    boolean gFired = false
//    boolean gRan2 = false
//    boolean gFired2 = false
//    boolean gEntered = false
//    integer gFiresId = 0
//    integer gEnterId = 0
//    trigger gTrig2 = null
//    location gTaker = null
//    integer gStaleId = 0
//    timer gStaleTimer = null
//    timer zTimer = null
//    integer zStep = 0
//    integer zTop = 0
//    integer zLoc = 0
//    integer zUnit = 0
//    string zRow = ""
//    gamecache gCache = null
//    trigger hTrig = null
//    hashtable hTable = null
//    timer gNull = CreateTimer()
//    timer gOver = CreateTimer()
//    timer gRun = CreateTimer()
//    integer gRunId = 0
//    timer gCopy = CreateTimer()
//    timer gCopy2 = null
//    timer gLocal = CreateTimer()
//    timer gKept = CreateTimer()
//    timer gDead = CreateTimer()
//    timer gFrom = CreateTimer()
//    timer gFrom2 = gFrom
//    timer gSelf = CreateTimer()
//    timer gTabled = CreateTimer()
//    timer gLate = CreateTimer()
//    group gGroup = CreateGroup()
//    location gLoc = Location(0.0, 0.0)
//    location gLocDead = Location(0.0, 0.0)
//    rect gRect = Rect(0.0, 0.0, 64.0, 64.0)
//    force gForce = CreateForce()
//    region gRegion = CreateRegion()
//    trigger gTrig = CreateTrigger()
//    hashtable gHash = InitHashtable()
//    player gPlayer = Player(9)
//    trigger gFires = CreateTrigger()
//    timer gRun2 = CreateTimer()
//    region gEnter = CreateRegion()
//    timer gStale = CreateTimer()
// endglobals

function HNop takes nothing returns nothing
endfunction
function HNew takes nothing returns integer
    set hKeep[hKeeps] = Location(0.0, 0.0)
    set hKeeps = hKeeps + 1
    return GetHandleId(hKeep[hKeeps - 1])
endfunction
function HWatch takes string name, integer id returns nothing
    set hName[id] = name
    set hStep[id] = hNow
    if id > hTop then
        set hTop = id
    endif
endfunction
// The globals' numbers are below hFirst, so names are kept by the number less 0x100000.
function HWatchId takes string name, integer id returns nothing
    call HWatch(name, id - 0x100000)
endfunction
function HPoll takes nothing returns nothing
    local integer n
    set hNow = hNow + 1
    loop
        set n = HNew() - 0x100000
        exitwhen n > hTop
        if hName[n] != "" and hName[n] != null then
            call Preload("PROBE free " + hName[n] + " after " + I2S(hNow - hStep[n]))
            set hName[n] = ""
        endif
    endloop
    set hTop = n
endfunction
// Called right after a drop.
function HDrop takes string name, integer id returns nothing
    if HNew() == id then
        call Preload("PROBE " + name + " at once")
    else
        call HWatchId(name, id)
    endif
endfunction

// What the first ms of the game remove, looked for every ms.
function SWatch takes string name, integer id returns nothing
    set sName[id - 0x100000] = name
    if id > sTop then
        set sTop = id
    endif
endfunction
function SPoll takes nothing returns nothing
    local integer n
    local location l
    set sStep = sStep + 1
    loop
        set n = HNew()
        exitwhen n > sTop
        if sName[n - 0x100000] != "" and sName[n - 0x100000] != null then
            call Preload("PROBE start " + sName[n - 0x100000] + " at " + I2S(sStep) + "ms")
            set sName[n - 0x100000] = ""
        elseif n == sPhaseId then
            set sPhaseId = 0
        endif
    endloop
    // One location after another, removed as soon as the last one's number came back, shows the steps of the clock.
    if sPhaseId == 0 and sStep >= 20 then
        if sStep - (sStep / 5) * 5 != sPhase then
            set sPhase = sStep - (sStep / 5) * 5
            call Preload("PROBE start numbers come back at 5n + " + I2S(sPhase) + "ms from " + I2S(sStep) + "ms")
        endif
        set l = Location(0.0, 0.0)
        set sPhaseId = GetHandleId(l)
        if sPhaseId > sTop then
            set sTop = sPhaseId
        endif
        call RemoveLocation(l)
        set l = null
    endif
    if sStep == 290 then
        call PauseTimer(sTimer)
    endif
endfunction
function SDrop takes string name returns nothing
    local location l = Location(0.0, 0.0)
    call SWatch(name, GetHandleId(l))
    call RemoveLocation(l)
    set l = null
endfunction
function S000 takes nothing returns nothing
    call SDrop("removed-at-0")
endfunction
function S001 takes nothing returns nothing
    call SDrop("removed-at-1")
endfunction
function S004 takes nothing returns nothing
    call SDrop("removed-at-4")
endfunction
function S005 takes nothing returns nothing
    call SDrop("removed-at-5")
endfunction
function S006 takes nothing returns nothing
    call SDrop("removed-at-6")
endfunction
function S010 takes nothing returns nothing
    call SDrop("removed-at-10")
endfunction
function S012 takes nothing returns nothing
    call SDrop("removed-at-12")
endfunction

// A location and a unit removed together, then every ms the numbers that came back.
function ZPoll takes nothing returns nothing
    local integer n
    set zStep = zStep + 1
    loop
        set n = HNew()
        exitwhen n > zTop
        if n == zLoc then
            set zRow = zRow + " location " + I2S(zStep)
        elseif n == zUnit then
            set zRow = zRow + " unit " + I2S(zStep)
        endif
    endloop
    if zStep == 30 then
        call PauseTimer(zTimer)
        call Preload("PROBE grid" + zRow)
    endif
endfunction
function ZStart takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    set zLoc = GetHandleId(l)
    set zUnit = GetHandleId(u)
    set zTop = zUnit
    if zLoc > zTop then
        set zTop = zLoc
    endif
    set zStep = 0
    set zRow = ""
    call RemoveUnit(u)
    call RemoveLocation(l)
    set l = null
    set u = null
    call TimerStart(zTimer, 0.001, true, function ZPoll)
endfunction

function GRan takes nothing returns nothing
    set gRan = true
endfunction
function GSame takes string what, integer now, integer before returns nothing
    if now == 0 then
        call Preload("PROBE live " + what + " has no number")
    elseif now == before then
        call Preload("PROBE live " + what + " has its old number")
    else
        call Preload("PROBE live " + what + " has a new number")
    endif
endfunction
function GFire takes nothing returns nothing
    set gFired = true
    call GSame("trigger", GetHandleId(GetTriggeringTrigger()), gFiresId)
endfunction
function GRan2 takes nothing returns nothing
    set gRan2 = true
endfunction
function GFire2 takes nothing returns nothing
    set gFired2 = true
endfunction
function GEnter takes nothing returns nothing
    set gEntered = true
    call GSame("region", GetHandleId(GetTriggeringRegion()), gEnterId)
endfunction
function GThrough takes timer t returns nothing
    local timer l = t
    set t = null
    set l = null
endfunction
function GTimers takes nothing returns nothing
    local integer id = GetHandleId(gNull)
    set gNull = null
    call HDrop("global-timer-null", id)
    set id = GetHandleId(gOver)
    set gOver = CreateTimer()
    call HDrop("global-timer-overwritten", id)
    set id = GetHandleId(gOver)
    set gOver = CreateTimer()
    call HDrop("global-timer-overwritten-again", id)
    set gRunId = GetHandleId(gRun)
    call TimerStart(gRun, 0.5, false, function GRan)
    set gRun = null
    call HDrop("global-timer-running", gRunId)
    set id = GetHandleId(gCopy)
    set gCopy2 = gCopy
    set gCopy = null
    call HDrop("global-timer-copied", id)
    set gCopy2 = null
    call HDrop("global-timer-copied-both-null", id)
    set gTrig2 = CreateTrigger()
    call TriggerRegisterTimerExpireEvent(gTrig2, gRun2)
    call TriggerAddAction(gTrig2, function GFire2)
    call TimerStart(gRun2, 0.5, false, function GRan2)
    set gRun2 = null
    set id = GetHandleId(gLocal)
    call GThrough(gLocal)
    call HDrop("global-timer-through-a-local", id)
    set gLocal = null
    call HDrop("global-timer-through-a-local-null", id)
    set id = GetHandleId(gFrom)
    set gFrom = null
    call HDrop("global-from-global", id)
    set gFrom2 = null
    call HDrop("global-from-global-both-null", id)
    set id = GetHandleId(gSelf)
    set gSelf = gSelf
    call HDrop("global-timer-set-to-itself", id)
    set id = GetHandleId(gTabled)
    call SaveTimerHandle(hTable, 1, 1, gTabled)
    set gTabled = null
    call HDrop("global-timer-in-a-table", id)
    call RemoveSavedHandle(hTable, 1, 1)
    call HDrop("global-timer-out-of-the-table", id)
endfunction
// A location takes the number of the destroyed timer that gStale still names. Is it the location that loses a count?
function GStaleNull takes nothing returns nothing
    set gTaker = Location(0.0, 0.0)
    if GetHandleId(gTaker) != gStaleId then
        call Preload("PROBE stale number not taken")
    endif
    set gStale = null
    call HDrop("stale-null", gStaleId)
    set gTaker = null
    call HDrop("stale-null-and-taker-null", gStaleId)
endfunction
function GStale takes nothing returns nothing
    set gStaleId = GetHandleId(gStale)
    call DestroyTimer(gStale)
    call TimerStart(gStaleTimer, 0.007, false, function GStaleNull)
endfunction
function GDestroyed takes nothing returns nothing
    local integer id = GetHandleId(gKept)
    call DestroyTimer(gKept)
    call HDrop("global-timer-destroyed-kept", id)
    set id = GetHandleId(gDead)
    call DestroyTimer(gDead)
    set gDead = null
    call HDrop("global-timer-destroyed-null", id)
    set id = GetHandleId(gLocDead)
    call RemoveLocation(gLocDead)
    set gLocDead = null
    call HDrop("global-location-removed-null", id)
endfunction
function GKinds takes nothing returns nothing
    local integer id = GetHandleId(gGroup)
    set gGroup = null
    call HDrop("global-group", id)
    set id = GetHandleId(gLoc)
    set gLoc = null
    call HDrop("global-location", id)
    set id = GetHandleId(gRect)
    set gRect = null
    call HDrop("global-rect", id)
    set id = GetHandleId(gForce)
    set gForce = null
    call HDrop("global-force", id)
    set id = GetHandleId(gRegion)
    set gRegion = null
    call HDrop("global-region", id)
    set id = GetHandleId(gTrig)
    set gTrig = null
    call HDrop("global-trigger", id)
    set gFiresId = GetHandleId(gFires)
    set id = gFiresId
    call TriggerRegisterTimerEvent(gFires, 0.5, false)
    call TriggerAddAction(gFires, function GFire)
    set gFires = null
    call HDrop("global-trigger-with-event", id)
    set gEnterId = GetHandleId(gEnter)
    set id = gEnterId
    call RegionAddRect(gEnter, Rect(-1024.0, -1024.0, -512.0, -512.0))
    set gTrig2 = CreateTrigger()
    call TriggerRegisterEnterRegion(gTrig2, gEnter, null)
    call TriggerAddAction(gTrig2, function GEnter)
    set gEnter = null
    call HDrop("global-region-with-event", id)
    call CreateUnit(Player(15), 'hpea', -768.0, -768.0, 0.0)
    set id = GetHandleId(gHash)
    set gHash = null
    call HDrop("global-hashtable", id)
    set id = GetHandleId(gPlayer)
    set gPlayer = null
    call HDrop("global-player", id)
    if GetHandleId(Player(9)) == id then
        call Preload("PROBE player keeps its number")
    else
        call Preload("PROBE player has a new number")
    endif
endfunction
// What Random Farm TD's InitTrig_text does.
function GBlizzard takes nothing returns nothing
    local integer id = GetHandleId(bj_lastStartedTimer)
    local event e = TriggerRegisterTimerExpireEventBJ(hTrig, CreateTimerBJ(false, 0.75))
    if GetHandleId(e) == id then
        call Preload("PROBE bj_lastStartedTimer's number goes to the event")
    else
        call HWatchId("bj_lastStartedTimer", id)
    endif
    set id = GetHandleId(bj_lastStartedTimer)
    set e = TriggerRegisterTimerExpireEventBJ(hTrig, CreateTimerBJ(false, 0.75))
    if GetHandleId(e) == id then
        call Preload("PROBE the second one's goes to the event too")
    else
        call HWatchId("bj_lastStartedTimer-second", id)
    endif
    set gCache = InitGameCache("reuse.w3v")
    set id = GetHandleId(gCache)
    call FlushGameCache(gCache)
    set gCache = null
    call HWatchId("flushed-gamecache", id)
    set id = GetHandleId(bj_lastCreatedGroup)
    set bj_lastCreatedGroup = CreateGroup()
    call HDrop("bj_lastCreatedGroup", id)
endfunction

function DWidgets takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    local item i = CreateItem('ratc', 0.0, 0.0)
    local destructable d = CreateDestructable('LTlt', 512.0, 512.0, 0.0, 1.0, 0)
    local effect e = AddSpecialEffect("none.mdl", 0.0, 0.0)
    local integer id = GetHandleId(u)
    set u = null
    call HDrop("dropped-unit", id)
    set id = GetHandleId(i)
    set i = null
    call HDrop("dropped-item", id)
    set id = GetHandleId(d)
    set d = null
    call HDrop("dropped-tree", id)
    set id = GetHandleId(e)
    set e = null
    call HDrop("dropped-effect", id)
    set e = AddSpecialEffect("none.mdl", 0.0, 0.0)
    call HWatchId("destroyed-effect", GetHandleId(e))
    call DestroyEffect(e)
    set e = null
endfunction

// Triggers and locations destroyed inside a trigger.
function TSelf takes nothing returns nothing
    call HWatchId("self-in-action", GetHandleId(GetTriggeringTrigger()))
    call DestroyTrigger(GetTriggeringTrigger())
endfunction
function TSelfWait takes nothing returns nothing
    local integer id = GetHandleId(GetTriggeringTrigger())
    call HWatchId("self-during-its-wait", id)
    call DestroyTrigger(GetTriggeringTrigger())
    call TriggerSleepAction(0.5)
    call HWatchId("self-after-its-wait", id)
endfunction
function TSelfExecute takes nothing returns nothing
    call HWatchId("self-executed", GetHandleId(GetTriggeringTrigger()))
    call DestroyTrigger(GetTriggeringTrigger())
endfunction
function TSelfCondition takes nothing returns boolean
    call HWatchId("self-in-condition", GetHandleId(GetTriggeringTrigger()))
    call DestroyTrigger(GetTriggeringTrigger())
    return false
endfunction
// A thread that sleeps after what its event is about was removed, and one that a dead trigger's action started.
function TUnitWait takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerUnit())
    call HWatchId("event-unit-during-the-wait", id)
    call RemoveUnit(GetTriggerUnit())
    call TriggerSleepAction(0.5)
    call HWatchId("event-unit-after-the-wait", id)
endfunction
function TTimerWait takes nothing returns nothing
    local integer id = GetHandleId(GetExpiredTimer())
    call HWatchId("event-timer-during-the-wait", id)
    call DestroyTimer(GetExpiredTimer())
    call TriggerSleepAction(0.5)
    call HWatchId("event-timer-after-the-wait", id)
endfunction
function TKillerWait takes nothing returns nothing
    local integer id = GetHandleId(GetKillingUnit())
    call HWatchId("event-killer-during-the-wait", id)
    call RemoveUnit(GetKillingUnit())
    call TriggerSleepAction(0.5)
    call HWatchId("event-killer-after-the-wait", id)
endfunction
function TTargetWait takes nothing returns nothing
    local integer id = GetHandleId(GetOrderTargetUnit())
    call HWatchId("event-target-during-the-wait", id)
    call RemoveUnit(GetOrderTargetUnit())
    call TriggerSleepAction(0.5)
    call HWatchId("event-target-after-the-wait", id)
endfunction
function TItemWait takes nothing returns nothing
    local integer id = GetHandleId(GetManipulatedItem())
    call HWatchId("event-item-during-the-wait", id)
    call RemoveItem(GetManipulatedItem())
    call TriggerSleepAction(0.5)
    call HWatchId("event-item-after-the-wait", id)
endfunction
function TRegionWait takes nothing returns nothing
    local integer id = GetHandleId(GetTriggeringRegion())
    call HWatchId("event-region-during-the-wait", id)
    call RemoveRegion(GetTriggeringRegion())
    call TriggerSleepAction(0.5)
    call HWatchId("event-region-after-the-wait", id)
endfunction
// The thread that removes the unit is not the one whose event names it.
function TOtherWait takes nothing returns nothing
    local integer id = GetHandleId(GetTriggerUnit())
    call TriggerSleepAction(0.5)
    call HWatchId("unit-removed-by-another-after-the-wait", id)
endfunction
function TWaiter takes nothing returns nothing
    local integer id = GetHandleId(GetTriggeringTrigger())
    call TriggerSleepAction(0.5)
    if id != 0 then
        call HWatchId("trigger-after-an-executed-wait", id)
    endif
endfunction
function TSelfWaiter takes nothing returns nothing
    call HWatchId("trigger-during-an-executed-wait", GetHandleId(GetTriggeringTrigger()))
    call DestroyTrigger(GetTriggeringTrigger())
    call ExecuteFunc("TWaiter")
endfunction
function TLocation takes nothing returns nothing
    local location l = Location(0.0, 0.0)
    call HWatchId("location-in-action", GetHandleId(l))
    call RemoveLocation(l)
    set l = null
endfunction
function TEvents takes nothing returns nothing
    local trigger t = CreateTrigger()
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    local unit v = CreateUnit(Player(14), 'hpea', 0.0, 0.0, 0.0)
    local region g = CreateRegion()
    local rect r = Rect(-1024.0, 512.0, -512.0, 1024.0)
    call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DEATH)
    call TriggerAddAction(t, function TKillerWait)
    call UnitDamageTarget(u, v, 10000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    set u = CreateUnit(Player(15), 'hfoo', 0.0, 0.0, 0.0)
    set v = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerAddAction(t, function TTargetWait)
    call IssueTargetOrder(u, "smart", v)
    set v = null
    set u = CreateUnit(Player(15), 'Hpal', 0.0, 0.0, 0.0)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_PICKUP_ITEM)
    call TriggerAddAction(t, function TItemWait)
    call UnitAddItem(u, CreateItem('ratc', 0.0, 0.0))
    set t = CreateTrigger()
    call RegionAddRect(g, r)
    call TriggerRegisterEnterRegion(t, g, null)
    call TriggerAddAction(t, function TRegionWait)
    call CreateUnit(Player(15), 'hpea', -768.0, 768.0, 0.0)
    set u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_ORDER)
    call TriggerAddAction(t, function TOtherWait)
    call IssueImmediateOrder(u, "stop")
    call HWatchId("unit-removed-by-another-during-the-wait", GetHandleId(u))
    call RemoveUnit(u)
    set u = null
    set g = null
    set r = null
    set t = null
endfunction
function TGo takes nothing returns nothing
    local trigger t = CreateTrigger()
    local unit u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    local timer x = CreateTimer()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_ORDER)
    call TriggerAddAction(t, function TUnitWait)
    call IssueImmediateOrder(u, "stop")
    set u = null
    set t = CreateTrigger()
    call TriggerRegisterTimerExpireEvent(t, x)
    call TriggerAddAction(t, function TTimerWait)
    call TimerStart(x, 0.6, false, null)
    set x = null
    set t = CreateTrigger()
    call TriggerRegisterTimerEvent(t, 0.7, false)
    call TriggerAddAction(t, function TSelfWaiter)
    set t = CreateTrigger()
    call TriggerRegisterTimerEvent(t, 0.1, false)
    call TriggerAddAction(t, function TSelf)
    set t = CreateTrigger()
    call TriggerRegisterTimerEvent(t, 0.2, false)
    call TriggerAddAction(t, function TSelfWait)
    set t = CreateTrigger()
    call TriggerRegisterTimerEvent(t, 0.3, false)
    call TriggerAddCondition(t, Condition(function TSelfCondition))
    set t = CreateTrigger()
    call TriggerRegisterTimerEvent(t, 0.4, false)
    call TriggerAddAction(t, function TLocation)
    set t = CreateTrigger()
    call TriggerAddAction(t, function TSelfExecute)
    call TriggerExecute(t)
    set t = null
endfunction

function HEnd takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > hTop
        if hName[i] != "" and hName[i] != null then
            call Preload("PROBE never " + hName[i])
        endif
        set i = i + 1
    endloop
    if not gRan then
        call Preload("PROBE never expired: the running timer")
    endif
    if not gFired then
        call Preload("PROBE never fired: the trigger with an event")
    endif
    if not gRan2 then
        call Preload("PROBE never expired: the running timer with an event")
    endif
    if not gFired2 then
        call Preload("PROBE never fired: the event of the running timer")
    endif
    if not gEntered then
        call Preload("PROBE never entered: the region with an event")
    endif
    call Preload("PROBE done S end")
    call PreloadGenEnd("handle-reuse-globals.txt")
endfunction

function HGo takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.01, true, function HPoll)
    call TimerStart(CreateTimer(), 0.505, false, function GTimers)
    call TimerStart(CreateTimer(), 1.505, false, function GDestroyed)
    call TimerStart(CreateTimer(), 2.001, false, function GStale)
    call TimerStart(CreateTimer(), 2.505, false, function GKinds)
    call TimerStart(CreateTimer(), 3.505, false, function GBlizzard)
    call TimerStart(CreateTimer(), 4.505, false, function DWidgets)
    call TimerStart(CreateTimer(), 5.505, false, function TGo)
    call TimerStart(CreateTimer(), 7.505, false, function TEvents)
    call TimerStart(CreateTimer(), 10.505, false, function HEnd)
endfunction
function Probe_Start takes nothing returns nothing
    local location l
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    set hTable = InitHashtable()
    set hTrig = CreateTrigger()
    set gStaleTimer = CreateTimer()
    set l = Location(0.0, 0.0)
    call SWatch("removed-by-main", GetHandleId(l))
    set u = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    call SWatch("unit-removed-by-main", GetHandleId(u))
    call RemoveUnit(u)
    call RemoveLocation(l)
    set l = null
    set u = null
    set sTimer = CreateTimer()
    call TimerStart(sTimer, 0.001, true, function SPoll)
    call TimerStart(CreateTimer(), 0.0, false, function S000)
    call TimerStart(CreateTimer(), 0.001, false, function S001)
    call TimerStart(CreateTimer(), 0.004, false, function S004)
    call TimerStart(CreateTimer(), 0.005, false, function S005)
    call TimerStart(CreateTimer(), 0.006, false, function S006)
    call TimerStart(CreateTimer(), 0.010, false, function S010)
    call TimerStart(CreateTimer(), 0.012, false, function S012)
    set zTimer = CreateTimer()
    call TimerStart(CreateTimer(), 0.300, false, function ZStart)
    call TimerStart(CreateTimer(), 0.401, false, function ZStart)
    call TimerStart(CreateTimer(), 0.502, false, function ZStart)
    call TimerStart(CreateTimer(), 0.603, false, function ZStart)
    call TimerStart(CreateTimer(), 0.704, false, function ZStart)
    call TimerStart(CreateTimer(), 1.0, false, function HGo)
endfunction
