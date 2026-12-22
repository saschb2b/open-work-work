// SCENE for input-probe.py (#3323): what Destroyer Form looks like over time, and a click on it with two statues.
//   s1 a row of statues ordered into the form 0.25 s apart, seen from the side: one picture shows every step of the rise.
//      The first unit from the left is a Destroyer made as one, the last a statue without an order.
//   s2 two selected statues, both idle: the script clicks Destroyer Form once.
//   s3 a statue ordered into the form and, 0.5 s later, to walk 500 to the left.
// The scene stands in Lost Temple's middle, cleared of trees, without fog.
// "issued" names each order without a target that a unit gets, "both" the two types 5 s after s2 began.
// globals
//     unit array dr_u
//     integer dr_k = 0
//     timer dr_wait = null
//     trigger dr_log = null
//     real dr_x = 0.0
//     real dr_y = 0.0
// endglobals

function DR_Issued takes nothing returns nothing
    if ip_stage != 1 then
        call IP_Row("issued " + OrderId2String(GetIssuedOrderId()) + " to " + GetUnitName(GetTriggerUnit()))
    endif
endfunction

function DR_Step takes nothing returns nothing
    set dr_k = dr_k + 1
    call IssueImmediateOrder(dr_u[dr_k], "avengerform")
    if dr_k >= 11 then
        call PauseTimer(dr_wait)
    endif
endfunction

function DR_Move takes nothing returns nothing
    call IssuePointOrder(dr_u[1], "move", dr_x - 500.0, dr_y)
endfunction

function DR_Both takes nothing returns nothing
    call IP_Row("both " + GetUnitName(dr_u[1]) + " " + GetUnitName(dr_u[2]))
endfunction

function DR_Clear takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function DR_Side takes nothing returns nothing
    call SetCameraPosition(dr_x, dr_y)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 345.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2000.0, 0.0)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    if ip_stage == 1 then
        loop
            exitwhen i > 12
            if i == 0 then
                set dr_u[i] = IP_Make(Player(0), 'ubsp', dr_x - 900.0, dr_y, "d")
            else
                set dr_u[i] = IP_Make(Player(0), 'uobs', dr_x - 900.0 + 150.0 * i, dr_y, "s" + I2S(i))
            endif
            set i = i + 1
        endloop
        call DR_Side()
        set dr_k = 0
        call TimerStart(dr_wait, 0.25, true, function DR_Step)
    elseif ip_stage == 2 then
        call ResetToGameCamera(0.0)
        set dr_u[1] = IP_Make(Player(0), 'uobs', dr_x, dr_y, "a")
        set dr_u[2] = IP_Make(Player(0), 'uobs', dr_x + 200.0, dr_y, "b")
        call SetCameraPosition(dr_x, dr_y)
        call SelectUnit(dr_u[1], true)
        call SelectUnit(dr_u[2], true)
        call TimerStart(dr_wait, 5.0, false, function DR_Both)
    elseif ip_stage == 3 then
        set dr_u[1] = IP_Make(Player(0), 'uobs', dr_x + 200.0, dr_y, "m")
        call DR_Side()
        call IssueImmediateOrder(dr_u[1], "avengerform")
        call TimerStart(dr_wait, 0.5, false, function DR_Move)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set dr_wait = CreateTimer()
    set dr_x = 0.0
    set dr_y = -400.0
    call EnumDestructablesInRect(Rect(-2500.0, -3500.0, 2500.0, 2500.0), null, function DR_Clear)
    call FogMaskEnable(false)
    call FogEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetPlayerTechResearched(Player(0), 'Rusp', 1)
    set dr_log = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(dr_log, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(dr_log, function DR_Issued)
    call SetCameraPosition(dr_x, dr_y)
    call IP_Begin(60.0)
endfunction
