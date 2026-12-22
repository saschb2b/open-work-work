// Whether a harvest pass takes Ghouls out of the attack captain's group while that is out (#2139): a pass for more than
// are free with three of six Ghouls on their way to a goal, in a fight there and on the run home from it. On the way to
// the captain's home they are taken (ai-captain-wood.j).
// Run with: python3 tools/oww.py parity ai-captain-pass --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-pass.ai=tools/parity/probes/ai-captain-pass.ai
// globals
//     integer cp_scene = 0
//     integer cp_step = 0
//     unit array cp_unit
//     unit cp_foe = null
//     string array cp_seen
//     timer cp_clock = null
//     real cp_from = 0.0
//     real cp_x = 0.0
//     real cp_y = 0.0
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

function CP_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(cp_scene) + " " + R2SW(TimerGetElapsed(cp_clock) - cp_from, 1, 1) + " " + s)
endfunction

function CP_Order takes nothing returns nothing
    local integer i = 1
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    loop
        exitwhen i > 6
        if cp_unit[i] == GetTriggerUnit() then
            set cp_seen[i] = cp_seen[i] + " " + s
        endif
        set i = i + 1
    endloop
endfunction

// The orders each Ghoul got since the last row, what it is on now, where the newest stands, and the group's size.
function CP_Report takes string s returns nothing
    local integer i = 1
    set s = s + ": size " + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD))
    loop
        exitwhen i > 6
        set s = s + " |" + cp_seen[i] + " = " + OrderId2String(GetUnitCurrentOrder(cp_unit[i]))
        set cp_seen[i] = ""
        set i = i + 1
    endloop
    call CP_Row(s + " | the sixth at " + I2S(R2I(GetUnitX(cp_unit[6]) - cp_x)) + "," + I2S(R2I(GetUnitY(cp_unit[6]) - cp_y)))
endfunction

function CP_Tell takes integer command returns nothing
    call CommandAI(Player(1), command, 0)
endfunction

// Half seconds since the scene began.
function CP_Step takes nothing returns nothing
    local integer t = cp_step
    local integer i = 1
    set cp_step = cp_step + 1
    if t == 0 then
        set cp_scene = cp_scene + 1
        set cp_from = TimerGetElapsed(cp_clock)
        if cp_scene > 3 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-pass.txt")
            return
        endif
        loop
            exitwhen i > 6
            set cp_seen[i] = ""
            set cp_unit[i] = CreateUnit(Player(1), 'ugho', cp_x - 1100.0 + 64.0 * i, cp_y + 300.0, 270.0)
            set i = i + 1
        endloop
        set cp_foe = null
        if cp_scene > 1 then
            set cp_foe = CreateUnit(Player(0), 'hhou', cp_x - 1900.0, cp_y + 420.0, 270.0)
            if cp_scene == 2 then
                call SetUnitInvulnerable(cp_foe, false)
            endif
        endif
    elseif t == 2 then
        call CP_Report("made")
        call CP_Tell(1)
    elseif t == 6 then
        call CP_Report("InitAssault, AddAssault of three")
        call CP_Tell(5)
    elseif t == 11 and cp_scene == 1 then
        call CP_Report("CaptainAttack")
        call CP_Tell(2)
    elseif t == 15 and cp_scene == 1 then
        call CP_Report("a wood pass")
    elseif t == 16 and cp_scene > 1 then
        call CP_Report("CaptainAttack at a Farm")
        if cp_scene == 2 then
            call CP_Tell(2)
        else
            call KillUnit(cp_foe)
        endif
    elseif t == 18 and cp_scene == 3 then
        call CP_Report("the Farm dies")
        call CP_Tell(2)
    elseif t == 21 and cp_scene > 1 then
        call CP_Report("a wood pass")
    elseif t == 22 then
        call CP_Clear(Player(1))
        call CP_Clear(Player(0))
        call CP_Tell(3)
    elseif t == 26 then
        set cp_step = 0
    endif
endfunction

function CP_First takes nothing returns nothing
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
    call CP_Clear(Player(0))
    call CP_Clear(Player(1))
    call CP_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call CreateUnit(Player(1), 'htow', cp_x, cp_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function CP_Order)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-pass.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CP_First)
endfunction
