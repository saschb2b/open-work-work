// What a computer's attack captain does when its group loses somebody away from its home (#3390). From the computer's
// start location the home is (-500,250) and the goal (-2300,450). The group stands at the home with its captain, is made 1 s
// after the scene begins and is sent out at 2 s. The loss comes at 6 s, with the captain about 1000 from its home, and
// SetGroupsFlee(true) counts unless said otherwise.
//   1  three Footmen, one is killed
//   2  four, one is killed
//   3  four, two are killed
//   4  as 1, after SetGroupsFlee(false)
//   5  three, all are killed, after SetGroupsFlee(false)
//   6  as 1, at 3.5 s and so while CaptainIsHome is still true
//   7  three, one is removed
//   8  three, one is released with RemoveGuardPosition
//   9  three, one is given to another player
//  10  three at rest, one is killed after a new home 1400 off at 4 s
//  11  as 10, all are killed
//  12  three in a fight on the way with a paused enemy who loses no life, one is killed
// Run with: python3 tools/oww.py parity ai-captain-losses --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-losses.ai=tools/parity/probes/ai-captain-losses.ai
// globals
//     integer ls_scene = 0
//     integer ls_step = 0
//     integer ls_last = -1
//     unit array ls_unit
//     unit ls_foe = null
//     timer ls_clock = null
//     real ls_from = 0.0
//     real ls_x = 0.0
//     real ls_y = 0.0
//     boolean ls_on = false
// endglobals

function LS_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) != 'htow' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function LS_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(ls_scene) + " " + R2SW(TimerGetElapsed(ls_clock) - ls_from, 1, 1) + " " + s)
endfunction

// The first Footman speaks for those who are left. Places are from the start location.
function LS_Order takes nothing returns nothing
    if GetTriggerUnit() == ls_unit[1] then
        if GetOrderTargetUnit() == null then
            call LS_Row(OrderId2String(GetIssuedOrderId()) + " on the captain")
        else
            call LS_Row(OrderId2String(GetIssuedOrderId()) + " on " + GetUnitName(GetOrderTargetUnit()))
        endif
    endif
endfunction

function LS_Point takes nothing returns nothing
    if GetTriggerUnit() == ls_unit[1] then
        call LS_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - ls_x)) + "," + I2S(R2I(GetOrderPointY() - ls_y)))
    endif
endfunction

// The captain's answers at every change, and the enemy's life back.
function LS_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = "captain of " + I2S(n / 16)
    if ls_foe != null then
        call SetUnitState(ls_foe, UNIT_STATE_LIFE, GetUnitState(ls_foe, UNIT_STATE_MAX_LIFE))
    endif
    if not ls_on or n == ls_last then
        return
    endif
    set ls_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = s + ", home"
    endif
    if ModuloInteger(n / 2, 2) == 1 then
        set s = s + ", at goal"
    endif
    if ModuloInteger(n / 4, 2) == 1 then
        set s = s + ", retreating"
    endif
    if ModuloInteger(n / 8, 2) == 1 then
        set s = s + ", in combat"
    endif
    call LS_Row(s)
endfunction

function LS_Size takes nothing returns integer
    if ls_scene == 2 or ls_scene == 3 then
        return 4
    endif
    return 3
endfunction

function LS_Make takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > LS_Size()
        set ls_unit[i] = CreateUnit(Player(1), 'hfoo', ls_x - 560.0, ls_y + 90.0 + 64.0 * I2R(i), 180.0)
        set i = i + 1
    endloop
endfunction

// The last of the group, two of them in scene 3 and everybody in scenes 5 and 11.
function LS_Lose takes nothing returns nothing
    local integer i = LS_Size()
    local integer left = i - 1
    if ls_scene == 3 then
        set left = 2
    elseif ls_scene == 5 or ls_scene == 11 then
        set left = 0
    endif
    call LS_Row("the loss")
    loop
        exitwhen i == left
        if ls_scene == 7 then
            call RemoveUnit(ls_unit[i])
        elseif ls_scene == 8 then
            call RemoveGuardPosition(ls_unit[i])
        elseif ls_scene == 9 then
            call SetUnitOwner(ls_unit[i], Player(PLAYER_NEUTRAL_PASSIVE), true)
        else
            call KillUnit(ls_unit[i])
        endif
        set i = i - 1
    endloop
endfunction

// Half seconds since the scene began.
function LS_Step takes nothing returns nothing
    local integer t = ls_step
    set ls_step = ls_step + 1
    if t == 0 then
        set ls_scene = ls_scene + 1
        set ls_from = TimerGetElapsed(ls_clock)
        set ls_last = -1
        if ls_scene > 12 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-losses.txt")
            return
        endif
        call LS_Make()
        if ls_scene == 4 or ls_scene == 5 then
            call CommandAI(Player(1), 4, 0)
        else
            call CommandAI(Player(1), 4, 1)
        endif
        set ls_on = true
    elseif t == 2 then
        call LS_Row("InitAssault, AddAssault")
        call CommandAI(Player(1), 1, LS_Size())
    elseif t == 4 and ls_scene != 10 and ls_scene != 11 then
        call LS_Row("CaptainAttack")
        call CommandAI(Player(1), 2, 0)
        if ls_scene == 12 then
            set ls_foe = CreateUnit(Player(0), 'hfoo', ls_x - 1500.0, ls_y + 340.0, 0.0)
            call PauseUnit(ls_foe, true)
        endif
    elseif t == 8 and (ls_scene == 10 or ls_scene == 11) then
        call LS_Row("SetCaptainHome")
        call CommandAI(Player(1), 3, 0)
    elseif (t == 7 and ls_scene == 6) or (t == 12 and ls_scene != 6) then
        call LS_Lose()
    elseif t == 24 then
        set ls_on = false
        set ls_foe = null
        call LS_Clear(Player(0))
        call LS_Clear(Player(1))
        call LS_Clear(Player(PLAYER_NEUTRAL_PASSIVE))
    elseif t == 26 then
        call CommandAI(Player(1), 5, 0)
    elseif t == 30 then
        set ls_step = 0
    endif
endfunction

function LS_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function LS_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function LS_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set ls_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ls_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ls_clock = CreateTimer()
    call TimerStart(ls_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call LS_Clear(Player(0))
    call LS_Clear(Player(1))
    call LS_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function LS_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function LS_Point)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-losses.ai")
    call TimerStart(CreateTimer(), 3.0, false, function LS_First)
endfunction
