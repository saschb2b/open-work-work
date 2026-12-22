// What an attack captain does about a member far from it, and how far it goes after an enemy far off (#2139). The scene
// is ai-captain-combat.j's: from the computer's start location the home is (-500,250) and the goal (-2300,450), three
// Footmen, nobody else.
//   1 to 4    at rest, a member is put 900, 1050, 1200 and 1350 west of the captain
//   5, 6      on the way at 7 s, a member is put 1500 behind the captain; 1000 behind it
//   7, 8      on the way to the other start, a long march: one member at speed 522; one at 150
//   9         at rest, a hit from a paused Footman in the open 1500 west
//   10, 11    a hit from a paused Footman at (-1232,2032), who stays there: at rest; on the way at 8 s
// Rows, each half second and at a change: the script's answers, where the captain and its members are (after a member A
// AImove, a attack, m move, s smart, + another order, nothing for none), every order a member gets and whom it acquires.
// Run with: python3 tools/oww.py parity ai-captain-stray --timeout 600 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-stray.ai=tools/parity/probes/ai-captain-stray.ai
// globals
//     integer cy_scene = 0
//     integer cy_step = 0
//     integer cy_last = -1
//     integer cy_polls = 0
//     unit array cy_unit
//     unit cy_foe = null
//     widget cy_captain = null
//     timer cy_clock = null
//     real cy_from = 0.0
//     real cy_x = 0.0
//     real cy_y = 0.0
//     boolean cy_on = false
// endglobals

function CY_Clear takes player p returns nothing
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

function CY_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cy_x)) + "," + I2S(R2I(GetWidgetY(w) - cy_y))
endfunction

function CY_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cy_scene) + " " + R2SW(TimerGetElapsed(cy_clock) - cy_from, 1, 1) + " " + s)
endfunction

function CY_Doing takes unit u returns string
    local integer id = GetUnitCurrentOrder(u)
    if id == 0 then
        return ""
    elseif id == 851988 then
        return "A"
    elseif id == 851983 then
        return "a"
    elseif id == 851986 then
        return "m"
    elseif id == 851971 then
        return "s"
    endif
    return "+"
endfunction

function CY_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        set s = s + " " + CY_At(cy_unit[i]) + CY_Doing(cy_unit[i])
        set i = i + 1
    endloop
    return s
endfunction

function CY_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cy_on then
        return
    endif
    set cy_polls = cy_polls + 1
    if n == cy_last and ModuloInteger(cy_polls, 5) != 0 then
        return
    endif
    set cy_last = n
    if ModuloInteger(bits, 2) == 1 then
        set s = s + " home"
    endif
    if ModuloInteger(bits / 2, 2) == 1 then
        set s = s + " goal"
    endif
    if ModuloInteger(bits / 4, 2) == 1 then
        set s = s + " retreating"
    endif
    if ModuloInteger(bits / 8, 2) == 1 then
        set s = s + " combat"
    endif
    call CY_Row(s + " | " + CY_At(cy_captain) + " |" + CY_Units())
endfunction

function CY_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 3 or u == cy_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function CY_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = CY_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 3 or not cy_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - cy_x)) + "," + I2S(R2I(GetOrderPointY() - cy_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set cy_captain = GetOrderTarget()
            set s = s + " at the captain at " + CY_At(cy_captain)
        endif
    endif
    call CY_Row(s)
endfunction

function CY_Acquired takes nothing returns nothing
    if cy_on then
        call CY_Row(I2S(CY_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + CY_At(GetEventTargetUnit()))
    endif
endfunction

function CY_Tell takes integer command, string name returns nothing
    call CY_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CY_Member takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set cy_unit[i] = CreateUnit(Player(1), 'hfoo', cy_x + x, cy_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, cy_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function CY_Acquired)
endfunction

function CY_Hit takes real x, real y returns nothing
    set cy_foe = CreateUnit(Player(0), 'hfoo', cy_x + x, cy_y + y, 0.0)
    call PauseUnit(cy_foe, true)
    call CY_Row("hit by an enemy at " + CY_At(cy_foe))
    call UnitDamageTarget(cy_foe, cy_unit[2], 20.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
endfunction

function CY_Put takes real x returns nothing
    call SetUnitPosition(cy_unit[1], cy_x + x, cy_y + 250.0)
    call CY_Row("member 1 is put at " + CY_At(cy_unit[1]))
endfunction

function CY_Make takes nothing returns nothing
    call CY_Member(1, -600.0, 186.0)
    call CY_Member(2, -600.0, 250.0)
    call CY_Member(3, -600.0, 314.0)
    if cy_scene == 7 then
        call SetUnitMoveSpeed(cy_unit[1], 522.0)
    elseif cy_scene == 8 then
        call SetUnitMoveSpeed(cy_unit[1], 150.0)
    endif
endfunction

// Half seconds since the scene began. A march starts at 5.
function CY_Step takes nothing returns nothing
    local integer t = cy_step
    set cy_step = cy_step + 1
    if t == 0 then
        set cy_from = TimerGetElapsed(cy_clock)
        set cy_on = true
        set cy_last = -1
        if cy_scene > 11 then
            set cy_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-stray.txt")
            return
        endif
        call CY_Make()
    elseif t == 40 then
        set cy_on = false
        call CY_Clear(Player(1))
        call CY_Clear(Player(0))
        call CommandAI(Player(1), 4, 0)
    elseif t == 44 then
        set cy_scene = cy_scene + 1
        set cy_step = 0
    elseif t > 40 then
        return
    elseif t == 1 then
        call CY_Tell(1, "InitAssault, AddAssault")
    elseif t == 5 and (cy_scene == 7 or cy_scene == 8) then
        call CY_Tell(3, "CaptainAttack at the other start")
    elseif t == 5 and (cy_scene == 0 or cy_scene == 5 or cy_scene == 6 or cy_scene == 11) then
        call CY_Tell(2, "CaptainAttack")
    elseif t == 8 and cy_scene >= 1 and cy_scene <= 4 then
        call CY_Put(-1250.0 - 150.0 * I2R(cy_scene))
    elseif t == 8 and cy_scene == 9 then
        call CY_Hit(-2000.0, 330.0)
    elseif t == 8 and cy_scene == 10 then
        call CY_Hit(-500.0, 3000.0)
    elseif t == 14 and cy_scene == 5 then
        call CY_Put(-40.0)
    elseif t == 14 and cy_scene == 6 then
        call CY_Put(-540.0)
    elseif t == 15 and cy_scene == 0 then
        call CY_Tell(5, "CaptainGoHome")
    elseif t == 16 and cy_scene == 11 then
        call CY_Hit(-500.0, 3000.0)
    endif
endfunction

function CY_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CY_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CY_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cy_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cy_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cy_clock = CreateTimer()
    call TimerStart(cy_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CY_Clear(Player(0))
    call CY_Clear(Player(1))
    call CY_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cy_x, cy_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CY_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-stray.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CY_First)
endfunction
