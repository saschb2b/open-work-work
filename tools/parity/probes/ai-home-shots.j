// How long a computer's captains keep to an enemy that only their shooters strike (#3391). ai-home-army.j has the rest.
// Points are relative to the computer's start location: its Town Hall stands there, the home of the defence captain is
// (256,288) and that of the attack captain (-500,250). The units are made 1 s into the scene. The enemy is a paused Footman
// who comes 6 s into the scene and whose life is full again each half second.
//   1         three Riflemen at the home, the enemy 400 west of it
//   2         two Riflemen and two Footmen there, the same enemy
//   3         three Riflemen are a wave at 4 s, sent to (-1500,330) at 6 s, and the enemy stands there
//   4         the same with three Footmen, the enemy is moved 1500 further at 14 s
// Rows, each second and at a change: the script's answers and where the units are (after a unit A AImove, a attack, m
// move, + another order, nothing for none), every order a unit gets, whom it acquires, and each attack at the enemy.
// Run with: python3 tools/oww.py parity ai-home-shots --timeout 900 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-home-shots.ai=tools/parity/probes/ai-home-shots.ai
// globals
//     integer hs_scene = 1
//     integer hs_step = 0
//     integer hs_last = -1
//     integer hs_polls = 0
//     unit array hs_unit
//     unit hs_foe = null
//     unit hs_hall = null
//     timer hs_clock = null
//     real hs_from = 0.0
//     real hs_x = 0.0
//     real hs_y = 0.0
//     boolean hs_on = false
// endglobals

function HS_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if u != hs_hall then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function HS_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - hs_x)) + "," + I2S(R2I(GetWidgetY(w) - hs_y))
endfunction

function HS_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(hs_scene) + " " + R2SW(TimerGetElapsed(hs_clock) - hs_from, 1, 1) + " " + s)
endfunction

function HS_Doing takes unit u returns string
    local integer id = GetUnitCurrentOrder(u)
    if id == 0 then
        return ""
    elseif id == 851988 then
        return "A"
    elseif id == 851983 then
        return "a"
    elseif id == 851986 then
        return "m"
    endif
    return "+"
endfunction

function HS_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 4
        if hs_unit[i] != null then
            set s = s + " " + HS_At(hs_unit[i]) + HS_Doing(hs_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function HS_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = ""
    if not hs_on then
        return
    endif
    set hs_polls = hs_polls + 1
    if n == hs_last and ModuloInteger(hs_polls, 10) != 0 then
        return
    endif
    set hs_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = s + " defence-combat"
    endif
    if ModuloInteger(n / 2, 2) == 1 then
        set s = s + " attack-combat"
    endif
    if n / 4 == 1 then
        set s = s + " retreating"
    endif
    call HS_Row("answers" + s + " |" + HS_Units())
endfunction

function HS_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 4 or u == hs_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function HS_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = HS_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 4 or not hs_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - hs_x)) + "," + I2S(R2I(GetOrderPointY() - hs_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = s + " at the captain at " + HS_At(GetOrderTarget())
    endif
    call HS_Row(s)
endfunction

function HS_Acquired takes nothing returns nothing
    if hs_on then
        call HS_Row(I2S(HS_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + HS_At(GetEventTargetUnit()))
    endif
endfunction

function HS_Attacked takes nothing returns nothing
    if hs_on then
        call HS_Row(I2S(HS_Who(GetAttacker())) + " attacks")
    endif
endfunction

function HS_Make takes integer i, integer id, real y returns nothing
    local trigger t = CreateTrigger()
    set hs_unit[i] = CreateUnit(Player(1), id, hs_x + 256.0, hs_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, hs_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function HS_Acquired)
endfunction

function HS_Units_Made takes nothing returns nothing
    local integer id = 'hrif'
    if hs_scene == 4 then
        set id = 'hfoo'
    endif
    call HS_Make(1, id, 224.0)
    call HS_Make(2, id, 288.0)
    if hs_scene == 2 then
        call HS_Make(3, 'hfoo', 352.0)
        call HS_Make(4, 'hfoo', 416.0)
    else
        call HS_Make(3, id, 352.0)
    endif
endfunction

function HS_Enemy takes nothing returns nothing
    if hs_scene >= 3 then
        set hs_foe = CreateUnit(Player(0), 'hfoo', hs_x - 1500.0, hs_y + 330.0, 0.0)
    else
        set hs_foe = CreateUnit(Player(0), 'hfoo', hs_x - 144.0, hs_y + 288.0, 0.0)
    endif
    call PauseUnit(hs_foe, true)
    call HS_Row("an enemy at " + HS_At(hs_foe))
endfunction

// Half seconds since the scene began.
function HS_Step takes nothing returns nothing
    local integer t = hs_step
    set hs_step = hs_step + 1
    if t == 0 then
        set hs_from = TimerGetElapsed(hs_clock)
        set hs_last = -1
        if hs_scene > 4 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-home-shots.txt")
            return
        endif
        set hs_on = true
        set hs_unit[4] = null
        set hs_foe = null
    elseif t == 2 then
        call HS_Units_Made()
    elseif t == 8 and hs_scene >= 3 then
        call HS_Row("AddAssault")
        call CommandAI(Player(1), hs_scene, 0)
    elseif t == 12 then
        call HS_Enemy()
        if hs_scene >= 3 then
            call HS_Row("CaptainAttack")
            call CommandAI(Player(1), 1, 0)
        endif
    elseif t == 28 and hs_scene == 4 then
        call HS_Row("the enemy is moved away")
        call SetUnitPosition(hs_foe, hs_x - 3000.0, hs_y + 400.0)
    elseif t == 52 then
        set hs_on = false
        call HS_Clear(Player(1))
        call HS_Clear(Player(0))
        call SetWidgetLife(hs_hall, 1500.0)
        call CommandAI(Player(1), 2, 0)
    elseif t == 56 then
        set hs_scene = hs_scene + 1
        set hs_step = 0
    endif
    if hs_foe != null then
        call SetWidgetLife(hs_foe, 420.0)
    endif
endfunction

function HS_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function HS_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function HS_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger a = CreateTrigger()
    set hs_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set hs_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set hs_clock = CreateTimer()
    call TimerStart(hs_clock, 2000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call HS_Clear(Player(0))
    call HS_Clear(Player(1))
    call HS_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set hs_hall = CreateUnit(Player(1), 'htow', hs_x, hs_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function HS_Order)
    call TriggerRegisterPlayerUnitEvent(a, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(a, function HS_Attacked)
    call StartMeleeAI(Player(1), "Scripts\\ai-home-shots.ai")
    call TimerStart(CreateTimer(), 3.0, false, function HS_First)
endfunction
