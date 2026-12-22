// What an attack captain's group does when one of several enemies dies, and when the fight ends on its way home (#2139,
// #1734). The scene is ai-captain-combat.j's: from the computer's start location the home is (-500,250) and the goal
// (-2300,450), three Footmen. The enemy A stands paused beside the way at (-1700,683) and dies 12 s into the scene by
// KillUnit, the other one, B, is paused too unless said otherwise.
//   1 to 3    B 200 behind A; 350 behind; 450 behind
//   4         B 350 behind, and A has 1 life left at 12 s, so that a member's blow kills it
//   5         B 350 behind and not paused: it fights
//   6         B on the other side of the way at (-1700,-100), so that one member fights it and two fight A
//   7, 8      at rest: A at (-800,250), B 350 beside it at (-800,600); A alone at (-1000,250), 700 from the town's side
//   9, 10     on the way home from a goal without an enemy, A stands there at 10.5 s and hits a member; it is killed at
//             16.5 s; it is removed then
// Rows, each half second and at a change: the script's answers, where the captain and its members are (after a member A
// AImove, a attack, m move, s smart, + another order, nothing for none), every order a member gets and whom it acquires.
// Run with: python3 tools/oww.py parity ai-captain-kills --timeout 600 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-kills.ai=tools/parity/probes/ai-captain-kills.ai
// globals
//     integer cq_scene = 1
//     integer cq_step = 0
//     integer cq_last = -1
//     integer cq_polls = 0
//     unit array cq_unit
//     unit cq_foe = null
//     unit cq_other = null
//     widget cq_captain = null
//     timer cq_clock = null
//     real cq_from = 0.0
//     real cq_x = 0.0
//     real cq_y = 0.0
//     boolean cq_on = false
// endglobals

function CQ_Clear takes player p returns nothing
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

function CQ_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cq_x)) + "," + I2S(R2I(GetWidgetY(w) - cq_y))
endfunction

function CQ_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cq_scene) + " " + R2SW(TimerGetElapsed(cq_clock) - cq_from, 1, 1) + " " + s)
endfunction

function CQ_Doing takes unit u returns string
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

function CQ_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cq_unit[i] != null and GetWidgetLife(cq_unit[i]) > 0.4 then
            set s = s + " " + CQ_At(cq_unit[i]) + CQ_Doing(cq_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CQ_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cq_on then
        return
    endif
    set cq_polls = cq_polls + 1
    if n == cq_last and ModuloInteger(cq_polls, 5) != 0 then
        return
    endif
    set cq_last = n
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
    call CQ_Row(s + " | " + CQ_At(cq_captain) + " |" + CQ_Units())
endfunction

function CQ_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 3 or u == cq_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function CQ_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = CQ_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 3 or not cq_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - cq_x)) + "," + I2S(R2I(GetOrderPointY() - cq_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set cq_captain = GetOrderTarget()
            set s = s + " at the captain at " + CQ_At(cq_captain)
        endif
    endif
    call CQ_Row(s)
endfunction

function CQ_Acquired takes nothing returns nothing
    if cq_on then
        call CQ_Row(I2S(CQ_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + CQ_At(GetEventTargetUnit()))
    endif
endfunction

function CQ_Death takes nothing returns nothing
    if cq_on then
        call CQ_Row(GetUnitName(GetTriggerUnit()) + " of player " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())) + 1) + " dies")
    endif
endfunction

function CQ_Tell takes integer command, string name returns nothing
    call CQ_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CQ_Member takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set cq_unit[i] = CreateUnit(Player(1), 'hfoo', cq_x + x, cq_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, cq_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function CQ_Acquired)
endfunction

function CQ_Foe takes real x, real y, boolean pause returns unit
    local unit u = CreateUnit(Player(0), 'hfoo', cq_x + x, cq_y + y, 0.0)
    call PauseUnit(u, pause)
    call CQ_Row("an enemy at " + CQ_At(u))
    return u
endfunction

function CQ_Make takes nothing returns nothing
    call CQ_Member(1, -600.0, 186.0)
    call CQ_Member(2, -600.0, 250.0)
    call CQ_Member(3, -600.0, 314.0)
    set cq_foe = null
    set cq_other = null
    if cq_scene <= 6 then
        set cq_foe = CQ_Foe(-1700.0, 683.0, true)
    endif
    if cq_scene == 1 then
        set cq_other = CQ_Foe(-1900.0, 683.0, true)
    elseif cq_scene == 2 or cq_scene == 4 or cq_scene == 5 then
        set cq_other = CQ_Foe(-2050.0, 683.0, cq_scene != 5)
    elseif cq_scene == 3 then
        set cq_other = CQ_Foe(-2150.0, 683.0, true)
    elseif cq_scene == 6 then
        set cq_other = CQ_Foe(-1700.0, -100.0, true)
    endif
endfunction

function CQ_End takes nothing returns nothing
    if cq_scene == 4 then
        call CQ_Row("A has 1 life")
        call SetWidgetLife(cq_foe, 1.0)
    elseif cq_scene == 10 then
        call CQ_Row("A is removed")
        call RemoveUnit(cq_foe)
    else
        call CQ_Row("A is killed")
        call KillUnit(cq_foe)
    endif
endfunction

// Half seconds since the scene began. A march starts at 5.
function CQ_Step takes nothing returns nothing
    local integer t = cq_step
    set cq_step = cq_step + 1
    if t == 0 then
        set cq_from = TimerGetElapsed(cq_clock)
        set cq_on = true
        set cq_last = -1
        if cq_scene > 10 then
            set cq_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-kills.txt")
            return
        endif
        call CQ_Make()
    elseif t == 44 then
        set cq_on = false
        call CQ_Clear(Player(1))
        call CQ_Clear(Player(0))
        call CommandAI(Player(1), 3, 0)
    elseif t == 48 then
        set cq_scene = cq_scene + 1
        set cq_step = 0
    elseif t > 44 then
        return
    elseif t == 1 then
        call CQ_Tell(1, "InitAssault, AddAssault")
    elseif t == 5 and cq_scene != 7 and cq_scene != 8 then
        call CQ_Tell(2, "CaptainAttack")
    elseif t == 8 and cq_scene == 7 then
        set cq_foe = CQ_Foe(-800.0, 250.0, true)
        set cq_other = CQ_Foe(-800.0, 600.0, true)
    elseif t == 8 and cq_scene == 8 then
        set cq_foe = CQ_Foe(-800.0, 250.0, true)
    elseif t == 21 and cq_scene >= 9 then
        set cq_foe = CQ_Foe(-1700.0, 683.0, true)
        call UnitDamageTarget(cq_foe, cq_unit[2], 20.0, true, true, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    elseif (t == 24 and cq_scene < 9) or (t == 33 and cq_scene >= 9) then
        call CQ_End()
    endif
endfunction

function CQ_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CQ_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CQ_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cq_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cq_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cq_clock = CreateTimer()
    call TimerStart(cq_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CQ_Clear(Player(0))
    call CQ_Clear(Player(1))
    call CQ_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cq_x, cq_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CQ_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CQ_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-kills.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CQ_First)
endfunction
