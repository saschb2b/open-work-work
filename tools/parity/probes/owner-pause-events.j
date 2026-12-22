//===========================================================================
// PROBE (#3199): the order events of SetUnitOwner and PauseUnit for units without Defend or Immolation, after
// undefend-events.j saw "stop" (851972) for the old owner on every unit with one and a point event 851973 in every
// PauseUnit(u, true). Units of Player 0: a Priest, a Peasant and a Knight standing, a Knight walking north. 1 s in each
// is given to Player 5; 1 s later each is paused twice and unpaused; then a Footman is given to the owner it has.
// A row: the unit, "in" the call or the seconds after it, the event (o immediate, p point, t target) and order id,
// the order's point and the unit's place, its owner.
// Run: tools/oww.py parity owner-pause-events --ensure
//
// globals
//     unit array ope_u
//     string array ope_name
//     integer ope_count = 0
//     integer ope_in = -1
//     real ope_at = 0.0
//     timer ope_clock = null
// endglobals
//===========================================================================
function Ope_Find takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= ope_count
        if ope_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Ope_Order takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = Ope_Find(u)
    local string s = "o"
    local string at = "in"
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t"
    endif
    if i < 0 then
        set u = null
        return
    endif
    if ope_in != i then
        set at = "+" + R2SW(TimerGetElapsed(ope_clock) - ope_at, 1, 2)
    endif
    call Preload("PROBE " + ope_name[i] + " " + at + " " + s + I2S(GetIssuedOrderId()) + " point " + I2S(R2I(GetOrderPointX())) + "," + I2S(R2I(GetOrderPointY())) + " unit " + I2S(R2I(GetUnitX(u))) + "," + I2S(R2I(GetUnitY(u))) + " owner " + I2S(GetPlayerId(GetOwningPlayer(u))))
    set u = null
endfunction

function Ope_Make takes string name, integer id, real x, real y returns nothing
    set ope_name[ope_count] = name
    set ope_u[ope_count] = CreateUnit(Player(0), id, x, y, 90.0)
    set ope_count = ope_count + 1
endfunction

function Ope_Each takes integer step returns nothing
    local integer i = 0
    loop
        exitwhen i >= ope_count
        set ope_in = i
        set ope_at = TimerGetElapsed(ope_clock)
        call Preload("PROBE " + ope_name[i] + " step " + I2S(step))
        if step == 1 and i < 4 then
            call SetUnitOwner(ope_u[i], Player(5), true)
        elseif step == 2 and i < 4 then
            call PauseUnit(ope_u[i], true)
            call Preload("PROBE " + ope_name[i] + " again")
            call PauseUnit(ope_u[i], true)
        elseif step == 3 and i < 4 then
            call PauseUnit(ope_u[i], false)
        elseif step == 4 and i == 4 then
            call SetUnitOwner(ope_u[i], Player(0), true)
        endif
        set ope_in = -1
        set i = i + 1
    endloop
endfunction

function Ope_Step1 takes nothing returns nothing
    call Ope_Each(1)
endfunction

function Ope_Step2 takes nothing returns nothing
    call Ope_Each(2)
endfunction

function Ope_Step3 takes nothing returns nothing
    call Ope_Each(3)
endfunction

function Ope_Step4 takes nothing returns nothing
    call Ope_Each(4)
endfunction

function Ope_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ownerpauseevents.txt")
endfunction

function Ope_When takes playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(5), e, null)
    call TriggerAddAction(t, function Ope_Order)
    set t = null
endfunction

function Probe_Start takes nothing returns nothing
    local real x = GetStartLocationX(0) - 600.0
    local real y = GetStartLocationY(0) - 300.0
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerAlliance(Player(0), Player(5), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(5), Player(0), ALLIANCE_PASSIVE, true)
    set ope_clock = CreateTimer()
    call TimerStart(ope_clock, 1000.0, false, null)
    call Ope_When(EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call Ope_When(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call Ope_When(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call Ope_Make("priest", 'hmpr', x, y)
    call Ope_Make("peasant", 'hpea', x + 200.0, y)
    call Ope_Make("knight", 'hkni', x + 400.0, y)
    call Ope_Make("walker", 'hkni', x + 600.0, y - 400.0)
    call Ope_Make("footman", 'hfoo', x + 800.0, y)
    call IssuePointOrder(ope_u[3], "move", x + 600.0, y + 1600.0)
    call TimerStart(CreateTimer(), 1.0, false, function Ope_Step1)
    call TimerStart(CreateTimer(), 2.0, false, function Ope_Step2)
    call TimerStart(CreateTimer(), 3.0, false, function Ope_Step3)
    call TimerStart(CreateTimer(), 4.0, false, function Ope_Step4)
    call TimerStart(CreateTimer(), 5.0, false, function Ope_End)
endfunction
