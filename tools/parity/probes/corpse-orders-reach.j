// PROBE (issue #3215): how far a Meat Wagon goes for a corpse it picks itself. The map's own units go first. Every line has
// t, the hundredths of a second since the case's order, then
//   at the corpse's distance from the wagon, and whether Player 1 sees it
//   o, t: an order event without a target and at a target, with its id
//   back when the native that gave the order returns, with its answer
//   w once, 2.5 s later: the wagon's order and how far it went
// Cases, the corpse on the side of the map's middle: Crr_Title. "bare" gives loadcorpseinstant (852053) without a target,
// "auto" switches the autocast on (852051). "seen" has a Footman of the player's beside the corpse.
// Run: tools/oww.py parity corpse-orders-reach --ensure --timeout 300
//
// globals
//     integer crr_case = -1
//     boolean crr_ran = false
//     unit crr_a = null
//     unit crr_u = null
//     unit crr_eye = null
//     real crr_x = 0.0
//     real crr_y = 0.0
//     real crr_way = 1.0
//     timer crr_clock = null
//     timer crr_wait = null
//     boolean crr_quiet = true
// endglobals

function Crr_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(crr_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Crr_Yes takes boolean ok returns string
    if ok then
        return "true"
    endif
    return "false"
endfunction

function Crr_Far takes unit u returns string
    local real x = GetUnitX(u) - crr_x
    local real y = GetUnitY(u) - crr_y
    return I2S(R2I(SquareRoot(x * x + y * y)))
endfunction

function Crr_Order takes nothing returns nothing
    if crr_quiet or GetTriggerUnit() != crr_a then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        call Crr_Log("t " + I2S(GetIssuedOrderId()))
    else
        call Crr_Log("o " + I2S(GetIssuedOrderId()))
    endif
endfunction

function Crr_On takes playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, function Crr_Order)
    set t = null
endfunction

function Crr_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// The wagon dies first, which lets its corpses out for the sweep.
function Crr_Clear takes nothing returns nothing
    local group g = CreateGroup()
    if crr_a != null then
        call KillUnit(crr_a)
    endif
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Crr_RemoveOne)
    call DestroyGroup(g)
    set g = null
    if crr_u != null then
        call RemoveUnit(crr_u)
    endif
    set crr_u = null
    set crr_eye = null
    set crr_a = null
endfunction

function Crr_Title takes integer i returns string
    if i < 6 then
        return SubString("bare1100    bare1300    bare1500    bare1500seenbare2000seenbare3000seen", i * 12, i * 12 + 12)
    endif
    return SubString("auto1100    auto1200    auto1260    auto1500seen", (i - 6) * 12, (i - 6) * 12 + 12)
endfunction

function Crr_Reach takes integer i returns real
    if i < 6 then
        return S2R(SubString("110013001500150020003000", i * 4, i * 4 + 4))
    endif
    return S2R(SubString("1100120012601500", (i - 6) * 4, (i - 6) * 4 + 4))
endfunction

function Crr_Next takes nothing returns nothing
    if crr_case >= 0 and not crr_ran then
        set crr_ran = true
        set crr_quiet = false
        call TimerStart(crr_clock, 1000.0, false, null)
        call Crr_Log("at " + Crr_Far(crr_u) + " " + Crr_Yes(IsUnitVisible(crr_u, Player(0))))
        if crr_case < 6 then
            call Crr_Log("back " + Crr_Yes(IssueImmediateOrderById(crr_a, 852053)))
        else
            call Crr_Log("back " + Crr_Yes(IssueImmediateOrderById(crr_a, 852051)))
        endif
        call TimerStart(crr_wait, 2.5, false, function Crr_Next)
        return
    endif
    if crr_case >= 0 then
        call Crr_Log("w " + I2S(GetUnitCurrentOrder(crr_a)) + " went " + Crr_Far(crr_a))
    endif
    set crr_quiet = true
    call Crr_Clear()
    set crr_case = crr_case + 1
    set crr_ran = false
    if crr_case > 9 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("corpseordersreach.txt")
        return
    endif
    call Preload("PROBE case " + I2S(crr_case) + " " + Crr_Title(crr_case))
    set crr_a = CreateUnit(Player(0), 'umtw', crr_x, crr_y, 0.0)
    set crr_u = CreateCorpse(Player(0), 'hfoo', crr_x + crr_way * Crr_Reach(crr_case), crr_y, 0.0)
    if (crr_case > 2 and crr_case < 6) or crr_case == 9 then
        set crr_eye = CreateUnit(Player(0), 'hfoo', crr_x + crr_way * Crr_Reach(crr_case), crr_y + 100.0, 0.0)
    endif
    call TimerStart(crr_wait, 1.0, false, function Crr_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set crr_clock = CreateTimer()
    set crr_wait = CreateTimer()
    set crr_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set crr_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    if crr_x > GetRectCenterX(GetWorldBounds()) then
        set crr_way = -1.0
    endif
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Crr_On(EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call Crr_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call TimerStart(crr_wait, 1.0, false, function Crr_Next)
endfunction
