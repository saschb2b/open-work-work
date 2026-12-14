// Moon Well (Replenish Mana and Life, autocast) in 1.29.2: whom it restores, how fast, and what it costs the well.
// A Player 0 Moon Well at full mana with, 200 away, a Footman at 100 life, an Archer at 50 life, a Priest at 1 life
// and 0 mana and a Druid of the Claw at full life and 0 mana; a Footman at 100 life 700 away (out of range?). Every
// 0.5 s for 20 s: the well's mana and each unit's life and mana; by day, then the well's own mana regeneration
// at night from 0 for 20 s. Lines: w <t> well=<mana> <unit>=<life>/<mana> ...
// Splice into (4)LostTemple.w3m and run on both engines.
// globals
//     unit cmw_well = null
//     unit array cmw_u
//     string array cmw_n
//     timer cmw_clock = null
//     integer cmw_tick = 0
// endglobals

function CMW_Log takes nothing returns nothing
    local integer i = 0
    local string s = "PROBE w " + R2S(TimerGetElapsed(cmw_clock)) + " well=" + R2S(GetUnitState(cmw_well, UNIT_STATE_MANA))
    loop
        exitwhen i > 4
        set s = s + " " + cmw_n[i] + "=" + R2S(GetUnitState(cmw_u[i], UNIT_STATE_LIFE)) + "/" + R2S(GetUnitState(cmw_u[i], UNIT_STATE_MANA))
        set i = i + 1
    endloop
    call Preload(s)
    set cmw_tick = cmw_tick + 1
    if cmw_tick == 41 then
        call SetTimeOfDay(0.0)
        call SetUnitState(cmw_well, UNIT_STATE_MANA, 0.0)
        set i = 0
        loop
            exitwhen i > 4
            call RemoveUnit(cmw_u[i])
            set i = i + 1
        endloop
    elseif cmw_tick == 82 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("moon-well.txt")
    endif
endfunction

function CMW_Add takes integer i, integer id, string name, real x, real y, real life, real mana returns nothing
    set cmw_u[i] = CreateUnit(Player(0), id, x, y, 90.0)
    set cmw_n[i] = name
    call SetUnitState(cmw_u[i], UNIT_STATE_LIFE, life)
    if mana >= 0.0 then
        call SetUnitState(cmw_u[i], UNIT_STATE_MANA, mana)
    endif
endfunction

function CMW_Go takes nothing returns nothing
    call CMW_Add(0, 'hfoo', "footman", -2800.0, -3000.0, 100.0, -1.0)
    call CMW_Add(1, 'earc', "archer", -2900.0, -3150.0, 50.0, -1.0)
    call CMW_Add(2, 'hmpr', "priest", -3100.0, -3150.0, 1.0, 0.0)
    call CMW_Add(3, 'edoc', "druid", -3200.0, -3000.0, 10000.0, 0.0)
    call CMW_Add(4, 'hfoo', "farfoot", -2300.0, -3000.0, 100.0, -1.0)
    call TimerStart(cmw_clock, 0.5, true, function CMW_Log)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    set cmw_clock = CreateTimer()
    set cmw_well = CreateUnit(Player(0), 'emow', -3000.0, -2850.0, 270.0)
    call TimerStart(CreateTimer(), 1.0, false, function CMW_Go)
endfunction
