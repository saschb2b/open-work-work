// Where a computer's captains are at home once its main hall is gone and another one stands (#3392). Player(1) starts at
// S (3776,4928) with a Town Hall and three Footmen. The captains are created with all halls standing, the group is made of
// the Footmen 1 s later, and the main hall falls at 3 s. CaptainGoHome follows at 6 s, and at 9 s a Footman comes into play
// who is no member, after StopGathering, which has new units walk home. Places are those of a row's scene as the map has them.
//   1  a second hall at (1280,2752)
//   2  a second one there and a third at (-3648,6080), made after it
//   3  the third made before the second
//   4  as 1, but the second hall falls and the main one stays
//   5  as 1, with the group sent to (1476,5378) at 2 s and still under way
// Run with: python3 tools/oww.py parity ai-captain-second-home --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-second-home.ai=tools/parity/probes/ai-captain-second-home.ai
// globals
//     integer c2_scene = 0
//     integer c2_step = 0
//     integer c2_last = -1
//     unit array c2_unit
//     unit c2_main = null
//     unit c2_second = null
//     widget c2_captain = null
//     timer c2_clock = null
//     real c2_from = 0.0
//     boolean c2_on = false
// endglobals

function C2_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(1), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

function C2_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w))) + "," + I2S(R2I(GetWidgetY(w)))
endfunction

function C2_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(c2_scene) + " " + R2SW(TimerGetElapsed(c2_clock) - c2_from, 1, 1) + " " + s)
endfunction

function C2_Number takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 4
        if u == c2_unit[i] then
            return i
        endif
        set i = i + 1
    endloop
    return 0
endfunction

// The first Footman speaks for his group, the fourth for himself.
function C2_Order takes nothing returns nothing
    local integer n = C2_Number(GetTriggerUnit())
    if n != 1 and n != 4 then
        return
    endif
    if GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        if n == 1 then
            set c2_captain = GetOrderTarget()
        endif
        call C2_Row("Footman " + I2S(n) + " " + OrderId2String(GetIssuedOrderId()) + " on a captain at " + C2_At(GetOrderTarget()))
    else
        call C2_Row("Footman " + I2S(n) + " " + OrderId2String(GetIssuedOrderId()) + " on " + GetUnitName(GetOrderTargetUnit()))
    endif
endfunction

function C2_Point takes nothing returns nothing
    local integer n = C2_Number(GetTriggerUnit())
    if n == 1 or n == 4 then
        call C2_Row("Footman " + I2S(n) + " " + OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX())) + "," + I2S(R2I(GetOrderPointY())))
    endif
endfunction

// Whether the captain is home and retreats, as the computer's script has it, at every change.
function C2_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = "away"
    if not c2_on or n == c2_last then
        return
    endif
    set c2_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = "home"
    endif
    if n / 2 == 1 then
        set s = s + ", retreating"
    endif
    call C2_Row(s)
endfunction

function C2_Tell takes integer command, string name returns nothing
    call C2_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function C2_Hall takes real x, real y returns unit
    return CreateUnit(Player(1), 'htow', x, y, 270.0)
endfunction

function C2_Make takes nothing returns nothing
    local integer i = 1
    set c2_main = C2_Hall(3776.0, 4928.0)
    if c2_scene == 3 then
        call C2_Hall(-3648.0, 6080.0)
    endif
    set c2_second = C2_Hall(1280.0, 2752.0)
    if c2_scene == 2 then
        call C2_Hall(-3648.0, 6080.0)
    endif
    loop
        exitwhen i > 3
        set c2_unit[i] = CreateUnit(Player(1), 'hfoo', 3000.0, 5200.0 + 64.0 * I2R(i), 180.0)
        set i = i + 1
    endloop
    set c2_unit[4] = null
endfunction

// Half seconds since the scene began.
function C2_Step takes nothing returns nothing
    local integer t = c2_step
    set c2_step = c2_step + 1
    if t == 0 then
        set c2_scene = c2_scene + 1
        set c2_from = TimerGetElapsed(c2_clock)
        set c2_last = -1
        if c2_scene > 5 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-second-home.txt")
            return
        endif
        call C2_Make()
        set c2_on = true
    elseif t == 1 then
        call C2_Tell(4, "CreateCaptains")
    elseif t == 3 then
        call C2_Tell(1, "InitAssault, AddAssault")
    elseif t == 4 and c2_scene == 5 then
        call C2_Tell(2, "CaptainAttack")
    elseif t == 6 then
        if c2_scene == 4 then
            call C2_Row("the second hall falls")
            call KillUnit(c2_second)
        else
            call C2_Row("the main hall falls")
            call KillUnit(c2_main)
        endif
    elseif t == 12 then
        call C2_Tell(3, "CaptainGoHome")
    elseif t == 17 then
        call C2_Tell(5, "StopGathering")
    elseif t == 18 then
        call C2_Row("a new Footman")
        set c2_unit[4] = CreateUnit(Player(1), 'hfoo', 3000.0, 4600.0, 180.0)
    elseif t == 26 then
        set c2_on = false
        call C2_Clear()
    elseif t == 30 then
        set c2_step = 0
    endif
endfunction

function C2_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function C2_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function C2_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set c2_clock = CreateTimer()
    call TimerStart(c2_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call C2_Clear()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function C2_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function C2_Point)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-second-home.ai")
    call TimerStart(CreateTimer(), 3.0, false, function C2_First)
endfunction
