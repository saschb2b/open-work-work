//===========================================================================
// PROBE (issue #2897): what becomes of a trigger event's number in 1.29.2 when what the event is about goes and when
// its trigger does, in which order the numbers of several units, effects or events removed together come back, and
// when those of what a destroy call ends besides its own object do. "free" rows: the number came back that many 0.01 s
// later. "never" rows: it did not come back by the end. "order" rows: which of several numbers came back first, as the
// place of its object in its row's making. "parts" rows: how many ms after the destroy call each number came back.
// The result is in docs/games/warcraft-3/handle-numbers.md.
//   python3 tools/oww.py parity handle-reuse-events --ensure
//===========================================================================
// globals
//    integer hTop = 0
//    integer hKeeps = 0
//    location array hKeep
//    string array hName
//    integer array hStep
//    string array hRow
//    integer array hPlace
//    string array hOrder
//    integer hNow = 0
//    trigger array eTrig
//    timer eTimer = null
//    unit eUnit = null
//    unit eUnit2 = null
//    region eRegion = null
//    dialog eDialog = null
//    dialog eDialog2 = null
//    button eButton = null
//    item eItem = null
//    destructable eTree = null
//    timer pTimer = null
//    timer hTimer = null
//    integer pStep = 0
//    integer pTop = 0
//    string pRow = ""
//    string array pName
//    timer gOwn = CreateTimer()
//    location gTaker = null
//    integer gOwnId = 0
// endglobals

function HNop takes nothing returns nothing
endfunction
function HNew takes nothing returns integer
    set hKeep[hKeeps] = Location(0.0, 0.0)
    set hKeeps = hKeeps + 1
    return GetHandleId(hKeep[hKeeps - 1])
endfunction
function HWatch takes string name, integer id returns nothing
    local integer n = id - 0x100000
    set hName[n] = name
    set hStep[n] = hNow
    if n > hTop then
        set hTop = n
    endif
endfunction
// The number of a row's object number `place`: its row prints the order in which they come back.
function HPlace takes integer row, integer place, integer id returns nothing
    local integer n = id - 0x100000
    set hRow[n] = "x"
    set hPlace[n] = row * 100 + place
    if n > hTop then
        set hTop = n
    endif
endfunction
function HPoll takes nothing returns nothing
    local integer n
    local integer row
    set hNow = hNow + 1
    loop
        set n = HNew() - 0x100000
        exitwhen n > hTop
        if hName[n] != "" and hName[n] != null then
            call Preload("PROBE free " + hName[n] + " after " + I2S(hNow - hStep[n]))
            set hName[n] = ""
        endif
        if hRow[n] == "x" then
            set row = hPlace[n] / 100
            if hOrder[row] == null then
                set hOrder[row] = ""
            endif
            set hOrder[row] = hOrder[row] + " " + I2S(hPlace[n] - row * 100)
            set hRow[n] = ""
        endif
    endloop
    set hTop = n
endfunction

// The events of a trigger that lives on while what they are about goes.
function EMake takes nothing returns nothing
    local event e
    local rect r = Rect(-1024.0, 512.0, -512.0, 1024.0)
    set eTimer = CreateTimer()
    set eUnit = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    set eRegion = CreateRegion()
    set eDialog = DialogCreate()
    set eButton = DialogAddButton(eDialog, "x", 0)
    call RegionAddRect(eRegion, r)
    set eTrig[0] = CreateTrigger()
    set eTrig[1] = CreateTrigger()
    set eTrig[2] = CreateTrigger()
    set eTrig[3] = CreateTrigger()
    set eTrig[4] = CreateTrigger()
    set eTrig[6] = CreateTrigger()
    set eTrig[7] = CreateTrigger()
    set eTrig[8] = CreateTrigger()
    set eTrig[9] = CreateTrigger()
    set eTrig[10] = CreateTrigger()
    set eTrig[11] = CreateTrigger()
    set e = TriggerRegisterTimerExpireEvent(eTrig[0], eTimer)
    call HWatch("event of a destroyed timer", GetHandleId(e))
    set e = TriggerRegisterUnitEvent(eTrig[1], eUnit, EVENT_UNIT_DEATH)
    call HWatch("event of a removed unit", GetHandleId(e))
    set e = TriggerRegisterEnterRegion(eTrig[2], eRegion, null)
    call HWatch("event of a removed region", GetHandleId(e))
    set e = TriggerRegisterDialogEvent(eTrig[3], eDialog)
    call HWatch("event of a destroyed dialog", GetHandleId(e))
    set e = TriggerRegisterDialogButtonEvent(eTrig[4], eButton)
    call HWatch("event of a destroyed dialog's button", GetHandleId(e))
    set eItem = CreateItem('ratc', 0.0, 0.0)
    set e = TriggerRegisterDeathEvent(eTrig[6], eItem)
    call HWatch("event of a removed item", GetHandleId(e))
    set eTree = CreateDestructable('LTlt', 512.0, 512.0, 0.0, 1.0, 0)
    set e = TriggerRegisterDeathEvent(eTrig[7], eTree)
    call HWatch("event of a removed tree", GetHandleId(e))
    set eUnit2 = CreateUnit(Player(15), 'hwat', 0.0, 0.0, 0.0)
    set e = TriggerRegisterUnitEvent(eTrig[8], eUnit2, EVENT_UNIT_SELECTED)
    call HWatch("event of a decayed unit", GetHandleId(e))
    // What these are about lives on.
    set e = TriggerRegisterTimerExpireEvent(eTrig[9], hTimer)
    call HWatch("event of a living timer", GetHandleId(e))
    set eDialog2 = DialogCreate()
    set e = TriggerRegisterDialogEvent(eTrig[10], eDialog2)
    call HWatch("event of a living dialog", GetHandleId(e))
    set e = TriggerRegisterDialogButtonEvent(eTrig[11], DialogAddButton(eDialog2, "x", 0))
    call HWatch("event of a living dialog's button", GetHandleId(e))
    set e = null
    set r = null
endfunction
function EDrop takes nothing returns nothing
    call DestroyTimer(eTimer)
    call RemoveUnit(eUnit)
    call RemoveRegion(eRegion)
    call DialogDestroy(eDialog)
    call RemoveItem(eItem)
    call RemoveDestructable(eTree)
    call KillUnit(eUnit2)
    set eItem = null
    set eTree = null
    set eUnit2 = null
    set eTimer = null
    set eUnit = null
    set eRegion = null
    set eButton = null
    set eDialog = null
endfunction
function ERename takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > hTop
        if hName[i] != "" and hName[i] != null then
            set hName[i] = hName[i] + ", its trigger destroyed"
            set hStep[i] = hNow
        endif
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 11
        if eTrig[i] != null then
            call DestroyTrigger(eTrig[i])
            set eTrig[i] = null
        endif
        set i = i + 1
    endloop
endfunction

// Several of a kind, removed in the order they were made and, the second time, the other way round.
function OGo takes nothing returns nothing
    local unit array u
    local effect array x
    local integer i = 0
    local trigger t = CreateTrigger()
    local event e
    loop
        exitwhen i > 3
        set u[i] = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
        call HPlace(1, i + 1, GetHandleId(u[i]))
        set x[i] = AddSpecialEffect("none.mdl", 0.0, 0.0)
        call HPlace(2, i + 1, GetHandleId(x[i]))
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 3
        call RemoveUnit(u[i])
        set u[i] = null
        call DestroyEffect(x[i])
        set x[i] = null
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 3
        set u[i] = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
        call HPlace(4, i + 1, GetHandleId(u[i]))
        set i = i + 1
    endloop
    loop
        exitwhen i == 0
        set i = i - 1
        call RemoveUnit(u[i])
        set u[i] = null
    endloop
    // A trigger's events: a timer event, a unit event of a unit removed before, a player event, another timer event.
    set u[0] = CreateUnit(Player(15), 'hpea', 0.0, 0.0, 0.0)
    set e = TriggerRegisterTimerEvent(t, 100.0, false)
    call HPlace(3, 1, GetHandleId(e))
    set e = TriggerRegisterUnitEvent(t, u[0], EVENT_UNIT_DEATH)
    call HPlace(3, 2, GetHandleId(e))
    set e = TriggerRegisterPlayerEvent(t, Player(0), EVENT_PLAYER_LEAVE)
    call HPlace(3, 3, GetHandleId(e))
    set e = TriggerRegisterTimerEvent(t, 100.0, false)
    call HPlace(3, 4, GetHandleId(e))
    call HPlace(3, 5, GetHandleId(t))
    set e = null
    call RemoveUnit(u[0])
    set u[0] = null
    set eTrig[5] = t
    set t = null
endfunction
function ODrop takes nothing returns nothing
    call DestroyTrigger(eTrig[5])
    set eTrig[5] = null
endfunction
// Units killed together, whose corpses go together.
function OKill takes nothing returns nothing
    local unit array u
    local integer i = 0
    loop
        exitwhen i > 3
        set u[i] = CreateUnit(Player(15), 'hwat', 0.0, 0.0, 0.0)
        call HPlace(5, i + 1, GetHandleId(u[i]))
        set i = i + 1
    endloop
    loop
        exitwhen i == 0
        set i = i - 1
        call KillUnit(u[i])
        set u[i] = null
    endloop
endfunction

// The number of a destroyed global that is nulled at once goes to a location. Does the timer's own count, which it
// loses at the next step of the clock, come off the location's?
function GOwn takes nothing returns nothing
    set gOwnId = GetHandleId(gOwn)
    call DestroyTimer(gOwn)
    set gOwn = null
    set gTaker = Location(0.0, 0.0)
    if GetHandleId(gTaker) != gOwnId then
        call Preload("PROBE own number not taken")
    endif
endfunction
function GOwnNull takes nothing returns nothing
    set gTaker = null
    if HNew() == gOwnId then
        call Preload("PROBE the taker lost a count to the timer's end")
    else
        call Preload("PROBE the taker kept its count")
    endif
endfunction

// What a destroy call ends besides its own object, looked for every ms: the ms after the call at which each came back.
function PPoll takes nothing returns nothing
    local integer n
    set pStep = pStep + 1
    loop
        set n = HNew() - 0x100000
        exitwhen n > pTop
        if pName[n] != "" and pName[n] != null then
            set pRow = pRow + " " + pName[n] + " " + I2S(pStep)
            set pName[n] = ""
        endif
    endloop
    set pTop = n
    if pStep == 40 then
        call PauseTimer(pTimer)
        call Preload("PROBE parts" + pRow)
    endif
endfunction
function PPart takes string name, integer id returns nothing
    set pName[id - 0x100000] = name
    if id - 0x100000 > pTop then
        set pTop = id - 0x100000
    endif
endfunction
function PStart takes string row returns nothing
    set pStep = 0
    set pRow = " " + row + ":"
    call TimerStart(pTimer, 0.001, true, function PPoll)
endfunction
// The 0.01 s poll takes free numbers too, so it stops meanwhile.
function PStop takes nothing returns nothing
    call PauseTimer(hTimer)
endfunction
function PDone takes nothing returns nothing
    call TimerStart(hTimer, 0.01, true, function HPoll)
endfunction
function PTrue takes nothing returns boolean
    return true
endfunction
function PTrigger takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PPart("trigger", GetHandleId(t))
    call PPart("event", GetHandleId(TriggerRegisterPlayerEvent(t, Player(0), EVENT_PLAYER_LEAVE)))
    call PPart("condition", GetHandleId(TriggerAddCondition(t, Condition(function PTrue))))
    call DestroyTrigger(t)
    set t = null
    call PStart("trigger")
endfunction
function PDialog takes nothing returns nothing
    local dialog d = DialogCreate()
    call PPart("dialog", GetHandleId(d))
    call PPart("button", GetHandleId(DialogAddButton(d, "x", 0)))
    call DialogDestroy(d)
    set d = null
    call PStart("dialog")
endfunction
function PHero takes nothing returns nothing
    local unit u = CreateUnit(Player(15), 'Hpal', 0.0, 0.0, 0.0)
    local item i = CreateItem('ratc', 0.0, 0.0)
    call PPart("hero", GetHandleId(u))
    call PPart("item", GetHandleId(i))
    call UnitAddItem(u, i)
    call RemoveUnit(u)
    set u = null
    set i = null
    call PStart("hero")
endfunction
function PQuest takes nothing returns nothing
    local quest q = CreateQuest()
    local multiboard m = CreateMultiboard()
    local multiboarditem i
    call PPart("quest", GetHandleId(q))
    call PPart("requirement", GetHandleId(QuestCreateItem(q)))
    call MultiboardSetRowCount(m, 1)
    call MultiboardSetColumnCount(m, 1)
    set i = MultiboardGetItem(m, 0, 0)
    call PPart("board", GetHandleId(m))
    call PPart("cell", GetHandleId(i))
    call DestroyQuest(q)
    call MultiboardReleaseItem(i)
    call DestroyMultiboard(m)
    set q = null
    set m = null
    set i = null
    call PStart("quest and multiboard")
endfunction
// The expiry event of a timer destroyed in the thread that destroys its trigger, on either side of it.
function PTimers takes nothing returns nothing
    local trigger t = CreateTrigger()
    local timer x = CreateTimer()
    call HWatch("event whose timer goes just before its trigger", GetHandleId(TriggerRegisterTimerExpireEvent(t, x)))
    call DestroyTimer(x)
    call DestroyTrigger(t)
    set t = CreateTrigger()
    set x = CreateTimer()
    call HWatch("event whose timer goes just after its trigger", GetHandleId(TriggerRegisterTimerExpireEvent(t, x)))
    call DestroyTrigger(t)
    call DestroyTimer(x)
    set t = null
    set x = null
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
    set i = 1
    loop
        exitwhen i > 5
        if hOrder[i] == null then
            set hOrder[i] = " none"
        endif
        set i = i + 1
    endloop
    call Preload("PROBE order units" + hOrder[1])
    call Preload("PROBE order effects" + hOrder[2])
    call Preload("PROBE order units-backwards" + hOrder[4])
    call Preload("PROBE order trigger-events" + hOrder[3])
    call Preload("PROBE order corpses" + hOrder[5])
    call Preload("PROBE done S end")
    call PreloadGenEnd("handle-reuse-events.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set pTimer = CreateTimer()
    set hTimer = CreateTimer()
    call TimerStart(hTimer, 0.01, true, function HPoll)
    call TimerStart(CreateTimer(), 0.505, false, function EMake)
    call TimerStart(CreateTimer(), 0.705, false, function EDrop)
    call TimerStart(CreateTimer(), 1.505, false, function ERename)
    call TimerStart(CreateTimer(), 2.505, false, function OGo)
    call TimerStart(CreateTimer(), 3.505, false, function ODrop)
    call TimerStart(CreateTimer(), 4.505, false, function OKill)
    call TimerStart(CreateTimer(), 5.001, false, function GOwn)
    call TimerStart(CreateTimer(), 5.008, false, function GOwnNull)
    call TimerStart(CreateTimer(), 5.505, false, function PTimers)
    call TimerStart(CreateTimer(), 6.505, false, function PStop)
    call TimerStart(CreateTimer(), 6.601, false, function PTrigger)
    call TimerStart(CreateTimer(), 6.701, false, function PDialog)
    call TimerStart(CreateTimer(), 6.801, false, function PHero)
    call TimerStart(CreateTimer(), 6.901, false, function PQuest)
    call TimerStart(CreateTimer(), 7.0, false, function PDone)
    call TimerStart(CreateTimer(), 12.505, false, function HEnd)
endfunction
