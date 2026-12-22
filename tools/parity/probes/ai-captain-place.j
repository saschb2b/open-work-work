// Where an attack captain is while its Footmen walk out and home, and what its natives answer there (#2139). A computer
// at S has its captain's home at S+(-500,250) and sends it to S+(-2300,450); Footmen start at S+(-1100,330). The captain
// is the widget that AddAssault's "move" orders name. A row is written every half second and when an answer changes:
// seconds in the scene, the group's size, the natives that are true, the captain's place and the Footmen's, from S.
// Run with: python3 tools/oww.py parity ai-captain-place --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-place.ai=tools/parity/probes/ai-captain-place.ai
// globals
//     integer cp_scene = 0
//     integer cp_step = 0
//     integer cp_last = -1
//     integer cp_polls = 0
//     unit array cp_unit
//     widget cp_captain = null
//     timer cp_clock = null
//     real cp_from = 0.0
//     real cp_x = 0.0
//     real cp_y = 0.0
//     boolean cp_on = false
// endglobals

function CP_Clear takes player p returns nothing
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

function CP_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cp_x)) + "," + I2S(R2I(GetWidgetY(w) - cp_y))
endfunction

function CP_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cp_scene) + " " + R2SW(TimerGetElapsed(cp_clock) - cp_from, 1, 1) + " " + s)
endfunction

function CP_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cp_unit[i] != null then
            set s = s + " " + CP_At(cp_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CP_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cp_on then
        return
    endif
    set cp_polls = cp_polls + 1
    if n == cp_last and ModuloInteger(cp_polls, 5) != 0 then
        return
    endif
    set cp_last = n
    if ModuloInteger(bits, 2) == 1 then
        set s = s + " home"
    endif
    if ModuloInteger(bits / 2, 2) == 1 then
        set s = s + " goal"
    endif
    if ModuloInteger(bits / 4, 2) == 1 then
        set s = s + " retreating"
    endif
    if ModuloInteger(bits / 16, 2) == 1 then
        set s = s + " full"
    endif
    if ModuloInteger(bits / 32, 2) == 1 then
        set s = s + " empty"
    endif
    call CP_Row(s + " | " + CP_At(cp_captain) + " |" + CP_Units())
endfunction

function CP_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        if cp_captain != null and cp_captain != GetOrderTarget() then
            call CP_Row("another widget")
        endif
        set cp_captain = GetOrderTarget()
        call CP_Row("move to the captain at " + CP_At(cp_captain) + " from " + CP_At(GetTriggerUnit()))
    endif
endfunction

function CP_Point takes nothing returns nothing
    if GetTriggerUnit() == cp_unit[1] then
        call CP_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - cp_x)) + "," + I2S(R2I(GetOrderPointY() - cp_y)))
    endif
endfunction

function CP_Tell takes integer command, string name returns nothing
    call CP_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CP_Make takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > 3
        set cp_unit[i] = null
        if cp_scene == 9 then
            if i == 1 then
                set cp_unit[i] = CreateUnit(Player(1), 'hfoo', cp_x - 1100.0, cp_y + 330.0, 180.0)
            elseif i == 2 then
                set cp_unit[i] = CreateUnit(Player(1), 'hfoo', cp_x - 600.0, cp_y + 250.0, 180.0)
            else
                set cp_unit[i] = CreateUnit(Player(1), 'hfoo', cp_x - 2100.0, cp_y + 430.0, 180.0)
            endif
        elseif cp_scene == 10 then
            set cp_unit[i] = CreateUnit(Player(1), 'hfoo', cp_x - 500.0, cp_y + 250.0 + 64.0 * (i - 2), 180.0)
        elseif cp_scene != 2 then
            set cp_unit[i] = CreateUnit(Player(1), 'hfoo', cp_x - 1100.0, cp_y + 330.0 + 64.0 * (i - 2), 180.0)
        endif
        set i = i + 1
    endloop
    if cp_scene == 8 then
        call SetUnitMoveSpeed(cp_unit[1], 135.0)
    endif
endfunction

function CP_All takes boolean kill returns nothing
    local integer i = 1
    loop
        exitwhen i > 3
        if kill then
            call KillUnit(cp_unit[i])
        else
            call RemoveGuardPosition(cp_unit[i])
        endif
        set i = i + 1
    endloop
    if kill then
        call CP_Row("all three die")
    else
        call CP_Row("all three released")
    endif
endfunction

// The half second of CaptainGoHome in each scene.
function CP_Return takes nothing returns integer
    if cp_scene == 2 or cp_scene == 3 or cp_scene == 8 then
        return 24
    elseif cp_scene == 4 then
        return 22
    elseif cp_scene == 5 then
        return -1
    elseif cp_scene == 10 then
        return 7
    endif
    return 18
endfunction

function CP_End takes nothing returns integer
    if cp_scene == 2 or cp_scene == 3 then
        return 32
    elseif cp_scene == 4 then
        return 30
    elseif cp_scene == 5 then
        return 16
    elseif cp_scene == 8 then
        return 52
    elseif cp_scene == 10 or cp_scene == 11 then
        return 20
    endif
    return 38
endfunction

// Half seconds since the scene began.
function CP_Step takes nothing returns nothing
    local integer t = cp_step
    set cp_step = cp_step + 1
    if t == 0 then
        set cp_scene = cp_scene + 1
        set cp_from = TimerGetElapsed(cp_clock)
        set cp_on = true
        set cp_last = -1
        if cp_scene > 11 then
            set cp_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-place.txt")
            return
        endif
        call CP_Make()
    elseif t == 1 then
        if cp_scene == 11 then
            call CP_Tell(4, "InitAssault, AddAssault of three")
        else
            call CP_Tell(1, "InitAssault, AddAssault")
        endif
    elseif t == 2 and cp_scene == 7 then
        call PauseUnit(cp_unit[1], true)
        call CP_Row("one paused")
    elseif t == 5 then
        call CP_Tell(2, "CaptainAttack")
    elseif t == 9 and (cp_scene == 3 or cp_scene == 5) then
        call CP_All(cp_scene == 5)
    elseif t == 9 and (cp_scene == 6 or cp_scene == 11) then
        call RemoveGuardPosition(cp_unit[1])
        call CP_Row("one released")
    elseif t == 18 and cp_scene == 4 then
        call CP_All(false)
    elseif t == CP_Return() then
        call CP_Tell(3, "CaptainGoHome")
    elseif t == CP_End() then
        set cp_on = false
        call CP_Clear(Player(1))
    elseif t == CP_End() + 4 then
        set cp_step = 0
    endif
endfunction

function CP_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CP_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CP_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cp_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cp_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cp_clock = CreateTimer()
    call TimerStart(cp_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE start " + I2S(R2I(cp_x)) + "," + I2S(R2I(cp_y)))
    call CP_Clear(Player(1))
    call CP_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cp_x, cp_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CP_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CP_Point)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-place.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CP_First)
endfunction
