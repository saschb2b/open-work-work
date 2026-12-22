// Whether a trigger can take a member out of its attack captain's hands, whom a member takes up when its enemy dies, and
// how a captain sends more units than one group order holds (#2139, #1734, #1737). The scene is ai-captain-kills.j's:
// from the computer's start location the home is (-500,250) and the goal (-2300,450), three Footmen. The enemy A stands
// paused beside the way at (-1700,683) and dies 12 s into the scene by KillUnit.
//   1, 2      a trigger orders member 1 to (-1100,250) with "move" in the event of its 851974 at that kill: with another
//             enemy B 450 behind A, so that the group goes on; with none, so that it goes home
//   3, 4      the same in the event of its "attack" at that kill
//   5, 6      a trigger orders member 1 there at 10 s, in the middle of the fight: with B; without
//   7         B is made at 11 s, 260 north of A, paused; 8: the same, not paused; 9: 340 north, not paused
//   10        fifteen Footmen and no enemy
// Rows, each half second and at a change: the script's answers, where the captain and its members are (after a member A
// AImove, a attack, m move, s smart, + another order, nothing for none), every order a member gets and whom it acquires.
// Run with: python3 tools/oww.py parity ai-captain-replaced --timeout 600 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-replaced.ai=tools/parity/probes/ai-captain-replaced.ai
// globals
//     integer cr_scene = 1
//     integer cr_step = 0
//     integer cr_last = -1
//     integer cr_polls = 0
//     integer cr_count = 3
//     integer cr_replace = 0
//     unit array cr_unit
//     unit cr_foe = null
//     unit cr_other = null
//     widget cr_captain = null
//     timer cr_clock = null
//     real cr_from = 0.0
//     real cr_x = 0.0
//     real cr_y = 0.0
//     boolean cr_on = false
// endglobals

function CR_Clear takes player p returns nothing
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

function CR_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cr_x)) + "," + I2S(R2I(GetWidgetY(w) - cr_y))
endfunction

function CR_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cr_scene) + " " + R2SW(TimerGetElapsed(cr_clock) - cr_from, 1, 1) + " " + s)
endfunction

function CR_Doing takes unit u returns string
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

function CR_Units takes integer first, integer last returns string
    local integer i = first
    local string s = ""
    loop
        exitwhen i > last
        if cr_unit[i] != null and GetWidgetLife(cr_unit[i]) > 0.4 then
            set s = s + " " + CR_At(cr_unit[i]) + CR_Doing(cr_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CR_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cr_on then
        return
    endif
    set cr_polls = cr_polls + 1
    if n == cr_last and ModuloInteger(cr_polls, 5) != 0 then
        return
    endif
    set cr_last = n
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
    call CR_Row(s + " | " + CR_At(cr_captain) + " |" + CR_Units(1, 5))
    if cr_count > 5 then
        call CR_Row("6 to 10 |" + CR_Units(6, 10))
        call CR_Row("11 to 15 |" + CR_Units(11, 15))
    endif
endfunction

function CR_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > cr_count or u == cr_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function CR_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = CR_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > cr_count or not cr_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - cr_x)) + "," + I2S(R2I(GetOrderPointY() - cr_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        else
            set cr_captain = GetOrderTarget()
            set s = s + " at the captain at " + CR_At(cr_captain)
        endif
    endif
    call CR_Row(s)
    if i == 1 and id == cr_replace then
        set cr_replace = 0
        call CR_Row("the trigger orders 1 away")
        call IssuePointOrder(cr_unit[1], "move", cr_x - 1100.0, cr_y + 250.0)
    endif
endfunction

function CR_Acquired takes nothing returns nothing
    if cr_on then
        call CR_Row(I2S(CR_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + CR_At(GetEventTargetUnit()))
    endif
endfunction

function CR_Death takes nothing returns nothing
    if cr_on then
        call CR_Row(GetUnitName(GetTriggerUnit()) + " of player " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())) + 1) + " dies")
    endif
endfunction

function CR_Tell takes integer command, integer data, string name returns nothing
    call CR_Row(name)
    call CommandAI(Player(1), command, data)
endfunction

function CR_Member takes integer i, real x, real y returns nothing
    local trigger t = CreateTrigger()
    set cr_unit[i] = CreateUnit(Player(1), 'hfoo', cr_x + x, cr_y + y, 180.0)
    call TriggerRegisterUnitEvent(t, cr_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function CR_Acquired)
endfunction

function CR_Foe takes real x, real y, boolean pause returns unit
    local unit u = CreateUnit(Player(0), 'hfoo', cr_x + x, cr_y + y, 0.0)
    call PauseUnit(u, pause)
    call CR_Row("an enemy at " + CR_At(u))
    return u
endfunction

function CR_Make takes nothing returns nothing
    local integer i = 0
    set cr_count = 3
    if cr_scene == 10 then
        set cr_count = 15
    endif
    loop
        exitwhen i == cr_count
        call CR_Member(i + 1, -600.0 - 64.0 * I2R(i / 3), 186.0 + 64.0 * I2R(ModuloInteger(i, 3)))
        set i = i + 1
    endloop
    set cr_foe = null
    set cr_other = null
    set cr_replace = 0
    if cr_scene <= 9 then
        set cr_foe = CR_Foe(-1700.0, 683.0, true)
    endif
    if cr_scene == 1 or cr_scene == 3 or cr_scene == 5 then
        set cr_other = CR_Foe(-2150.0, 683.0, true)
    endif
endfunction

// Half seconds since the scene began. A march starts at 5.
function CR_Step takes nothing returns nothing
    local integer t = cr_step
    set cr_step = cr_step + 1
    if t == 0 then
        set cr_from = TimerGetElapsed(cr_clock)
        set cr_on = true
        set cr_last = -1
        if cr_scene > 10 then
            set cr_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-replaced.txt")
            return
        endif
        call CR_Make()
    elseif t == 40 then
        set cr_on = false
        call CR_Clear(Player(1))
        call CR_Clear(Player(0))
        call CommandAI(Player(1), 3, 0)
    elseif t == 44 then
        set cr_scene = cr_scene + 1
        set cr_step = 0
    elseif t > 40 then
        return
    elseif t == 1 then
        call CR_Tell(1, cr_count, "InitAssault, AddAssault")
    elseif t == 5 then
        call CR_Tell(2, 0, "CaptainAttack")
    elseif t == 20 and (cr_scene == 5 or cr_scene == 6) then
        call CR_Row("the trigger orders 1 away")
        call IssuePointOrder(cr_unit[1], "move", cr_x - 1100.0, cr_y + 250.0)
    elseif t == 22 and (cr_scene == 7 or cr_scene == 8) then
        set cr_other = CR_Foe(-1700.0, 943.0, cr_scene == 7)
    elseif t == 22 and cr_scene == 9 then
        set cr_other = CR_Foe(-1700.0, 1023.0, false)
    elseif t == 24 and cr_scene <= 9 then
        if cr_scene <= 2 then
            set cr_replace = 851974
        elseif cr_scene <= 4 then
            set cr_replace = 851983
        endif
        call CR_Row("A is killed")
        call KillUnit(cr_foe)
    endif
endfunction

function CR_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CR_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CR_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cr_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cr_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cr_clock = CreateTimer()
    call TimerStart(cr_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CR_Clear(Player(0))
    call CR_Clear(Player(1))
    call CR_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cr_x, cr_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CR_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CR_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-replaced.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CR_First)
endfunction
