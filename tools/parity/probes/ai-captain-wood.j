// Whether a harvest pass takes Ghouls out of the attack captain's group (#2139), which InitAssault does not empty: a
// pass with three of six Ghouls in the group, after an InitAssault alone and after one that asks for a single Ghoul;
// and AddAssault once all six are on their way to the trees.
// Run with: python3 tools/oww.py parity ai-captain-wood --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-wood.ai=tools/parity/probes/ai-captain-wood.ai
// globals
//     integer cw_scene = 0
//     integer cw_step = 0
//     integer cw_size = -1
//     unit array cw_unit
//     string array cw_seen
//     timer cw_clock = null
//     real cw_from = 0.0
//     boolean cw_on = false
// endglobals

function CW_Clear takes player p returns nothing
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

function CW_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cw_scene) + " " + R2SW(TimerGetElapsed(cw_clock) - cw_from, 1, 1) + " " + s)
endfunction

function CW_Order takes nothing returns nothing
    local integer i = 1
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    loop
        exitwhen i > 6
        if cw_unit[i] == GetTriggerUnit() then
            set cw_seen[i] = cw_seen[i] + " " + s
        endif
        set i = i + 1
    endloop
endfunction

// The orders each Ghoul got since the last row, and the group's size.
function CW_Report takes string s returns nothing
    local integer i = 1
    set s = s + ": size " + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD))
    loop
        exitwhen i > 6
        set s = s + " |" + cw_seen[i]
        set cw_seen[i] = ""
        set i = i + 1
    endloop
    call CW_Row(s)
endfunction

function CW_Tell takes integer command returns nothing
    call CommandAI(Player(1), command, 0)
endfunction

// Half seconds since the scene began.
function CW_Step takes nothing returns nothing
    local integer t = cw_step
    local integer i = 1
    set cw_step = cw_step + 1
    if t == 0 then
        set cw_scene = cw_scene + 1
        set cw_from = TimerGetElapsed(cw_clock)
        if cw_scene > 2 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-wood.txt")
            return
        endif
        loop
            exitwhen i > 6
            set cw_seen[i] = ""
            set cw_unit[i] = CreateUnit(Player(1), 'ugho', GetStartLocationX(GetPlayerStartLocation(Player(1))) - 700.0 + 64.0 * i, GetStartLocationY(GetPlayerStartLocation(Player(1))) + 300.0, 270.0)
            call SetUnitMoveSpeed(cw_unit[i], 100.0)
            set i = i + 1
        endloop
    elseif t == 30 then
        call CW_Clear(Player(1))
        call CW_Tell(3)
    elseif t == 32 then
        set cw_step = 0
    elseif cw_scene == 1 then
        if t == 2 then
            call CW_Report("made")
            call CW_Tell(1)
        elseif t == 6 then
            call CW_Report("InitAssault, AddAssault of three")
            call CW_Tell(2)
        elseif t == 10 then
            call CW_Report("a wood pass")
            call CW_Tell(3)
        elseif t == 14 then
            call CW_Report("InitAssault")
            call CW_Tell(2)
        elseif t == 18 then
            call CW_Report("a wood pass")
            call CW_Tell(4)
        elseif t == 22 then
            call CW_Report("InitAssault, AddAssault of one")
            call CW_Tell(2)
        elseif t == 26 then
            call CW_Report("a wood pass")
        endif
    elseif t == 2 then
        call CW_Report("made")
        call CW_Tell(2)
    elseif t == 6 then
        call CW_Report("a wood pass")
        call CW_Tell(1)
    elseif t == 10 then
        call CW_Report("InitAssault, AddAssault of three")
        call CW_Tell(2)
    elseif t == 14 then
        call CW_Report("a wood pass")
    endif
endfunction

function CW_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.5, true, function CW_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set cw_clock = CreateTimer()
    call TimerStart(cw_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call CW_Clear(Player(0))
    call CW_Clear(Player(1))
    call CW_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', GetStartLocationX(GetPlayerStartLocation(Player(1))), GetStartLocationY(GetPlayerStartLocation(Player(1))), 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function CW_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-wood.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CW_First)
endfunction
