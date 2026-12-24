// Whom a unit takes on by itself, and when it turns to another (#1834, #2313; docs/games/warcraft-3/target-choice.md). One
// seeker per room, with two enemies: a the nearer one, b the farther one, sometimes v, whom one of them fights. Rows: the
// ones it took in their order ("ba": first b, then a), and in the "time" rows the hundredths of a second since the units were
// made.
// p, v a player's seeker, m its Mortar Team, k, f a creep's (a computer's: target-choice-computer.j), s a second enemy that
// comes 1.3 s later or a hit, f a flyer.
// What the two are: hold holds its position, paused is paused, hurt has 50 life, friend fights a unit of the seeker's player,
// me fights the seeker, other fights an enemy of the seeker, struck is paused and under attack.
// Run: tools/oww.py parity target-choice --ensure --timeout 300 --stock MAP (a flat map of 64 tiles)
//
// globals
//     timer tgt_clock = null
//     trigger tgt_took = null
//     unit array tgt_s
//     unit array tgt_a
//     unit array tgt_b
//     unit array tgt_v
//     unit array tgt_air
//     string array tgt_name
//     string array tgt_who
//     string array tgt_when
//     integer array tgt_late
//     real array tgt_lx
//     real array tgt_ly
//     string array tgt_how
//     integer tgt_n = 0
//     integer tgt_round = 0
//     real tgt_x = 0.0
//     real tgt_y = 0.0
// endglobals

function TGT_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function TGT_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function TGT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("target-choice.txt")
endfunction

function TGT_Took takes nothing returns nothing
    local integer i = 0
    local string w = "?"
    loop
        exitwhen i >= tgt_n
        if GetTriggerUnit() == tgt_s[i] then
            if GetEventTargetUnit() == tgt_a[i] then
                set w = "a"
            elseif GetEventTargetUnit() == tgt_b[i] then
                set w = "b"
            elseif GetEventTargetUnit() == tgt_v[i] then
                set w = "v"
            endif
            set tgt_who[i] = tgt_who[i] + w
            set tgt_when[i] = tgt_when[i] + " " + w + I2S(R2I(TimerGetElapsed(tgt_clock) * 100.0 + 0.5))
        endif
        set i = i + 1
    endloop
endfunction

function TGT_Open takes string name returns nothing
    set tgt_name[tgt_n] = name
    set tgt_who[tgt_n] = ""
    set tgt_when[tgt_n] = ""
    set tgt_late[tgt_n] = 0
    set tgt_a[tgt_n] = null
    set tgt_b[tgt_n] = null
    set tgt_v[tgt_n] = null
    set tgt_air[tgt_n] = null
    set tgt_x = -2400.0 + 1600.0 * ModuloInteger(tgt_n, 4)
    set tgt_y = -2400.0 + 1600.0 * (tgt_n / 4)
endfunction

function TGT_Put takes player p, integer id, real dx, real dy, string how returns unit
    local unit u = CreateUnit(p, id, tgt_x + dx, tgt_y + dy, 180.0)
    if not IsUnitType(u, UNIT_TYPE_STRUCTURE) then
        call SetUnitX(u, tgt_x + dx)
        call SetUnitY(u, tgt_y + dy)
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

function TGT_Fight takes unit u, player p, integer id, real dx, real dy returns nothing
    set tgt_v[tgt_n] = TGT_Put(p, id, dx, dy, "paused")
    call IssueTargetOrder(u, "attack", tgt_v[tgt_n])
endfunction

function TGT_A takes player p, integer id, real dx, string how returns nothing
    set tgt_a[tgt_n] = TGT_Put(p, id, dx, 60.0, how)
endfunction

function TGT_Bb takes player p, integer id, real dx, string how returns nothing
    set tgt_b[tgt_n] = TGT_Put(p, id, dx, -60.0, how)
endfunction

function TGT_Late takes integer id, real dx, real dy, string how returns nothing
    set tgt_late[tgt_n] = id
    set tgt_lx[tgt_n] = dx
    set tgt_ly[tgt_n] = dy
    set tgt_how[tgt_n] = how
endfunction

function TGT_Seek takes player p, integer id returns nothing
    set tgt_s[tgt_n] = CreateUnit(p, id, tgt_x, tgt_y, 0.0)
    call TriggerRegisterUnitEvent(tgt_took, tgt_s[tgt_n], EVENT_UNIT_ACQUIRED_TARGET)
    set tgt_n = tgt_n + 1
endfunction

function TGT_First takes nothing returns nothing
    local player me = Player(0)
    local player foe = Player(1)
    local player wild = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call TGT_Open("p1-hold-friend")
    call TGT_A(foe, 'hfoo', 250.0, "hold")
    call TGT_Bb(foe, 'hfoo', 400.0, "")
    call TGT_Fight(tgt_b[tgt_n], me, 'hfoo', 470.0, -60.0)
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p2-friend-me")
    call TGT_A(foe, 'hfoo', 250.0, "")
    call TGT_Fight(tgt_a[tgt_n], me, 'hfoo', 320.0, 60.0)
    call TGT_Bb(foe, 'hfoo', 450.0, "")
    call TGT_Seek(me, 'hfoo')
    call IssueTargetOrder(tgt_b[tgt_n - 1], "attack", tgt_s[tgt_n - 1])
    call TGT_Open("p3-other-hold")
    call TGT_A(foe, 'hfoo', 250.0, "")
    call TGT_Fight(tgt_a[tgt_n], wild, 'hfoo', 320.0, 60.0)
    call TGT_Bb(foe, 'hfoo', 400.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p4-worker-hold")
    call TGT_A(foe, 'hpea', 250.0, "")
    call TGT_Bb(foe, 'hfoo', 400.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p5-paused-hold")
    call TGT_A(foe, 'hfoo', 250.0, "paused")
    call TGT_Bb(foe, 'hfoo', 400.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p6-hold-hero")
    call TGT_A(foe, 'hfoo', 250.0, "hold")
    call TGT_Bb(foe, 'Hpal', 400.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p7-air-hold")
    call TGT_A(foe, 'hgry', 250.0, "hold")
    call TGT_Bb(foe, 'hfoo', 400.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p8-farm-paused")
    call TGT_A(foe, 'hhou', 250.0, "")
    call TGT_Bb(foe, 'hfoo', 450.0, "paused")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p9-tower-paused")
    call TGT_A(foe, 'hgtw', 300.0, "")
    call TGT_Bb(foe, 'hfoo', 450.0, "paused")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p10-tower-hold")
    call TGT_A(foe, 'hgtw', 300.0, "")
    call TGT_Bb(foe, 'hfoo', 450.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p11-ward-paused")
    call TGT_A(foe, 'ohwd', 200.0, "")
    call TGT_Bb(foe, 'hfoo', 400.0, "paused")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p12-farm-ward")
    call TGT_A(foe, 'hhou', 250.0, "")
    call TGT_Bb(foe, 'ohwd', 400.0, "")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p13-reached-me")
    call TGT_A(foe, 'hfoo', 90.0, "hold")
    call TGT_Bb(foe, 'hfoo', 350.0, "")
    call TGT_Seek(me, 'hfoo')
    call IssueTargetOrder(tgt_b[tgt_n - 1], "attack", tgt_s[tgt_n - 1])
    call TGT_Open("p14-reached-paused-hold")
    call TGT_A(foe, 'hfoo', 90.0, "paused")
    call TGT_Bb(foe, 'hfoo', 300.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p15-hold-hurt")
    call TGT_A(foe, 'hfoo', 250.0, "hold")
    call TGT_Bb(foe, 'hfoo', 400.0, "hurt")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("p16-idle-creep-range-200")
    call TGT_A(wild, 'hfoo', 300.0, "")
    call SetUnitAcquireRange(tgt_a[tgt_n], 200.0)
    call TGT_Seek(me, 'hfoo')
endfunction

function TGT_Second takes nothing returns nothing
    local player me = Player(0)
    local player foe = Player(1)
    local player wild = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call TGT_Open("p17-idle-creep-range-260")
    call TGT_A(wild, 'hfoo', 300.0, "")
    call SetUnitAcquireRange(tgt_a[tgt_n], 260.0)
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("m1-one-friend-none")
    call TGT_A(foe, 'hfoo', 400.0, "hold")
    call TGT_Put(me, 'hfoo', 460.0, 90.0, "paused")
    call TGT_Bb(foe, 'hfoo', 800.0, "hold")
    call TGT_Seek(me, 'hmtm')
    call SetUnitAcquireRange(tgt_s[tgt_n - 1], 900.0)
    call TGT_Open("m2-three-friends")
    call TGT_A(foe, 'hfoo', 400.0, "hold")
    call TGT_Put(me, 'hfoo', 460.0, 90.0, "paused")
    call TGT_Put(me, 'hfoo', 350.0, 100.0, "paused")
    call TGT_Put(me, 'hfoo', 420.0, -10.0, "paused")
    call TGT_Seek(me, 'hmtm')
    call SetUnitAcquireRange(tgt_s[tgt_n - 1], 700.0)
    call TGT_Open("m3-one-friend-two-foes")
    call TGT_A(foe, 'hfoo', 400.0, "hold")
    call TGT_Put(me, 'hfoo', 460.0, 90.0, "paused")
    call TGT_Bb(foe, 'hfoo', 800.0, "hold")
    call TGT_Put(me, 'hfoo', 850.0, -20.0, "paused")
    call TGT_Put(foe, 'hfoo', 850.0, -100.0, "paused")
    call TGT_Seek(me, 'hmtm')
    call SetUnitAcquireRange(tgt_s[tgt_n - 1], 900.0)
    call TGT_Open("k1-low-hold-hurt")
    call TGT_A(me, 'hfoo', 250.0, "hold")
    call TGT_Bb(me, 'hfoo', 400.0, "hurt")
    call TGT_Seek(wild, 'ngno')
    call TGT_Open("k2-high-hold-hurt")
    call TGT_A(me, 'hfoo', 250.0, "hold")
    call TGT_Bb(me, 'hfoo', 400.0, "hurt")
    call TGT_Seek(wild, 'nogl')
    call TGT_Open("k3-low-other-hold")
    call TGT_A(me, 'hfoo', 250.0, "")
    call TGT_Fight(tgt_a[tgt_n], foe, 'hfoo', 320.0, 60.0)
    call TGT_Bb(me, 'hfoo', 400.0, "hold")
    call TGT_Seek(wild, 'ngno')
    call TGT_Open("k4-air-hold")
    call TGT_A(me, 'hgry', 250.0, "hold")
    call TGT_Bb(me, 'hfoo', 450.0, "hold")
    call TGT_Seek(wild, 'nftb')
endfunction

function TGT_Fourth takes nothing returns nothing
    local player me = Player(0)
    local player foe = Player(1)
    local player wild = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call TGT_Open("v1-struck-by-friend-hold")
    call TGT_A(foe, 'hfoo', 250.0, "paused")
    call IssueTargetOrder(TGT_Put(me, 'hfoo', 320.0, 60.0, ""), "attack", tgt_a[tgt_n])
    call TGT_Bb(foe, 'hfoo', 400.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("v2-chased-by-friend-hold")
    call TGT_A(foe, 'hfoo', 250.0, "paused")
    call IssueTargetOrder(TGT_Put(me, 'hfoo', 750.0, 60.0, ""), "attack", tgt_a[tgt_n])
    call TGT_Bb(foe, 'hfoo', 400.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("v3-damaged-hold")
    call TGT_A(foe, 'hfoo', 250.0, "paused")
    call TGT_Bb(foe, 'hfoo', 400.0, "hold")
    call UnitDamageTarget(TGT_Put(me, 'hfoo', 1100.0, 0.0, "paused"), tgt_a[tgt_n], 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("v4-alone-struck")
    call TGT_Bb(foe, 'hfoo', 250.0, "")
    call TGT_Fight(tgt_b[tgt_n], wild, 'hfoo', 320.0, -60.0)
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("f1-air-idle-hold")
    call TGT_A(me, 'nzep', 250.0, "")
    call TGT_Bb(me, 'hfoo', 450.0, "hold")
    call TGT_Seek(wild, 'nftb')
    call TGT_Open("f2-air-walks-hold")
    call TGT_A(me, 'nzep', 250.0, "")
    set tgt_air[tgt_n] = tgt_a[tgt_n]
    call TGT_Bb(me, 'hfoo', 450.0, "hold")
    call TGT_Seek(wild, 'nftb')
    call TGT_Open("f3-air-walks")
    call TGT_A(me, 'nzep', 250.0, "")
    set tgt_air[tgt_n] = tgt_a[tgt_n]
    call TGT_Seek(wild, 'nftb')
    call TGT_Open("f4-air-walks-creep-hit")
    call TGT_A(me, 'nzep', 250.0, "")
    set tgt_air[tgt_n] = tgt_a[tgt_n]
    call TGT_Seek(wild, 'nftb')
    call TGT_Open("f5-air-walks-player")
    call TGT_A(foe, 'nzep', 250.0, "")
    set tgt_air[tgt_n] = tgt_a[tgt_n]
    call TGT_Seek(me, 'hrif')
    call TGT_Open("f6-air-shoots-hold")
    call TGT_A(me, 'hgry', 300.0, "")
    call TGT_Bb(me, 'hfoo', 400.0, "hold")
    call TGT_Seek(wild, 'nftb')
    call IssueTargetOrder(tgt_a[tgt_n - 1], "attack", tgt_s[tgt_n - 1])
endfunction

function TGT_Fly takes nothing returns nothing
    local integer i = 0
    local real y
    loop
        exitwhen i >= tgt_n
        if tgt_air[i] != null then
            set y = -2400.0 + 1600.0 * (i / 4)
            if GetUnitY(tgt_air[i]) > y then
                call IssuePointOrder(tgt_air[i], "move", GetUnitX(tgt_air[i]), y - 200.0)
            else
                call IssuePointOrder(tgt_air[i], "move", GetUnitX(tgt_air[i]), y + 200.0)
            endif
            if tgt_name[i] == "f4-air-walks-creep-hit" and TimerGetElapsed(tgt_clock) > 1.5 and TimerGetElapsed(tgt_clock) < 2.1 then
                call UnitDamageTarget(tgt_s[0], tgt_s[i], 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
            endif
        endif
        set i = i + 1
    endloop
endfunction

function TGT_Third takes nothing returns nothing
    local player me = Player(0)
    local player foe = Player(1)
    local player wild = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call TGT_Open("k5-farm-paused")
    call TGT_A(me, 'hhou', 250.0, "")
    call TGT_Bb(me, 'hfoo', 420.0, "paused")
    call TGT_Seek(wild, 'ngno')
    call TGT_Open("s1-paused-then-hold")
    call TGT_A(foe, 'hfoo', 90.0, "paused")
    call TGT_Late('hfoo', 0.0, -220.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("s2-paused-then-hold-far")
    call TGT_A(foe, 'hfoo', 90.0, "paused")
    call TGT_Late('hfoo', 0.0, -350.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("s3-hold-then-hit")
    call TGT_A(foe, 'hfoo', 90.0, "hold")
    call TGT_Late('hrif', 0.0, -400.0, "me")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("s4-paused-then-hit")
    call TGT_A(foe, 'hfoo', 90.0, "paused")
    call TGT_Late('hrif', 0.0, -400.0, "me")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("s5-ordered-then-hold")
    call TGT_A(foe, 'hfoo', 90.0, "paused")
    call TGT_Late('hfoo', 0.0, -220.0, "hold")
    call TGT_Seek(me, 'hfoo')
    call IssueTargetOrder(tgt_s[tgt_n - 1], "attack", tgt_a[tgt_n - 1])
    call TGT_Open("s6-creep-farm-then-paused")
    call TGT_A(me, 'hhou', 128.0, "")
    call TGT_Late('hfoo', 0.0, -220.0, "paused")
    call TGT_Seek(wild, 'ngno')
    call TGT_Open("s7-tower-paused-then-hold")
    call TGT_A(foe, 'hfoo', 300.0, "paused")
    call TGT_Late('hfoo', 0.0, -400.0, "hold")
    call TGT_Seek(me, 'hgtw')
    call TGT_Open("s8-hold-then-as-good")
    call TGT_A(foe, 'hfoo', 90.0, "hold")
    call TGT_Late('hfoo', 0.0, -80.0, "me")
    call TGT_Seek(me, 'hfoo')
    call TGT_Open("s9-ordered-then-hit")
    call TGT_A(foe, 'hfoo', 90.0, "paused")
    call TGT_Late('hrif', 0.0, -400.0, "me")
    call TGT_Seek(me, 'hfoo')
    call IssueTargetOrder(tgt_s[tgt_n - 1], "attack", tgt_a[tgt_n - 1])
    call TGT_Open("s11-creep-hold-then-hit")
    call TGT_A(me, 'hfoo', 90.0, "hold")
    call TGT_Late('hrif', 0.0, -400.0, "me")
    call TGT_Seek(wild, 'ngno')
    call TGT_Open("s12-chase-then-nearer")
    call TGT_A(foe, 'hfoo', 480.0, "paused")
    call TGT_Late('hfoo', 200.0, -120.0, "paused")
    call TGT_Seek(me, 'hfoo')
endfunction

function TGT_Come takes nothing returns nothing
    local integer i = 0
    local player p
    loop
        exitwhen i >= tgt_n
        if tgt_late[i] != 0 then
            set tgt_x = -2400.0 + 1600.0 * ModuloInteger(i, 4)
            set tgt_y = -2400.0 + 1600.0 * (i / 4)
            set p = Player(0)
            if GetOwningPlayer(tgt_s[i]) == p then
                set p = Player(1)
            endif
            set tgt_b[i] = TGT_Put(p, tgt_late[i], tgt_lx[i], tgt_ly[i], tgt_how[i])
            if tgt_how[i] == "me" then
                call IssueTargetOrder(tgt_b[i], "attack", tgt_s[i])
            endif
        endif
        set i = i + 1
    endloop
    call DestroyTimer(GetExpiredTimer())
endfunction

function TGT_Next takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i >= tgt_n
        if tgt_who[i] == "" then
            set tgt_who[i] = "none"
        endif
        call Preload("PROBE " + tgt_name[i] + " " + tgt_who[i])
        call Preload("PROBE time " + tgt_name[i] + tgt_when[i])
        set i = i + 1
    endloop
    set tgt_n = 0
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function TGT_Clear)
    call DestroyGroup(g)
    set tgt_round = tgt_round + 1
    if tgt_round > 4 then
        call TGT_End()
        return
    endif
    call TimerStart(tgt_clock, 1000.0, false, null)
    if tgt_round == 1 then
        call TGT_First()
    elseif tgt_round == 2 then
        call TGT_Second()
    elseif tgt_round == 3 then
        call TGT_Third()
    else
        call TGT_Fourth()
        call TGT_Fly()
        call TimerStart(CreateTimer(), 0.5, true, function TGT_Fly)
    endif
    call TimerStart(CreateTimer(), 1.3, false, function TGT_Come)
    call TimerStart(CreateTimer(), 5.0, false, function TGT_Next)
endfunction

function TGT_Run takes nothing returns nothing
    set tgt_clock = CreateTimer()
    set tgt_took = CreateTrigger()
    call TriggerAddAction(tgt_took, function TGT_Took)
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call Preload("PROBE sides ally=" + TGT_B(GetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE)) + " computer=" + TGT_B(GetPlayerController(Player(1)) == MAP_CONTROL_COMPUTER) + " easy=" + TGT_B(GetGameDifficulty() == MAP_DIFFICULTY_EASY) + " normal=" + TGT_B(GetGameDifficulty() == MAP_DIFFICULTY_NORMAL))
    call TGT_Next()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function TGT_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function TGT_Run)
endfunction
