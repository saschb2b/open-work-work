// Whom a computer's unit takes on by itself (#1834; docs/games/warcraft-3/target-choice.md): target-choice.j's rooms for a
// player that a computer has from the start of the game and that runs an idle melee script (target-choice-computer.ai). One
// seeker per room, with two enemies: a the nearer one, b the farther one, sometimes v, whom one of them fights. Rows as there.
// hold holds its position, hurt has 50 life, friend fights a unit of the seeker's player, other fights an enemy of the seeker.
// Run: tools/oww.py parity target-choice-computer --ensure --timeout 300 --stock MAP
// --import Scripts/target-choice-computer.ai=tools/parity/probes/target-choice-computer.ai
// (a flat map of 64 tiles whose Player 1 is a computer)
//
// globals
//     timer tgc_clock = null
//     trigger tgc_took = null
//     unit array tgc_s
//     unit array tgc_a
//     unit array tgc_b
//     unit array tgc_v
//     unit array tgc_air
//     string array tgc_name
//     string array tgc_who
//     string array tgc_when
//     integer array tgc_late
//     real array tgc_lx
//     real array tgc_ly
//     string array tgc_how
//     integer tgc_n = 0
//     integer tgc_round = 0
//     real tgc_x = 0.0
//     real tgc_y = 0.0
// endglobals

function TGC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function TGC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function TGC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("target-choice-computer.txt")
endfunction

function TGC_Took takes nothing returns nothing
    local integer i = 0
    local string w = "?"
    loop
        exitwhen i >= tgc_n
        if GetTriggerUnit() == tgc_s[i] then
            if GetEventTargetUnit() == tgc_a[i] then
                set w = "a"
            elseif GetEventTargetUnit() == tgc_b[i] then
                set w = "b"
            elseif GetEventTargetUnit() == tgc_v[i] then
                set w = "v"
            endif
            set tgc_who[i] = tgc_who[i] + w
            set tgc_when[i] = tgc_when[i] + " " + w + I2S(R2I(TimerGetElapsed(tgc_clock) * 100.0 + 0.5))
        endif
        set i = i + 1
    endloop
endfunction

function TGC_Open takes string name returns nothing
    set tgc_name[tgc_n] = name
    set tgc_who[tgc_n] = ""
    set tgc_when[tgc_n] = ""
    set tgc_late[tgc_n] = 0
    set tgc_a[tgc_n] = null
    set tgc_b[tgc_n] = null
    set tgc_v[tgc_n] = null
    set tgc_air[tgc_n] = null
    set tgc_x = -2400.0 + 1600.0 * ModuloInteger(tgc_n, 4)
    set tgc_y = -2400.0 + 1600.0 * (tgc_n / 4)
endfunction

function TGC_Put takes player p, integer id, real dx, real dy, string how returns unit
    local unit u = CreateUnit(p, id, tgc_x + dx, tgc_y + dy, 180.0)
    if not IsUnitType(u, UNIT_TYPE_STRUCTURE) then
        call SetUnitX(u, tgc_x + dx)
        call SetUnitY(u, tgc_y + dy)
    endif
    if how == "paused" then
        call PauseUnit(u, true)
    elseif how == "hurt" then
        call SetUnitState(u, UNIT_STATE_LIFE, 50.0)
        call IssueImmediateOrder(u, "holdposition")
    elseif how == "hold" then
        call IssueImmediateOrder(u, "holdposition")
    endif
    return u
endfunction

function TGC_Fight takes unit u, player p, integer id, real dx, real dy returns nothing
    set tgc_v[tgc_n] = TGC_Put(p, id, dx, dy, "paused")
    call IssueTargetOrder(u, "attack", tgc_v[tgc_n])
endfunction

function TGC_A takes player p, integer id, real dx, string how returns nothing
    set tgc_a[tgc_n] = TGC_Put(p, id, dx, 60.0, how)
endfunction

function TGC_Bb takes player p, integer id, real dx, string how returns nothing
    set tgc_b[tgc_n] = TGC_Put(p, id, dx, -60.0, how)
endfunction

function TGC_Late takes integer id, real dx, real dy, string how returns nothing
    set tgc_late[tgc_n] = id
    set tgc_lx[tgc_n] = dx
    set tgc_ly[tgc_n] = dy
    set tgc_how[tgc_n] = how
endfunction

function TGC_Seek takes player p, integer id returns nothing
    set tgc_s[tgc_n] = CreateUnit(p, id, tgc_x, tgc_y, 0.0)
    call TriggerRegisterUnitEvent(tgc_took, tgc_s[tgc_n], EVENT_UNIT_ACQUIRED_TARGET)
    set tgc_n = tgc_n + 1
endfunction

function TGC_First takes nothing returns nothing
    local player me = Player(0)
    local player foe = Player(1)
    local player wild = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call TGC_Open("c1-hold-hurt")
    call TGC_A(me, 'hfoo', 250.0, "hold")
    call TGC_Bb(me, 'hfoo', 400.0, "hurt")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c2-creep-player")
    call TGC_A(wild, 'hfoo', 250.0, "hold")
    call TGC_Bb(me, 'hfoo', 400.0, "hold")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c3-friend-hero-friend")
    call TGC_A(me, 'hfoo', 250.0, "")
    call TGC_Fight(tgc_a[tgc_n], foe, 'hfoo', 320.0, 60.0)
    call TGC_Bb(me, 'hfoo', 400.0, "")
    call TGC_Fight(tgc_b[tgc_n], foe, 'Hpal', 470.0, -60.0)
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c4-low-creep-high-creep")
    call TGC_A(wild, 'ngno', 250.0, "hold")
    call TGC_Bb(wild, 'nogm', 400.0, "hold")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c5-barracks-farm")
    set tgc_a[tgc_n] = TGC_Put(me, 'hbar', 300.0, 224.0, "")
    set tgc_b[tgc_n] = TGC_Put(me, 'hhou', 480.0, -224.0, "")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c6-hold-hurt-worker")
    call TGC_A(me, 'hfoo', 250.0, "hold")
    call TGC_Bb(me, 'hpea', 400.0, "hurt")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c7-as-fast-slower")
    call TGC_A(me, 'hkni', 250.0, "hold")
    call TGC_Bb(me, 'hfoo', 400.0, "hold")
    call TGC_Seek(foe, 'hkni')
    call TGC_Open("c8-other-hold")
    call TGC_A(me, 'hfoo', 250.0, "")
    call TGC_Fight(tgc_a[tgc_n], wild, 'hfoo', 320.0, 60.0)
    call TGC_Bb(me, 'hfoo', 400.0, "hold")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("s10-computer-hold-then-hit")
    call TGC_A(me, 'hfoo', 90.0, "hold")
    call TGC_Late('hrif', 0.0, -400.0, "me")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c9-hall-farm")
    call TGC_A(me, 'htow', 400.0, "")
    call TGC_Bb(me, 'hhou', 700.0, "")
    call TGC_Seek(foe, 'hfoo')
    call SetUnitAcquireRange(tgc_s[tgc_n - 1], 900.0)
    call TGC_Open("c10-smith-hall")
    call TGC_A(me, 'hbla', 350.0, "")
    call TGC_Bb(me, 'htow', 700.0, "")
    call TGC_Seek(foe, 'hfoo')
    call SetUnitAcquireRange(tgc_s[tgc_n - 1], 700.0)
    call TGC_Open("c11-hold-hero")
    call TGC_A(me, 'hfoo', 250.0, "hold")
    call TGC_Bb(me, 'Hpal', 400.0, "hold")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c12-water-elemental-hold")
    call TGC_A(me, 'hwat', 250.0, "hold")
    call TGC_Bb(me, 'hfoo', 400.0, "hold")
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c13-rifleman-knight")
    call TGC_A(me, 'hrif', 250.0, "hold")
    call TGC_Bb(me, 'hkni', 400.0, "hold")
    call TGC_Seek(foe, 'hrif')
    call SetUnitAcquireRange(tgc_s[tgc_n - 1], 600.0)
    call TGC_Open("c14-siege-at-my-farm")
    call TGC_A(me, 'hfoo', 250.0, "hold")
    call TGC_Bb(me, 'hmtm', 450.0, "")
    set tgc_v[tgc_n] = CreateUnit(foe, 'ogre', tgc_x + 1100.0, tgc_y - 400.0, 270.0)
    call IssueTargetOrder(tgc_b[tgc_n], "attack", tgc_v[tgc_n])
    call TGC_Seek(foe, 'hfoo')
    call TGC_Open("c15-barracks-altar")
    set tgc_a[tgc_n] = TGC_Put(me, 'hbar', 300.0, 224.0, "")
    set tgc_b[tgc_n] = TGC_Put(me, 'halt', 480.0, -224.0, "")
    call TGC_Seek(foe, 'hfoo')
endfunction

function TGC_Come takes nothing returns nothing
    local integer i = 0
    local player p
    loop
        exitwhen i >= tgc_n
        if tgc_late[i] != 0 then
            set tgc_x = -2400.0 + 1600.0 * ModuloInteger(i, 4)
            set tgc_y = -2400.0 + 1600.0 * (i / 4)
            set p = Player(0)
            if GetOwningPlayer(tgc_s[i]) == p then
                set p = Player(1)
            endif
            set tgc_b[i] = TGC_Put(p, tgc_late[i], tgc_lx[i], tgc_ly[i], tgc_how[i])
            if tgc_how[i] == "me" then
                call IssueTargetOrder(tgc_b[i], "attack", tgc_s[i])
            endif
        endif
        set i = i + 1
    endloop
    call DestroyTimer(GetExpiredTimer())
endfunction

function TGC_Next takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i >= tgc_n
        if tgc_who[i] == "" then
            set tgc_who[i] = "none"
        endif
        call Preload("PROBE " + tgc_name[i] + " " + tgc_who[i])
        call Preload("PROBE time " + tgc_name[i] + tgc_when[i])
        set i = i + 1
    endloop
    set tgc_n = 0
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function TGC_Clear)
    call DestroyGroup(g)
    set tgc_round = tgc_round + 1
    if tgc_round > 1 then
        call TGC_End()
        return
    endif
    call TimerStart(tgc_clock, 1000.0, false, null)
    call TGC_First()
    call TimerStart(CreateTimer(), 1.3, false, function TGC_Come)
    call TimerStart(CreateTimer(), 5.0, false, function TGC_Next)
endfunction

function TGC_Run takes nothing returns nothing
    set tgc_clock = CreateTimer()
    set tgc_took = CreateTrigger()
    call TriggerAddAction(tgc_took, function TGC_Took)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call StartMeleeAI(Player(1), "Scripts\\target-choice-computer.ai")
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call Preload("PROBE sides ally=" + TGC_B(GetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE)) + " computer=" + TGC_B(GetPlayerController(Player(1)) == MAP_CONTROL_COMPUTER) + " easy=" + TGC_B(GetGameDifficulty() == MAP_DIFFICULTY_EASY) + " normal=" + TGC_B(GetGameDifficulty() == MAP_DIFFICULTY_NORMAL))
    call TGC_Next()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function TGC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function TGC_Run)
endfunction
