// What a computer's attack captain does when its script gives it another home, 1400 away (#3392). From the computer's
// start location the first home is (-500,250), the new one (-1900,350). The group stands at the first with its captain and
// is made 1 s after the scene begins. In a fight a paused enemy who loses no life stands 200 from it from 2 s on. The new
// home comes at 4 s.
//   1  a captain without a group
//   2  three Footmen at rest
//   3  three on their way to (-2300,450) since 2 s
//   4  three in a fight, after SetGroupsFlee(true)
//   5  two in a fight, after SetGroupsFlee(true)
//   6  two in a fight, after SetGroupsFlee(false)
//   7  as 2, a new home for the defence captain alone
// Run with: python3 tools/oww.py parity ai-captain-new-home --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-new-home.ai=tools/parity/probes/ai-captain-new-home.ai
// globals
//     integer nh_scene = 0
//     integer nh_step = 0
//     integer nh_last = -1
//     unit array nh_unit
//     unit nh_foe = null
//     timer nh_clock = null
//     real nh_from = 0.0
//     real nh_x = 0.0
//     real nh_y = 0.0
//     boolean nh_on = false
// endglobals

function NH_Clear takes player p returns nothing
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

function NH_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(nh_scene) + " " + R2SW(TimerGetElapsed(nh_clock) - nh_from, 1, 1) + " " + s)
endfunction

// The first Footman speaks for his group. Places are from the start location.
function NH_Order takes nothing returns nothing
    if GetTriggerUnit() == nh_unit[1] then
        if GetOrderTargetUnit() == null then
            call NH_Row(OrderId2String(GetIssuedOrderId()) + " on the captain")
        else
            call NH_Row(OrderId2String(GetIssuedOrderId()) + " on " + GetUnitName(GetOrderTargetUnit()))
        endif
    endif
endfunction

function NH_Point takes nothing returns nothing
    if GetTriggerUnit() == nh_unit[1] then
        call NH_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - nh_x)) + "," + I2S(R2I(GetOrderPointY() - nh_y)))
    endif
endfunction

// The captain's answers at every change, and the enemy's life back.
function NH_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = "captain"
    if nh_foe != null then
        call SetUnitState(nh_foe, UNIT_STATE_LIFE, GetUnitState(nh_foe, UNIT_STATE_MAX_LIFE))
    endif
    if not nh_on or n == nh_last then
        return
    endif
    set nh_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = s + ", home"
    endif
    if ModuloInteger(n / 2, 2) == 1 then
        set s = s + ", at goal"
    endif
    if ModuloInteger(n / 4, 2) == 1 then
        set s = s + ", retreating"
    endif
    if n / 8 == 1 then
        set s = s + ", in combat"
    endif
    call NH_Row(s)
endfunction

function NH_Size takes nothing returns integer
    if nh_scene == 1 then
        return 0
    elseif nh_scene == 5 or nh_scene == 6 then
        return 2
    endif
    return 3
endfunction

function NH_Make takes nothing returns nothing
    local integer i = 1
    set nh_unit[1] = null
    loop
        exitwhen i > NH_Size()
        set nh_unit[i] = CreateUnit(Player(1), 'hfoo', nh_x - 560.0, nh_y + 122.0 + 64.0 * I2R(i), 180.0)
        set i = i + 1
    endloop
endfunction

// Half seconds since the scene began.
function NH_Step takes nothing returns nothing
    local integer t = nh_step
    set nh_step = nh_step + 1
    if t == 0 then
        set nh_scene = nh_scene + 1
        set nh_from = TimerGetElapsed(nh_clock)
        set nh_last = -1
        if nh_scene > 7 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-new-home.txt")
            return
        endif
        call NH_Make()
        if nh_scene == 6 then
            call CommandAI(Player(1), 4, 0)
        else
            call CommandAI(Player(1), 4, 1)
        endif
        set nh_on = true
    elseif t == 2 and NH_Size() > 0 then
        call NH_Row("InitAssault, AddAssault")
        call CommandAI(Player(1), 1, NH_Size())
    elseif t == 4 and nh_scene == 3 then
        call NH_Row("CaptainAttack")
        call CommandAI(Player(1), 2, 0)
    elseif t == 4 and nh_scene > 3 and nh_scene < 7 then
        call NH_Row("an enemy")
        set nh_foe = CreateUnit(Player(0), 'hfoo', nh_x - 700.0, nh_y + 250.0, 0.0)
        call PauseUnit(nh_foe, true)
    elseif t == 8 then
        call NH_Row("SetCaptainHome")
        if nh_scene == 7 then
            call CommandAI(Player(1), 3, 2)
        else
            call CommandAI(Player(1), 3, 3)
        endif
    elseif t == 22 then
        set nh_on = false
        set nh_foe = null
        call NH_Clear(Player(0))
        call NH_Clear(Player(1))
    elseif t == 24 then
        call CommandAI(Player(1), 5, 0)
    elseif t == 28 then
        set nh_step = 0
    endif
endfunction

function NH_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function NH_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function NH_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set nh_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set nh_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set nh_clock = CreateTimer()
    call TimerStart(nh_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call NH_Clear(Player(0))
    call NH_Clear(Player(1))
    call NH_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function NH_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function NH_Point)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-new-home.ai")
    call TimerStart(CreateTimer(), 3.0, false, function NH_First)
endfunction
