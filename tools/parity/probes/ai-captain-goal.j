// What an attack captain does at its goal, and what the other natives do to its place (#2139): an enemy's Farm or
// Footman at the goal or near it, InitAssault alone, losses in a full group, TeleportCaptain, ResetCaptainLocs,
// ClearCaptainTargets, and CaptainAttack with the group far from the captain. The scene is ai-captain-place.j's: from S,
// home (-500,250), goal (-2300,450), Footmen at (-1100,330). A row is written every half second and at a change.
// Run with: python3 tools/oww.py parity ai-captain-goal --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-goal.ai=tools/parity/probes/ai-captain-goal.ai
// globals
//     integer cg_scene = 0
//     integer cg_step = 0
//     integer cg_last = -1
//     integer cg_polls = 0
//     unit array cg_unit
//     unit cg_foe = null
//     widget cg_captain = null
//     timer cg_clock = null
//     real cg_from = 0.0
//     real cg_x = 0.0
//     real cg_y = 0.0
//     boolean cg_on = false
// endglobals

function CG_Clear takes player p returns nothing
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

function CG_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cg_x)) + "," + I2S(R2I(GetWidgetY(w) - cg_y))
endfunction

function CG_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cg_scene) + " " + R2SW(TimerGetElapsed(cg_clock) - cg_from, 1, 1) + " " + s)
endfunction

function CG_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cg_unit[i] != null and GetWidgetLife(cg_unit[i]) > 0.4 then
            set s = s + " " + CG_At(cg_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CG_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cg_on then
        return
    endif
    set cg_polls = cg_polls + 1
    if n == cg_last and ModuloInteger(cg_polls, 5) != 0 then
        return
    endif
    set cg_last = n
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
    call CG_Row(s + " | " + CG_At(cg_captain) + " |" + CG_Units())
endfunction

function CG_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        set cg_captain = GetOrderTarget()
        if GetTriggerUnit() == cg_unit[1] then
            call CG_Row("move to the captain at " + CG_At(cg_captain))
        endif
    endif
endfunction

function CG_Point takes nothing returns nothing
    if GetTriggerUnit() == cg_unit[1] then
        call CG_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - cg_x)) + "," + I2S(R2I(GetOrderPointY() - cg_y)))
    endif
endfunction

function CG_Death takes nothing returns nothing
    if cg_on then
        call CG_Row(GetUnitName(GetTriggerUnit()) + " dies")
    endif
endfunction

function CG_Tell takes integer command, string name returns nothing
    call CG_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CG_Make takes nothing returns nothing
    local integer i = 1
    local real x = cg_x - 1100.0
    local real y = cg_y + 330.0
    if cg_scene >= 7 and cg_scene <= 9 then
        set x = GetWidgetX(cg_captain) - 660.0 - 40.0 * (cg_scene - 7)
        set y = GetWidgetY(cg_captain)
    endif
    loop
        exitwhen i > 3
        set cg_unit[i] = null
        if cg_scene != 5 then
            set cg_unit[i] = CreateUnit(Player(1), 'hfoo', x, y + 64.0 * (i - 2), 180.0)
        endif
        set i = i + 1
    endloop
    set cg_foe = null
    if cg_scene == 1 or cg_scene == 2 then
        set cg_foe = CreateUnit(Player(0), 'hhou', cg_x - 2300.0, cg_y + 450.0, 270.0)
        if cg_scene == 1 then
            call SetWidgetLife(cg_foe, 60.0)
        else
            call SetUnitInvulnerable(cg_foe, true)
        endif
    elseif cg_scene == 3 then
        set cg_foe = CreateUnit(Player(0), 'hhou', cg_x - 3100.0, cg_y + 450.0, 270.0)
    elseif cg_scene == 4 then
        set cg_foe = CreateUnit(Player(0), 'hfoo', cg_x - 3000.0, cg_y + 450.0, 270.0)
        call PauseUnit(cg_foe, true)
    elseif cg_scene == 10 then
        set cg_foe = CreateUnit(Player(0), 'hfoo', cg_x - 1700.0, cg_y + 400.0, 270.0)
        call PauseUnit(cg_foe, true)
    endif
    if cg_foe != null then
        call CG_Row(GetUnitName(cg_foe) + " at " + CG_At(cg_foe))
    endif
endfunction

function CG_End takes nothing returns integer
    if cg_scene <= 4 or cg_scene == 10 then
        return 44
    elseif cg_scene == 5 then
        return 22
    elseif cg_scene == 6 then
        return 26
    endif
    return 6
endfunction

// Half seconds since the scene began.
function CG_Step takes nothing returns nothing
    local integer t = cg_step
    set cg_step = cg_step + 1
    if t == 0 then
        set cg_scene = cg_scene + 1
        set cg_from = TimerGetElapsed(cg_clock)
        set cg_on = true
        set cg_last = -1
        if cg_scene > 10 then
            set cg_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-goal.txt")
            return
        endif
        call CG_Make()
    elseif t == CG_End() then
        set cg_on = false
        call CG_Clear(Player(1))
        call CG_Clear(Player(0))
    elseif t == CG_End() + 4 then
        set cg_step = 0
    elseif t > CG_End() then
        return
    elseif cg_scene <= 4 or cg_scene == 10 then
        if t == 1 then
            call CG_Tell(1, "InitAssault, AddAssault")
        elseif t == 5 then
            call CG_Tell(2, "CaptainAttack")
        endif
    elseif cg_scene == 5 then
        if t == 1 then
            call CG_Tell(5, "InitAssault")
        elseif t == 5 or t == 13 then
            call CG_Tell(6, "TeleportCaptain")
        elseif t == 9 then
            call CG_Tell(7, "ResetCaptainLocs")
        elseif t == 17 then
            call CG_Tell(3, "CaptainGoHome")
        endif
    elseif cg_scene == 6 then
        if t == 1 then
            call CG_Tell(4, "InitAssault, AddAssault of three")
        elseif t == 4 then
            call KillUnit(cg_unit[1])
        elseif t == 6 then
            call KillUnit(cg_unit[2])
        elseif t == 8 then
            call CG_Tell(2, "CaptainAttack")
        elseif t == 12 then
            call CG_Tell(8, "ClearCaptainTargets")
        elseif t == 16 then
            call CG_Tell(6, "TeleportCaptain")
        elseif t == 20 then
            call CG_Tell(7, "ResetCaptainLocs")
        endif
    elseif t == 1 then
        call CG_Tell(9, "InitAssault, AddAssault, CaptainAttack")
    endif
endfunction

function CG_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CG_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CG_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cg_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cg_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cg_clock = CreateTimer()
    call TimerStart(cg_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CG_Clear(Player(0))
    call CG_Clear(Player(1))
    call CG_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cg_x, cg_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CG_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CG_Point)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CG_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-goal.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CG_First)
endfunction
