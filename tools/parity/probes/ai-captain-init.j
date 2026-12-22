// Whom an attack captain's group holds after InitAssault and AddAssault, and whom they order (#2139): InitAssault with a
// standing group, a smaller and a different request after it, both while the captain is on its way, and FormGroup's
// retries of a request that is one Footman short. The scene is ai-captain-place.j's: from S, home (-500,250), goal
// (-2300,450), Footmen 1 to 3 at (-1100,330), Riflemen 4 and 5 beside them.
// Run with: python3 tools/oww.py parity ai-captain-init --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-init.ai=tools/parity/probes/ai-captain-init.ai
// globals
//     integer ci_scene = 0
//     integer ci_step = 0
//     integer ci_last = -1
//     integer ci_gold = -1
//     integer ci_polls = 0
//     unit array ci_unit
//     widget ci_captain = null
//     timer ci_clock = null
//     real ci_from = 0.0
//     real ci_x = 0.0
//     real ci_y = 0.0
//     boolean ci_on = false
// endglobals

function CI_Clear takes player p returns nothing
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

function CI_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - ci_x)) + "," + I2S(R2I(GetWidgetY(w) - ci_y))
endfunction

function CI_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(ci_scene) + " " + R2SW(TimerGetElapsed(ci_clock) - ci_from, 1, 1) + " " + s)
endfunction

function CI_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 5
        if ci_unit[i] != null and GetWidgetLife(ci_unit[i]) > 0.4 then
            set s = s + " " + CI_At(ci_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CI_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer g = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100) + " got " + I2S(g)
    if not ci_on then
        return
    endif
    set ci_polls = ci_polls + 1
    if n == ci_last and g == ci_gold and ModuloInteger(ci_polls, 5) != 0 then
        return
    endif
    set ci_last = n
    set ci_gold = g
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
    call CI_Row(s + " | " + CI_At(ci_captain) + " |" + CI_Units())
endfunction

function CI_Name takes unit u returns string
    local integer i = 1
    loop
        exitwhen i > 5
        if u == ci_unit[i] then
            return I2S(i) + ": "
        endif
        set i = i + 1
    endloop
    return "?: "
endfunction

function CI_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        set ci_captain = GetOrderTarget()
        call CI_Row(CI_Name(GetTriggerUnit()) + "move to the captain at " + CI_At(ci_captain))
    else
        call CI_Row(CI_Name(GetTriggerUnit()) + OrderId2String(GetIssuedOrderId()) + " at " + GetUnitName(GetOrderTargetUnit()))
    endif
endfunction

function CI_Point takes nothing returns nothing
    call CI_Row(CI_Name(GetTriggerUnit()) + OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - ci_x)) + "," + I2S(R2I(GetOrderPointY() - ci_y)))
endfunction

function CI_Tell takes integer command, string name returns nothing
    call CI_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CI_Make takes integer index, integer id, real y returns nothing
    set ci_unit[index] = CreateUnit(Player(1), id, ci_x - 1100.0, ci_y + y, 180.0)
endfunction

// Half seconds since the scene began.
function CI_Step takes nothing returns nothing
    local integer t = ci_step
    set ci_step = ci_step + 1
    if t == 0 then
        set ci_scene = ci_scene + 1
        set ci_from = TimerGetElapsed(ci_clock)
        set ci_on = true
        set ci_last = -1
        if ci_scene > 3 then
            set ci_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-init.txt")
            return
        endif
        call CI_Tell(8, "the captain at home")
    elseif t == 1 then
        call CI_Make(1, 'hfoo', 266.0)
        call CI_Make(2, 'hfoo', 330.0)
        call CI_Make(3, 'hfoo', 394.0)
        set ci_unit[4] = null
        set ci_unit[5] = null
        if ci_scene == 1 then
            call CI_Make(4, 'hrif', 458.0)
            call CI_Make(5, 'hrif', 522.0)
        endif
    elseif t == 30 then
        set ci_on = false
        call CI_Clear(Player(1))
    elseif t == 33 then
        set ci_step = 0
    elseif t > 30 then
        return
    elseif t == 2 then
        if ci_scene == 3 then
            call CI_Tell(4, "InitAssault, AddAssault of four Footmen")
        else
            call CI_Tell(1, "InitAssault, AddAssault of three Footmen")
        endif
    elseif ci_scene == 1 then
        if t == 8 then
            call CI_Tell(5, "InitAssault")
        elseif t == 12 then
            call CI_Tell(2, "AddAssault of one Footman")
        elseif t == 16 then
            call CI_Tell(3, "InitAssault, AddAssault of two Riflemen")
        elseif t == 22 then
            call CI_Tell(6, "CaptainAttack")
        endif
    elseif ci_scene == 2 then
        if t == 5 then
            call CI_Tell(6, "CaptainAttack")
        elseif t == 10 then
            call CI_Tell(5, "InitAssault")
        elseif t == 14 then
            call CI_Tell(1, "InitAssault, AddAssault of three Footmen")
        endif
    elseif t == 8 then
        call CI_Tell(4, "InitAssault, AddAssault of four Footmen")
    elseif t == 14 then
        call CI_Make(4, 'hfoo', 458.0)
        call CI_Row("a fourth Footman")
    elseif t == 16 then
        call CI_Tell(4, "InitAssault, AddAssault of four Footmen")
    endif
endfunction

function CI_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CI_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CI_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set ci_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ci_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ci_clock = CreateTimer()
    call TimerStart(ci_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CI_Clear(Player(0))
    call CI_Clear(Player(1))
    call CI_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', ci_x, ci_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CI_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CI_Point)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-init.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CI_First)
endfunction
