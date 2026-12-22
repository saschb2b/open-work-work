// Which enemy an attack captain takes next once the one its group fought is dead, by how far it stands from the captain
// (#2139): a second paused Footman 300 to 520 from it, behind the first, and a Rifleman that shoots from farther off. And what
// AttackMoveXY and SuicidePlayer do while it runs home. The scene is ai-captain-place.j's: from S, home (-500,250),
// units at (-1100,330), the first Footman at (-1700,400).
// Run with: python3 tools/oww.py parity ai-captain-next --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-next.ai=tools/parity/probes/ai-captain-next.ai
// globals
//     integer cn_scene = 0
//     integer cn_step = 0
//     integer cn_last = -1
//     integer cn_polls = 0
//     unit array cn_unit
//     unit cn_farm = null
//     unit cn_guard = null
//     widget cn_captain = null
//     timer cn_clock = null
//     real cn_from = 0.0
//     real array cn_gap
//     real cn_x = 0.0
//     real cn_y = 0.0
//     boolean cn_on = false
// endglobals

function CN_Clear takes player p returns nothing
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

function CN_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - cn_x)) + "," + I2S(R2I(GetWidgetY(w) - cn_y))
endfunction

function CN_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cn_scene) + " " + R2SW(TimerGetElapsed(cn_clock) - cn_from, 1, 1) + " " + s)
endfunction

function CN_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if cn_unit[i] != null and GetWidgetLife(cn_unit[i]) > 0.4 then
            set s = s + " " + CN_At(cn_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CN_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not cn_on then
        return
    endif
    set cn_polls = cn_polls + 1
    if n == cn_last and ModuloInteger(cn_polls, 5) != 0 then
        return
    endif
    set cn_last = n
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
    call CN_Row(s + " | " + CN_At(cn_captain) + " |" + CN_Units())
endfunction

function CN_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        set cn_captain = GetOrderTarget()
        if GetTriggerUnit() == cn_unit[1] then
            call CN_Row("move to the captain at " + CN_At(cn_captain))
        endif
    elseif GetTriggerUnit() == cn_unit[1] then
        call CN_Row(OrderId2String(GetIssuedOrderId()) + " at " + GetUnitName(GetOrderTargetUnit()))
    endif
endfunction

function CN_Point takes nothing returns nothing
    if GetTriggerUnit() == cn_unit[1] then
        call CN_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - cn_x)) + "," + I2S(R2I(GetOrderPointY() - cn_y)))
    endif
endfunction

function CN_Tell takes integer command, string name returns nothing
    call CN_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CN_Next takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    if cn_scene == 7 then
        call CN_Tell(4, "AttackMoveXY")
    else
        call CN_Tell(5, "SuicidePlayer")
    endif
endfunction

function CN_Far takes unit u returns string
    local real dx = GetWidgetX(cn_captain) - GetWidgetX(u)
    local real dy = GetWidgetY(cn_captain) - GetWidgetY(u)
    return I2S(R2I(SquareRoot(dx * dx + dy * dy)))
endfunction

function CN_Death takes nothing returns nothing
    if cn_on then
        call CN_Row(GetUnitName(GetTriggerUnit()) + " dies, the captain " + CN_Far(cn_guard) + " from the other")
        if GetTriggerUnit() == cn_farm and cn_scene >= 7 then
            call TimerStart(CreateTimer(), 0.5, false, function CN_Next)
        endif
    endif
endfunction

function CN_Foe takes integer id, real x, real y, real life returns unit
    local unit u = CreateUnit(Player(0), id, cn_x + x, cn_y + y, 270.0)
    if life > 0.0 then
        call SetWidgetLife(u, life)
    else
        call SetUnitInvulnerable(u, true)
    endif
    if id == 'hfoo' then
        call PauseUnit(u, true)
    endif
    call CN_Row(GetUnitName(u) + " at " + CN_At(u))
    return u
endfunction

function CN_Make takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > 3
        set cn_unit[i] = CreateUnit(Player(1), 'hfoo', cn_x - 1100.0, cn_y + 330.0 + 64.0 * (i - 2), 180.0)
        set i = i + 1
    endloop
    set cn_farm = CN_Foe('hfoo', -1700.0, 400.0, 150.0)
    if cn_scene <= 5 then
        set cn_guard = CN_Foe('hfoo', -1505.0 - cn_gap[cn_scene], 400.0, 30.0)
    elseif cn_scene == 6 then
        set cn_guard = CN_Foe('hrif', -2150.0, 400.0, 30.0)
    else
        set cn_guard = CN_Foe('hhou', -2300.0, 1000.0, 60.0)
    endif
endfunction

function CN_End takes nothing returns integer
    if cn_scene == 8 then
        return 44
    endif
    return 32
endfunction

// Half seconds since the scene began.
function CN_Step takes nothing returns nothing
    local integer t = cn_step
    set cn_step = cn_step + 1
    if t == 0 then
        set cn_scene = cn_scene + 1
        set cn_from = TimerGetElapsed(cn_clock)
        set cn_on = true
        set cn_last = -1
        if cn_scene > 8 then
            set cn_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-next.txt")
            return
        endif
        call CN_Tell(8, "the captain at home")
    elseif t == 1 then
        call CN_Make()
    elseif t == CN_End() then
        set cn_on = false
        call CN_Clear(Player(1))
        call CN_Clear(Player(0))
    elseif t == CN_End() + 3 then
        set cn_step = 0
    elseif t > CN_End() then
        return
    elseif t == 2 then
        call CN_Tell(1, "InitAssault, AddAssault")
    elseif t == 5 then
        call CN_Tell(6, "CaptainAttack")
    endif
endfunction

function CN_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CN_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CN_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cn_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cn_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set cn_clock = CreateTimer()
    set cn_gap[1] = 300.0
    set cn_gap[2] = 400.0
    set cn_gap[3] = 440.0
    set cn_gap[4] = 480.0
    set cn_gap[5] = 520.0
    call TimerStart(cn_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CN_Clear(Player(0))
    call CN_Clear(Player(1))
    call CN_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cn_x, cn_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CN_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CN_Point)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function CN_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-next.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CN_First)
endfunction
