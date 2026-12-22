// PROBE (issue #3215): what corpse-orders.j left open about a Meat Wagon. The map's own units go first. Every line has t, the
// hundredths of a second since the case's order, then
//   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST and the wagon's GetUnitCurrentOrder
//   o, p, t: an order event without a target, at a point and at a target
//   back when the native that gave an order returns, with its answer
//   w every 0.1 s that something changed: the wagon's order, how many corpses it holds, its x and y
// Cases, three corpses aboard: latemove and latestop order that 1.3 s after unloadallcorpses, its cast over and a corpse
// left, twice gives unloadallcorpses again after 0.7 s, death kills the wagon after 1.3 s. behind loads a corpse at the
// wagon's back. age35 to age100 load a Footman killed 3.5, 4.5, 6 and 10 s before. bare gives loadcorpseinstant without a
// target, corpses 200 and 100 away; bare1000 and bare2000 with one that far, barenone with none on the map.
// Run: tools/oww.py parity corpse-orders-late --ensure --timeout 300
//
// globals
//     integer col_case = -1
//     integer col_step = 0
//     unit col_a = null
//     unit array col_u
//     real col_x = 0.0
//     real col_y = 0.0
//     timer col_clock = null
//     timer col_wait = null
//     timer col_look = null
//     string col_last = ""
//     boolean col_quiet = true
// endglobals

function Col_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(col_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Col_Order takes nothing returns nothing
    local string s = "o "
    if col_quiet or GetTriggerUnit() != col_a then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Col_Log(s + I2S(GetIssuedOrderId()))
endfunction

function Col_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    if col_quiet then
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "c "
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "s "
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "e "
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "f "
    endif
    call Col_Log(s + "now " + I2S(GetUnitCurrentOrder(col_a)))
    set e = null
endfunction

function Col_Look takes nothing returns nothing
    local integer i = 1
    local integer n = 0
    local string s
    if col_quiet or col_a == null then
        return
    endif
    loop
        exitwhen i > 3
        if col_u[i] != null and IsUnitInTransport(col_u[i], col_a) then
            set n = n + 1
        endif
        set i = i + 1
    endloop
    set s = "w " + I2S(GetUnitCurrentOrder(col_a)) + " holds " + I2S(n) + " at " + I2S(R2I(GetUnitX(col_a) - col_x)) + "," + I2S(R2I(GetUnitY(col_a) - col_y))
    if s != col_last then
        set col_last = s
        call Col_Log(s)
    endif
endfunction

function Col_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Col_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// The wagon dies first, which lets its corpses out: RemoveUnit left them on the map, and a later case loaded them.
function Col_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 1
    if col_a != null then
        call KillUnit(col_a)
    endif
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Col_RemoveOne)
    call DestroyGroup(g)
    set g = null
    loop
        exitwhen i > 3
        if col_u[i] != null then
            call RemoveUnit(col_u[i])
        endif
        set col_u[i] = null
        set i = i + 1
    endloop
    set col_a = null
endfunction

function Col_Title takes integer i returns string
    if i < 5 then
        return SubString("latemove  latestop  twice     death     behind    ", i * 10, i * 10 + 10)
    endif
    if i < 9 then
        return SubString("age35     age45     age60     age100    ", (i - 5) * 10, (i - 5) * 10 + 10)
    endif
    return SubString("bare      bare1000  bare2000  barenone  ", (i - 9) * 10, (i - 9) * 10 + 10)
endfunction

function Col_Back takes boolean ok returns nothing
    if ok then
        call Col_Log("back true")
    else
        call Col_Log("back false")
    endif
endfunction

// The units of a case; the seconds until its next step.
function Col_Scene takes integer i returns real
    set col_a = CreateUnit(Player(0), 'umtw', col_x, col_y, 0.0)
    if i < 4 then
        set col_u[1] = CreateCorpse(Player(0), 'hfoo', col_x + 100.0, col_y, 0.0)
        set col_u[2] = CreateCorpse(Player(0), 'hfoo', col_x + 100.0, col_y + 40.0, 0.0)
        set col_u[3] = CreateCorpse(Player(0), 'hfoo', col_x + 100.0, col_y - 40.0, 0.0)
        return 0.5
    elseif i == 4 then
        set col_u[1] = CreateCorpse(Player(0), 'hfoo', col_x - 100.0, col_y, 0.0)
        return 0.5
    elseif i == 9 then
        set col_u[1] = CreateCorpse(Player(0), 'hfoo', col_x + 200.0, col_y, 0.0)
        set col_u[2] = CreateCorpse(Player(0), 'hfoo', col_x + 100.0, col_y, 0.0)
        return 0.5
    elseif i == 10 or i == 11 then
        set col_u[1] = CreateCorpse(Player(0), 'hfoo', col_x + 1000.0 * (i - 9), col_y, 0.0)
        return 0.5
    elseif i == 12 then
        return 0.5
    endif
    set col_u[1] = CreateUnit(Player(0), 'hfoo', col_x + 300.0, col_y, 0.0)
    call KillUnit(col_u[1])
    if i == 5 then
        return 3.5
    elseif i == 6 then
        return 4.5
    elseif i == 7 then
        return 6.0
    endif
    return 10.0
endfunction

function Col_Next takes nothing returns nothing
    local real wait = 0.0
    if col_case >= 0 and col_case < 4 and col_step < 3 then
        set col_step = col_step + 1
        call IssueTargetOrder(col_a, "loadcorpse", col_u[col_step])
        set wait = 1.4
    elseif col_case >= 0 and col_step <= 3 then
        set col_step = 4
        set col_quiet = false
        set col_last = ""
        call TimerStart(col_clock, 1000.0, false, null)
        call Col_Look()
        if col_case < 4 then
            call Col_Back(IssueImmediateOrder(col_a, "unloadallcorpses"))
            set wait = 1.3
            if col_case == 2 then
                set wait = 0.7
            endif
        elseif col_case > 8 then
            call Col_Back(IssueImmediateOrderById(col_a, 852053))
            set wait = 3.0
        else
            call Col_Back(IssueTargetOrder(col_a, "loadcorpse", col_u[1]))
            set wait = 3.0
        endif
    elseif col_case >= 0 and col_case < 4 and col_step == 4 then
        set col_step = 5
        set wait = 2.0
        if col_case == 0 then
            call Col_Back(IssuePointOrder(col_a, "move", col_x, col_y + 200.0))
        elseif col_case == 1 then
            call Col_Back(IssueImmediateOrder(col_a, "stop"))
        elseif col_case == 2 then
            call Col_Back(IssueImmediateOrder(col_a, "unloadallcorpses"))
        else
            call KillUnit(col_a)
        endif
    endif
    if wait == 0.0 then
        set col_quiet = true
        call Col_Clear()
        set col_case = col_case + 1
        set col_step = 0
        if col_case > 12 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("corpseorderslate.txt")
            return
        endif
        call Preload("PROBE case " + I2S(col_case) + " " + Col_Title(col_case))
        set wait = Col_Scene(col_case)
    endif
    call TimerStart(col_wait, wait, false, function Col_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set col_clock = CreateTimer()
    set col_wait = CreateTimer()
    set col_look = CreateTimer()
    set col_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set col_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Col_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Col_Order)
    call Col_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Col_Order)
    call Col_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Col_Order)
    call Col_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Col_Spell)
    call Col_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Col_Spell)
    call Col_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Col_Spell)
    call Col_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Col_Spell)
    call Col_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Col_Spell)
    call TimerStart(col_look, 0.1, true, function Col_Look)
    call Col_Next()
endfunction
