// Whether a suicide wave goes on to the player's next Farm or Footman once its first target is dead, and where its
// captain walks (#2139): SuicidePlayer at two Farms 1450 apart, SuicidePlayerUnits past a Farm at a Footman, and
// SuicidePlayer after SetStagePoint. Home is S+(-500,250), the units stand at S+(-1100,330), as in ai-captain-place.j.
// Run with: python3 tools/oww.py parity ai-captain-suicide --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-suicide.ai=tools/parity/probes/ai-captain-suicide.ai
// globals
//     integer cu_scene = 0
//     integer cu_step = 0
//     integer cu_last = -1
//     integer cu_polls = 0
//     unit array cu_unit
//     widget cu_captain = null
//     timer cu_clock = null
//     real cu_from = 0.0
//     real cu_x = 0.0
//     real cu_y = 0.0
//     boolean cu_on = false
// endglobals

function CU_Clear takes player p returns nothing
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

function CU_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cu_x)) + "," + I2S(R2I(GetWidgetY(w) - cu_y))
endfunction

function CU_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cu_scene) + " " + R2SW(TimerGetElapsed(cu_clock) - cu_from, 1, 1) + " " + s)
endfunction

function CU_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cu_unit[i] != null and GetWidgetLife(cu_unit[i]) > 0.4 then
            set s = s + " " + CU_At(cu_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CU_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cu_on then
        return
    endif
    set cu_polls = cu_polls + 1
    if n == cu_last and ModuloInteger(cu_polls, 5) != 0 then
        return
    endif
    set cu_last = n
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
    call CU_Row(s + " | " + CU_At(cu_captain) + " |" + CU_Units())
endfunction

function CU_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        set cu_captain = GetOrderTarget()
        if GetTriggerUnit() == cu_unit[1] then
            call CU_Row("move to the captain at " + CU_At(cu_captain))
        endif
    elseif GetTriggerUnit() == cu_unit[1] then
        call CU_Row(OrderId2String(GetIssuedOrderId()) + " at " + GetUnitName(GetOrderTargetUnit()))
    endif
endfunction

function CU_Point takes nothing returns nothing
    if GetTriggerUnit() == cu_unit[1] then
        call CU_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - cu_x)) + "," + I2S(R2I(GetOrderPointY() - cu_y)))
    endif
endfunction

function CU_Tell takes integer command, string name returns nothing
    call CU_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CU_Foe takes integer id, real x, real y, real life returns nothing
    local unit u = CreateUnit(Player(0), id, cu_x + x, cu_y + y, 270.0)
    call SetWidgetLife(u, life)
    if id == 'hfoo' then
        call PauseUnit(u, true)
    endif
    call CU_Row(GetUnitName(u) + " at " + CU_At(u))
endfunction

function CU_Death takes nothing returns nothing
    if cu_on then
        call CU_Row(GetUnitName(GetTriggerUnit()) + " dies at " + CU_At(GetTriggerUnit()))
    endif
endfunction

function CU_Make takes nothing returns nothing
    local integer i = 1
    call CU_Foe('hhou', -2300.0, 450.0, 60.0)
    if cu_scene == 1 then
        call CU_Foe('hhou', -2300.0, -1000.0, 60.0)
    elseif cu_scene == 2 then
        call CU_Foe('hfoo', -2300.0, -1000.0, 30.0)
    endif
    loop
        exitwhen i > 3
        set cu_unit[i] = CreateUnit(Player(1), 'hfoo', cu_x - 1100.0, cu_y + 330.0 + 64.0 * (i - 2), 180.0)
        set i = i + 1
    endloop
endfunction

// Half seconds since the scene began.
function CU_Step takes nothing returns nothing
    local integer t = cu_step
    set cu_step = cu_step + 1
    if t == 0 then
        set cu_scene = cu_scene + 1
        set cu_from = TimerGetElapsed(cu_clock)
        set cu_on = true
        set cu_last = -1
        if cu_scene > 3 then
            set cu_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-suicide.txt")
            return
        endif
        call CU_Tell(8, "the captain at home")
    elseif t == 1 then
        call CU_Make()
    elseif t == 2 then
        call CU_Tell(1, "InitAssault, AddAssault")
    elseif t == 5 then
        if cu_scene == 1 then
            call CU_Tell(2, "SuicidePlayer")
        elseif cu_scene == 2 then
            call CU_Tell(3, "SuicidePlayerUnits")
        else
            call CU_Tell(4, "SetStagePoint -1700,-600, SuicidePlayer")
        endif
    elseif t == 64 then
        set cu_on = false
        call CU_Clear(Player(0))
        call CU_Clear(Player(1))
    elseif t == 67 then
        set cu_step = 0
    endif
endfunction

function CU_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CU_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CU_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cu_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cu_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cu_clock = CreateTimer()
    call TimerStart(cu_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CU_Clear(Player(0))
    call CU_Clear(Player(1))
    call CU_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cu_x, cu_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CU_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CU_Point)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CU_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-suicide.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CU_First)
endfunction
