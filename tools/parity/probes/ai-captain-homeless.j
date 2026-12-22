// Where an attack captain is, and where its natives send its Footmen, when no script gave it a home (#2139): without a
// town hall, with one far from any Gold Mine, with one beside its mine, and after that one is gone. The goal is
// S+(-2300,450) and the units stand at S+(-1100,330), as in ai-captain-place.j.
// Run with: python3 tools/oww.py parity ai-captain-homeless --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-homeless.ai=tools/parity/probes/ai-captain-homeless.ai
// globals
//     integer ch_scene = 0
//     integer ch_step = 0
//     integer ch_last = -1
//     integer ch_polls = 0
//     unit array ch_unit
//     widget ch_captain = null
//     timer ch_clock = null
//     real ch_from = 0.0
//     real ch_x = 0.0
//     real ch_y = 0.0
//     boolean ch_on = false
// endglobals

function CH_Clear takes boolean halls returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(1), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if halls or GetUnitTypeId(u) != 'htow' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function CH_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - ch_x)) + "," + I2S(R2I(GetWidgetY(w) - ch_y))
endfunction

function CH_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(ch_scene) + " " + R2SW(TimerGetElapsed(ch_clock) - ch_from, 1, 1) + " " + s)
endfunction

function CH_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 3
        if ch_unit[i] != null and GetWidgetLife(ch_unit[i]) > 0.4 then
            set s = s + " " + CH_At(ch_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function CH_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local integer bits = ModuloInteger(n, 100)
    local string s = "size " + I2S(n / 100)
    if not ch_on then
        return
    endif
    set ch_polls = ch_polls + 1
    if n == ch_last and ModuloInteger(ch_polls, 5) != 0 then
        return
    endif
    set ch_last = n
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
    call CH_Row(s + " | " + CH_At(ch_captain) + " |" + CH_Units())
endfunction

function CH_Order takes nothing returns nothing
    if GetIssuedOrderId() == 851986 and GetOrderTargetUnit() == null and GetOrderTargetDestructable() == null and GetOrderTargetItem() == null then
        set ch_captain = GetOrderTarget()
        if GetTriggerUnit() == ch_unit[1] then
            call CH_Row("move to the captain at " + CH_At(ch_captain))
        endif
    elseif GetTriggerUnit() == ch_unit[1] then
        call CH_Row(OrderId2String(GetIssuedOrderId()) + " at " + GetUnitName(GetOrderTargetUnit()))
    endif
endfunction

function CH_Point takes nothing returns nothing
    if GetTriggerUnit() == ch_unit[1] then
        call CH_Row(OrderId2String(GetIssuedOrderId()) + " to " + I2S(R2I(GetOrderPointX() - ch_x)) + "," + I2S(R2I(GetOrderPointY() - ch_y)))
    endif
endfunction

function CH_Tell takes integer command, string name returns nothing
    call CH_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function CH_Make takes nothing returns nothing
    local integer i = 1
    if ch_scene == 2 then
        call CH_Row("a hall at " + CH_At(CreateUnit(Player(1), 'htow', ch_x - 2900.0, ch_y - 700.0, 270.0)))
    elseif ch_scene == 3 then
        call CH_Row("a hall at " + CH_At(CreateUnit(Player(1), 'htow', ch_x, ch_y, 270.0)))
    endif
    loop
        exitwhen i > 3
        set ch_unit[i] = CreateUnit(Player(1), 'hfoo', ch_x - 1100.0, ch_y + 330.0 + 64.0 * (i - 2), 180.0)
        set i = i + 1
    endloop
endfunction

// Half seconds since the scene began.
function CH_Step takes nothing returns nothing
    local integer t = ch_step
    set ch_step = ch_step + 1
    if t == 0 then
        set ch_scene = ch_scene + 1
        set ch_from = TimerGetElapsed(ch_clock)
        set ch_on = true
        set ch_last = -1
        if ch_scene > 4 then
            set ch_on = false
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-homeless.txt")
            return
        endif
        call CH_Make()
    elseif t == 1 and ch_scene <= 3 then
        call CH_Tell(4, "CreateCaptains")
    elseif t == 3 then
        call CH_Tell(1, "InitAssault, AddAssault")
    elseif t == 7 then
        call CH_Tell(2, "CaptainAttack")
    elseif t == 14 then
        call CH_Tell(3, "CaptainGoHome")
    elseif t == 28 then
        set ch_on = false
        call CH_Clear(ch_scene != 1)
    elseif t == 31 then
        set ch_step = 0
    endif
endfunction

function CH_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function CH_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function CH_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set ch_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ch_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set ch_clock = CreateTimer()
    call TimerStart(ch_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CH_Clear(true)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function CH_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function CH_Point)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-homeless.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CH_First)
endfunction
