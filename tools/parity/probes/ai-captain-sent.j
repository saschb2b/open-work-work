// How an attack captain that was sent moves: AttackMoveKill and CaptainAttack past a weak Footman, AttackMoveKill at a
// Farm it cannot kill, one without units, a goal nobody can walk to, flying units, SuicidePlayer, a paused group, how
// far from its captain a group has to stand for the captain to come to it, and ClearCaptainTargets under way (#2139). The scene is
// ai-captain-place.j's: from S, home (-500,250), goal (-2300,450), units at (-1100,330).
// Run with: python3 tools/oww.py parity ai-captain-sent --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-sent.ai=tools/parity/probes/ai-captain-sent.ai
// globals
//     integer cs_scene = 0
//     integer cs_step = 0
//     integer cs_last = -1
//     integer cs_polls = 0
//     unit array cs_unit
//     unit cs_farm = null
//     unit cs_guard = null
//     widget cs_captain = null
//     timer cs_clock = null
//     real cs_from = 0.0
//     real cs_x = 0.0
//     real cs_y = 0.0
//     boolean cs_on = false
// endglobals

function CS_Clear takes player p returns nothing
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

function CS_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cs_x)) + "," + I2S(R2I(GetWidgetY(w) - cs_y))
endfunction

function CS_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cs_scene) + " " + R2SW(TimerGetElapsed(cs_clock) - cs_from, 1, 1) + " " + s)
endfunction

function CS_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cs_unit[i] != null and GetWidgetLife(cs_unit[i]) > 0.4 then
            set s = s + " " + CS_At(cs_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CS_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cs_on then
        return
    endif
    set cs_polls = cs_polls + 1
    if n == cs_last and ModuloInteger(cs_polls, 5) != 0 then
        return
    endif
    set cs_last = n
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
    call CS_Row(s + " | " + CS_At(cs_captain) + " |" + CS_Units())
endfunction

function CS_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        set cs_captain = GetOrderTarget()
        if GetTriggerUnit() == cs_unit[1] then
            call CS_Row("move to the captain at " + CS_At(cs_captain))
        endif
    elseif GetTriggerUnit() == cs_unit[1] then
        call CS_Row(OrderId2String(GetIssuedOrderId()) + " at " + GetUnitName(GetOrderTargetUnit()))
    endif
endfunction

function CS_Point takes nothing returns nothing
    if GetTriggerUnit() == cs_unit[1] then
        call CS_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - cs_x)) + "," + I2S(R2I(GetOrderPointY() - cs_y)))
    endif
endfunction

function CS_Death takes nothing returns nothing
    if cs_on then
        call CS_Row(GetUnitName(GetTriggerUnit()) + " dies")
    endif
endfunction

function CS_Tell takes integer command, string name returns nothing
    call CS_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CS_Make takes nothing returns nothing
    local integer i = 1
    local integer kind = 'hfoo'
    local real x = cs_x - 1100.0
    local real y = cs_y + 330.0
    if cs_scene == 7 then
        set kind = 'hgry'
    elseif cs_scene >= 10 and cs_scene <= 13 then
        set x = cs_x - 1120.0 - 10.0 * (cs_scene - 10)
        set y = cs_y + 250.0
    endif
    loop
        exitwhen i > 3
        set cs_unit[i] = null
        if cs_scene == 14 then
            set cs_unit[i] = CreateUnit(Player(1), kind, cs_x - 500.0 - 400.0 * i, y, 180.0)
        elseif cs_scene != 4 and cs_scene != 6 then
            set cs_unit[i] = CreateUnit(Player(1), kind, x, y + 64.0 * (i - 2), 180.0)
        endif
        set i = i + 1
    endloop
    set cs_farm = null
    set cs_guard = null
    if cs_scene <= 4 or cs_scene == 8 or cs_scene == 15 then
        set cs_farm = CreateUnit(Player(0), 'hhou', cs_x - 2300.0, cs_y + 450.0, 270.0)
        call SetWidgetLife(cs_farm, 60.0)
        call SetUnitInvulnerable(cs_farm, cs_scene == 3 or cs_scene == 4)
        call CS_Row(GetUnitName(cs_farm) + " at " + CS_At(cs_farm))
    endif
    if cs_scene == 1 or cs_scene == 2 then
        set cs_guard = CreateUnit(Player(0), 'hfoo', cs_x - 1700.0, cs_y + 400.0, 270.0)
        call SetWidgetLife(cs_guard, 30.0)
        call PauseUnit(cs_guard, true)
        call CS_Row(GetUnitName(cs_guard) + " at " + CS_At(cs_guard))
    endif
endfunction

function CS_End takes nothing returns integer
    if cs_scene <= 3 or cs_scene == 5 or cs_scene == 8 or cs_scene == 15 then
        return 52
    elseif cs_scene == 7 or cs_scene == 9 then
        return 40
    elseif cs_scene == 4 or cs_scene == 6 then
        return 26
    endif
    return 8
endfunction

// Half seconds since the scene began.
function CS_Step takes nothing returns nothing
    local integer t = cs_step
    local integer i = 1
    set cs_step = cs_step + 1
    if t == 0 then
        set cs_scene = cs_scene + 1
        set cs_from = TimerGetElapsed(cs_clock)
        set cs_on = true
        set cs_last = -1
        if cs_scene > 15 then
            set cs_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-sent.txt")
            return
        endif
        call CS_Tell(8, "the captain at home")
    elseif t == 1 then
        call CS_Make()
    elseif t == CS_End() then
        set cs_on = false
        call CS_Clear(Player(1))
        call CS_Clear(Player(0))
    elseif t == CS_End() + 3 then
        set cs_step = 0
    elseif t > CS_End() then
        return
    elseif cs_scene >= 10 and cs_scene <= 14 then
        if t == 2 then
            call CS_Tell(7, "InitAssault, AddAssault, CaptainAttack")
        endif
    elseif t == 2 then
        call CS_Tell(1, "InitAssault, AddAssault")
    elseif t == 5 then
        if cs_scene == 1 or cs_scene == 3 or cs_scene == 4 or cs_scene == 15 then
            call CS_Tell(4, "AttackMoveKill")
        elseif cs_scene == 5 or cs_scene == 6 then
            call CS_Tell(5, "CaptainAttack past the wood")
        elseif cs_scene == 8 then
            call CS_Tell(6, "SuicidePlayer")
        else
            call CS_Tell(2, "CaptainAttack")
        endif
    elseif cs_scene == 9 and (t == 8 or t == 28) then
        loop
            exitwhen i > 3
            call PauseUnit(cs_unit[i], t == 8)
            set i = i + 1
        endloop
        call CS_Row("pause " + I2S(t))
    elseif cs_scene == 15 and t == 9 then
        call CS_Tell(9, "ClearCaptainTargets")
    endif
endfunction

function CS_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CS_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CS_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cs_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cs_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cs_clock = CreateTimer()
    call TimerStart(cs_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CS_Clear(Player(0))
    call CS_Clear(Player(1))
    call CS_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cs_x, cs_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CS_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CS_Point)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CS_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-sent.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CS_First)
endfunction
