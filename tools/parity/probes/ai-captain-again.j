// What an attack captain does once its fight is over or its target is gone, and what a script's next call does while
// it runs home: two Farms and two Footmen near each other, AttackMoveKill at a target that a trigger kills, removes or
// walks away, and InitAssault, AddAssault, CaptainAttack and AttackMoveKill during the retreat (#2139). The scene is
// ai-captain-place.j's: from S, home (-500,250), goal (-2300,450), units at (-1100,330).
// Run with: python3 tools/oww.py parity ai-captain-again --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-again.ai=tools/parity/probes/ai-captain-again.ai
// globals
//     integer ca_scene = 0
//     integer ca_step = 0
//     integer ca_last = -1
//     integer ca_polls = 0
//     unit array ca_unit
//     unit ca_farm = null
//     unit ca_guard = null
//     widget ca_captain = null
//     timer ca_clock = null
//     real ca_from = 0.0
//     real ca_x = 0.0
//     real ca_y = 0.0
//     boolean ca_on = false
// endglobals

function CA_Clear takes player p returns nothing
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

function CA_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - ca_x)) + "," + I2S(R2I(GetWidgetY(w) - ca_y))
endfunction

function CA_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(ca_scene) + " " + R2SW(TimerGetElapsed(ca_clock) - ca_from, 1, 1) + " " + s)
endfunction

function CA_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if ca_unit[i] != null and GetWidgetLife(ca_unit[i]) > 0.4 then
            set s = s + " " + CA_At(ca_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CA_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not ca_on then
        return
    endif
    set ca_polls = ca_polls + 1
    if n == ca_last and ModuloInteger(ca_polls, 5) != 0 then
        return
    endif
    set ca_last = n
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
    if ModuloInteger(bits / 16, 2) == 1 then
        set s = s + " full"
    endif
    if ModuloInteger(bits / 32, 2) == 1 then
        set s = s + " empty"
    endif
    call CA_Row(s + " | " + CA_At(ca_captain) + " |" + CA_Units())
endfunction

function CA_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        set ca_captain = GetOrderTarget()
        if GetTriggerUnit() == ca_unit[1] then
            call CA_Row("move to the captain at " + CA_At(ca_captain))
        endif
    elseif GetTriggerUnit() == ca_unit[1] then
        call CA_Row(OrderId2String(GetIssuedOrderId()) + " at " + GetUnitName(GetOrderTargetUnit()))
    endif
endfunction

function CA_Point takes nothing returns nothing
    if GetTriggerUnit() == ca_unit[1] then
        call CA_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - ca_x)) + "," + I2S(R2I(GetOrderPointY() - ca_y)))
    endif
endfunction

function CA_Tell takes integer command, string name returns nothing
    call CA_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CA_Next takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    if ca_scene == 7 then
        call CA_Tell(1, "InitAssault, AddAssault")
    elseif ca_scene == 8 then
        call CA_Tell(6, "InitAssault")
    elseif ca_scene == 9 then
        call CA_Tell(2, "CaptainAttack")
    elseif ca_scene == 10 then
        call CA_Tell(4, "AttackMoveKill")
    elseif ca_scene == 11 then
        call CA_Tell(3, "CaptainGoHome")
    endif
endfunction

function CA_Death takes nothing returns nothing
    if ca_on then
        call CA_Row(GetUnitName(GetTriggerUnit()) + " dies")
        if GetTriggerUnit() == ca_guard and ca_scene >= 7 and ca_scene <= 11 then
            call TimerStart(CreateTimer(), 0.5, false, function CA_Next)
        endif
    endif
endfunction

function CA_Foe takes integer id, real x, real y, real life returns unit
    local unit u = CreateUnit(Player(0), id, ca_x + x, ca_y + y, 270.0)
    if life > 0.0 then
        call SetWidgetLife(u, life)
    else
        call SetUnitInvulnerable(u, true)
    endif
    if id == 'hfoo' then
        call PauseUnit(u, true)
    endif
    call CA_Row(GetUnitName(u) + " at " + CA_At(u))
    return u
endfunction

function CA_Make takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > 3
        set ca_unit[i] = null
        if ca_scene != 5 then
            set ca_unit[i] = CreateUnit(Player(1), 'hfoo', ca_x - 1100.0, ca_y + 330.0 + 64.0 * (i - 2), 180.0)
        endif
        set i = i + 1
    endloop
    set ca_farm = null
    set ca_guard = null
    if ca_scene == 1 then
        set ca_farm = CA_Foe('hhou', -2300.0, 450.0, 60.0)
        set ca_guard = CA_Foe('hhou', -2300.0, 850.0, 60.0)
    elseif ca_scene == 2 then
        set ca_farm = CA_Foe('hfoo', -1700.0, 400.0, 30.0)
        set ca_guard = CA_Foe('hfoo', -1700.0, 850.0, 30.0)
    elseif ca_scene <= 5 then
        set ca_farm = CA_Foe('hhou', -2300.0, 450.0, 60.0)
    elseif ca_scene == 6 then
        set ca_farm = CA_Foe('hpea', -2300.0, 450.0, 200.0)
    else
        set ca_guard = CA_Foe('hfoo', -2300.0, 450.0, 30.0)
        if ca_scene == 10 then
            set ca_farm = CA_Foe('hhou', -2940.0, 450.0, 0.0)
        endif
    endif
endfunction

function CA_End takes nothing returns integer
    if ca_scene <= 2 then
        return 40
    endif
    return 30
endfunction

// Half seconds since the scene began.
function CA_Step takes nothing returns nothing
    local integer t = ca_step
    set ca_step = ca_step + 1
    if t == 0 then
        set ca_scene = ca_scene + 1
        set ca_from = TimerGetElapsed(ca_clock)
        set ca_on = true
        set ca_last = -1
        if ca_scene > 11 then
            set ca_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-again.txt")
            return
        endif
        call CA_Tell(8, "the captain at home")
    elseif t == 1 then
        call CA_Make()
    elseif t == CA_End() then
        set ca_on = false
        call CA_Clear(Player(1))
        call CA_Clear(Player(0))
    elseif t == CA_End() + 3 then
        set ca_step = 0
    elseif t > CA_End() then
        return
    elseif t == 2 then
        call CA_Tell(1, "InitAssault, AddAssault")
    elseif t == 5 then
        if ca_scene >= 3 and ca_scene <= 5 then
            call CA_Tell(4, "AttackMoveKill")
        elseif ca_scene == 6 then
            call CA_Tell(5, "AttackMoveKill")
        else
            call CA_Tell(2, "CaptainAttack")
        endif
    elseif t == 9 then
        if ca_scene == 3 or ca_scene == 5 then
            call KillUnit(ca_farm)
        elseif ca_scene == 4 then
            call CA_Row("Farm removed")
            call RemoveUnit(ca_farm)
        elseif ca_scene == 6 then
            call CA_Row("the Peasant walks to -2300,1450")
            call IssuePointOrder(ca_farm, "move", ca_x - 2300.0, ca_y + 1450.0)
        endif
    endif
endfunction

function CA_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CA_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CA_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set ca_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ca_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ca_clock = CreateTimer()
    call TimerStart(ca_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CA_Clear(Player(0))
    call CA_Clear(Player(1))
    call CA_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', ca_x, ca_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CA_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CA_Point)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CA_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-again.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CA_First)
endfunction
