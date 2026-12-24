// How long a unit stands before it walks at an enemy it cannot reach yet (#2319, docs/games/warcraft-3/attack-reaction-delay.md).
// One Footman per room, facing east. Player 1 is a computer that runs an idle melee script (target-choice-computer.ai). Rounds:
// look: an enemy who holds his position stands 400 east, the Footman finds him by himself.
// walk: the Footman has an attack-move 1500 east, the enemy stands 1000 east of its start.
// order: an Attack order on an enemy 700 east, given after 0.5 s.
// hit: a Rifleman 400 east shoots him; he sees only 60 far by himself.
// home: as look, for computer Footmen at their player's start.
// Rows: round, player, room, from the acquired event (order: from the order) to the first step in 0.01 s, then how far he is
// 0.5 s after the event. Run: tools/oww.py parity chase-start --ensure --timeout 300 --stock MAP
// --import Scripts/target-choice-computer.ai=tools/parity/probes/target-choice-computer.ai
// (a flat map of 64 tiles whose Player 1 is a computer)
//
// globals
//     timer chs_clock = null
//     trigger chs_took = null
//     unit array chs_s
//     unit array chs_e
//     integer array chs_at
//     integer array chs_go
//     real array chs_x
//     real array chs_d
//     real array chs_fx
//     integer chs_n = 0
//     integer chs_round = 0
//     integer chs_tick = 0
// endglobals

function CHS_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CHS_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function CHS_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("chase-start.txt")
endfunction

function CHS_Took takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= chs_n
        if GetTriggerUnit() == chs_s[i] and chs_at[i] < 0 then
            set chs_at[i] = chs_tick
            set chs_x[i] = GetUnitX(chs_s[i])
        endif
        set i = i + 1
    endloop
endfunction

function CHS_Name takes nothing returns string
    if chs_round == 1 then
        return "look"
    elseif chs_round == 2 then
        return "walk"
    elseif chs_round == 3 then
        return "order"
    elseif chs_round == 4 then
        return "hit"
    endif
    return "home"
endfunction

function CHS_Room takes player p, player q, real x, real y returns nothing
    local real gap = 400.0
    local integer foe = 'hfoo'
    if chs_round == 2 then
        set gap = 1000.0
    elseif chs_round == 3 then
        set gap = 700.0
    elseif chs_round == 4 then
        set foe = 'hrif'
    endif
    set chs_s[chs_n] = CreateUnit(p, 'hfoo', x, y, 0.0)
    set chs_e[chs_n] = CreateUnit(q, foe, x + gap, y, 180.0)
    call IssueImmediateOrder(chs_e[chs_n], "holdposition")
    if chs_round >= 3 and chs_round <= 4 then
        call SetUnitAcquireRange(chs_s[chs_n], 60.0)
    endif
    if chs_round == 4 then
        call SetUnitInvulnerable(chs_e[chs_n], false)
        call IssueTargetOrder(chs_e[chs_n], "attack", chs_s[chs_n])
    elseif chs_round == 2 then
        call IssuePointOrder(chs_s[chs_n], "attack", x + 1500.0, y)
    endif
    call TriggerRegisterUnitEvent(chs_took, chs_s[chs_n], EVENT_UNIT_ACQUIRED_TARGET)
    set chs_at[chs_n] = -1
    set chs_go[chs_n] = -1
    set chs_d[chs_n] = -1.0
    set chs_fx[chs_n] = x
    set chs_n = chs_n + 1
endfunction

function CHS_Rooms takes nothing returns nothing
    local integer i = 0
    local real x = GetPlayerStartLocationX(Player(1))
    local real y = GetPlayerStartLocationY(Player(1))
    if chs_round == 5 then
        call CHS_Room(Player(1), Player(0), x - 200.0, y - 250.0)
        call CHS_Room(Player(1), Player(0), x - 200.0, y)
        call CHS_Room(Player(1), Player(0), x - 200.0, y + 250.0)
        return
    endif
    loop
        exitwhen i >= 14
        if ModuloInteger(i, 2) == 0 then
            call CHS_Room(Player(0), Player(1), -2400.0 + 2600.0 * ModuloInteger(i / 2, 2), -2600.0 + 1300.0 * (i / 4) + 650.0 * ModuloInteger(i, 2))
        else
            call CHS_Room(Player(1), Player(0), -2400.0 + 2600.0 * ModuloInteger(i / 2, 2), -2600.0 + 1300.0 * (i / 4) + 650.0 * ModuloInteger(i, 2))
        endif
        set i = i + 1
    endloop
endfunction

function CHS_Report takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= chs_n
        call Preload("PROBE " + CHS_Name() + " p" + I2S(GetPlayerId(GetOwningPlayer(chs_s[i]))) + " " + I2S(i) + " took=" + I2S(chs_at[i]) + " step=" + I2S(chs_go[i]) + " far=" + I2S(R2I(chs_d[i] + 0.5)))
        set i = i + 1
    endloop
endfunction

function CHS_Tick takes nothing returns nothing
    local integer i = 0
    local group g
    set chs_tick = chs_tick + 1
    if chs_round == 3 and chs_tick == 50 then
        loop
            exitwhen i >= chs_n
            call IssueTargetOrder(chs_s[i], "attack", chs_e[i])
            set chs_at[i] = chs_tick
            set chs_x[i] = GetUnitX(chs_s[i])
            set i = i + 1
        endloop
        set i = 0
    endif
    loop
        exitwhen i >= chs_n
        if chs_at[i] >= 0 then
            if chs_go[i] < 0 and RAbsBJ(GetUnitX(chs_s[i]) - chs_x[i]) > 1.0 then
                set chs_go[i] = chs_tick - chs_at[i]
            endif
            if chs_tick == chs_at[i] + 50 then
                set chs_d[i] = RAbsBJ(GetUnitX(chs_s[i]) - chs_x[i])
            endif
        endif
        set i = i + 1
    endloop
    if chs_tick < 500 then
        return
    endif
    if chs_round > 0 then
        call CHS_Report()
    endif
    set g = CreateGroup()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CHS_Clear)
    call DestroyGroup(g)
    set chs_n = 0
    set chs_tick = 0
    set chs_round = chs_round + 1
    if chs_round > 5 then
        call PauseTimer(chs_clock)
        call CHS_End()
        return
    endif
    call CHS_Rooms()
endfunction

function CHS_Run takes nothing returns nothing
    set chs_clock = CreateTimer()
    set chs_took = CreateTrigger()
    call TriggerAddAction(chs_took, function CHS_Took)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call StartMeleeAI(Player(1), "Scripts\\target-choice-computer.ai")
    set chs_tick = 400
    call TimerStart(chs_clock, 0.01, true, function CHS_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CHS_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CHS_Run)
endfunction
