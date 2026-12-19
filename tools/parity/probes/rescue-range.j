// PROBE (#3175): how near, how soon and whom a rescuable unit is rescued by in 1.29.2, after rescue-events.j showed that it
// is. The map's own units go first. Twelve spots 1800 apart. Units are put in place with SetUnitX and SetUnitY, which no
// obstacle moves.
//   range   spot by spot, a search for the largest gap between centres that still rescues
//   mark    the unit is marked i * 0.07 s into the phase, its rescuer stands there already: when the event comes
//   come    the units are marked at once, the rescuer is put there i * 0.17 s later: when the event comes
//   who     which rescuers, owners and marks raise it, with every event in three seconds
// Run: tools/oww.py parity rescue-range --ensure --timeout 200
//
// globals
//     timer rra_clock = null
//     timer rra_step = null
//     unit array rra_u
//     unit array rra_r
//     unit array rra_s
//     real array rra_lo
//     real array rra_hi
//     real array rra_at
//     boolean array rra_hit
//     string array rra_name
//     integer rra_phase = -1
//     integer rra_round = 0
//     integer rra_next = 0
//     boolean rra_again = false
//     real rra_x = 0.0
//     real rra_y = 0.0
// endglobals

function Rra_SpotX takes integer i returns real
    return rra_x + I2R(i - (i / 4) * 4) * 1800.0
endfunction

function Rra_SpotY takes integer i returns real
    return rra_y + I2R(i / 4) * 1800.0
endfunction

function Rra_Make takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, x, y, 270.0)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    return u
endfunction

function Rra_Safe takes player p, integer id, integer i returns unit
    local unit u = Rra_Make(p, id, Rra_SpotX(i), Rra_SpotY(i))
    call SetUnitInvulnerable(u, true)
    return u
endfunction

// ---- range
function Rra_Type takes integer i returns integer
    if i == 4 then
        return 'hhou'
    elseif i == 7 then
        return 'opeo'
    elseif i == 9 then
        return 'uabo'
    endif
    return 'ogru'
endfunction

function Rra_Rescuer takes integer i returns integer
    if i == 3 then
        return 'uabo'
    elseif i == 6 then
        return 'hpea'
    endif
    return 'hfoo'
endfunction

function Rra_Place takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        set rra_hit[i] = false
        set rra_u[i] = Rra_Safe(Player(11), Rra_Type(i), i)
        set rra_at[i] = (rra_lo[i] + rra_hi[i]) * 0.5
        set rra_r[i] = Rra_Make(Player(0), Rra_Rescuer(i), GetUnitX(rra_u[i]) + rra_at[i], GetUnitY(rra_u[i]))
        call PauseUnit(rra_r[i], true)
        set rra_name[i] = "400"
        if i == 2 then
            call SetUnitRescueRange(rra_u[i], 400.0)
            set rra_name[i] = "400 before"
        endif
        call SetUnitRescuable(rra_u[i], Player(0), true)
        if i == 0 then
            set rra_name[i] = "default"
        elseif i == 5 then
            call SetUnitRescueRange(rra_u[i], 100.0)
            set rra_name[i] = "100"
        elseif i == 8 then
            call SetUnitRescueRange(rra_u[i], 700.0)
            set rra_name[i] = "700"
        elseif i == 10 then
            call SetUnitRescueRange(rra_u[i], 0.0)
            set rra_name[i] = "0"
        elseif i != 2 then
            call SetUnitRescueRange(rra_u[i], 400.0)
        endif
        if i == 11 then
            call SetUnitRescuable(rra_u[i], Player(0), true)
            set rra_name[i] = "400 marked again"
        endif
        set i = i + 1
    endloop
endfunction

function Rra_Clear takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        call RemoveUnit(rra_u[i])
        call RemoveUnit(rra_r[i])
        call RemoveUnit(rra_s[i])
        set rra_u[i] = null
        set rra_r[i] = null
        set rra_s[i] = null
        set i = i + 1
    endloop
endfunction

function Rra_Read takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        if rra_hit[i] then
            set rra_lo[i] = rra_at[i]
        else
            set rra_hi[i] = rra_at[i]
        endif
        if rra_round == 10 then
            call Preload("PROBE range " + UnitId2String(Rra_Type(i)) + " set=" + rra_name[i] + " by " + UnitId2String(Rra_Rescuer(i)) + " in=" + R2SW(rra_lo[i], 1, 1) + " out=" + R2SW(rra_hi[i], 1, 1))
        endif
        set i = i + 1
    endloop
endfunction

// ---- mark and come
function Rra_MarkOne takes nothing returns nothing
    local integer i = rra_next
    set rra_next = i + 1
    if i < 12 then
        set rra_at[i] = TimerGetElapsed(rra_clock)
        call SetUnitRescuable(rra_u[i], Player(0), true)
    endif
endfunction

function Rra_ComeOne takes nothing returns nothing
    local integer i = rra_next
    set rra_next = i + 1
    if i < 12 then
        set rra_at[i] = TimerGetElapsed(rra_clock)
        set rra_r[i] = Rra_Make(Player(0), 'hfoo', GetUnitX(rra_u[i]) + 90.0, GetUnitY(rra_u[i]))
    endif
endfunction

function Rra_Waiting takes boolean come returns nothing
    local integer i = 0
    set rra_next = 0
    loop
        exitwhen i > 11
        set rra_u[i] = Rra_Safe(Player(11), 'ogru', i)
        if come then
            call SetUnitRescuable(rra_u[i], Player(0), true)
            call TimerStart(CreateTimer(), I2R(i + 1) * 0.17, false, function Rra_ComeOne)
        else
            set rra_r[i] = Rra_Make(Player(0), 'hfoo', GetUnitX(rra_u[i]) + 90.0, GetUnitY(rra_u[i]))
            call TimerStart(CreateTimer(), I2R(i + 1) * 0.07, false, function Rra_MarkOne)
        endif
        set i = i + 1
    endloop
endfunction

// ---- who: two rounds of twelve.
function Rra_WhoA takes integer i returns nothing
    local player p = Player(0)
    local integer id = 'hfoo'
    local real gap = 90.0
    if i == 5 then
        set rra_u[i] = Rra_Safe(Player(0), 'ogru', i)
    elseif i == 11 then
        set rra_u[i] = Rra_Safe(Player(10), 'ogru', i)
    elseif i == 10 then
        set rra_u[i] = Rra_Safe(Player(9), 'ogru', i)
    else
        set rra_u[i] = Rra_Safe(Player(11), 'ogru', i)
    endif
    if i < 2 then
        set p = Player(1)
    elseif i == 3 then
        set gap = 300.0
    elseif i == 4 then
        set id = 'hpea'
    elseif i == 6 then
        set id = 'ohwd'
    elseif i == 7 then
        set id = 'ocat'
    endif
    set rra_r[i] = Rra_Make(p, id, GetUnitX(rra_u[i]) + gap, GetUnitY(rra_u[i]))
    set rra_name[i] = "plain"
    if i == 0 then
        set rra_name[i] = "p1 marked p1"
    elseif i == 1 then
        set rra_name[i] = "p1 marked both"
    elseif i == 2 then
        set rra_name[i] = "p0 and p1, marked both"
        set rra_s[i] = Rra_Make(Player(1), 'hfoo', GetUnitX(rra_u[i]) - 90.0, GetUnitY(rra_u[i]))
    elseif i == 3 then
        set rra_name[i] = "Footman at 300, then Peasant at 90"
        set rra_s[i] = Rra_Make(Player(0), 'hpea', GetUnitX(rra_u[i]) - 90.0, GetUnitY(rra_u[i]))
    elseif i == 4 then
        set rra_name[i] = "Peasant at 90, then Footman at 300"
        set rra_s[i] = Rra_Make(Player(0), 'hfoo', GetUnitX(rra_u[i]) - 300.0, GetUnitY(rra_u[i]))
    elseif i == 5 then
        set rra_name[i] = "the player's own"
    elseif i == 6 then
        set rra_name[i] = "ward"
    elseif i == 7 then
        set rra_name[i] = "catapult"
    elseif i == 8 then
        set rra_name[i] = "locust"
        call UnitAddAbility(rra_r[i], 'Aloc')
    elseif i == 9 then
        set rra_name[i] = "dead rescuer"
        call KillUnit(rra_r[i])
    elseif i == 10 then
        set rra_name[i] = "alliance p9 to p0"
        call SetPlayerAlliance(Player(9), Player(0), ALLIANCE_RESCUABLE, true)
        return
    elseif i == 11 then
        set rra_name[i] = "controller p10"
        return
    endif
    if i != 0 then
        call SetUnitRescuable(rra_u[i], Player(0), true)
    endif
    if i < 3 then
        call SetUnitRescuable(rra_u[i], Player(1), true)
    endif
    set p = null
endfunction

function Rra_Level takes string at, unit u returns nothing
    call Preload("PROBE level " + at + " " + I2S(GetUnitAbilityLevel(u, 'Arsc')))
endfunction

function Rra_WhoB takes integer i returns nothing
    local player p = Player(11)
    if i == 0 then
        set p = Player(10)
        set rra_name[i] = "controller and alliance p10 to p0"
        call SetPlayerAlliance(Player(10), Player(0), ALLIANCE_RESCUABLE, true)
    elseif i == 1 then
        set p = Player(8)
        set rra_name[i] = "alliance p0 to p8"
        call SetPlayerAlliance(Player(0), Player(8), ALLIANCE_RESCUABLE, true)
    endif
    set rra_u[i] = Rra_Make(p, 'ogru', Rra_SpotX(i), Rra_SpotY(i))
    if i != 2 then
        call SetUnitInvulnerable(rra_u[i], true)
    endif
    set rra_r[i] = Rra_Make(Player(0), 'hfoo', GetUnitX(rra_u[i]) + 90.0, GetUnitY(rra_u[i]))
    if i < 2 then
        return
    endif
    if i == 7 then
        call Rra_Level("before", rra_u[i])
    endif
    if i != 9 then
        call SetUnitRescuable(rra_u[i], Player(0), true)
    endif
    if i == 2 then
        set rra_name[i] = "dead unit"
        call KillUnit(rra_u[i])
    elseif i == 3 then
        set rra_name[i] = "asleep"
        call UnitAddSleepPerm(rra_u[i], true)
    elseif i == 4 then
        set rra_name[i] = "given to p2"
        call SetUnitOwner(rra_u[i], Player(2), true)
    elseif i == 5 then
        set rra_name[i] = "marked again in the event"
    elseif i == 6 then
        set rra_name[i] = "marked twice"
        call SetUnitRescuable(rra_u[i], Player(0), true)
    elseif i == 7 then
        set rra_name[i] = "level"
        call Rra_Level("marked", rra_u[i])
    elseif i == 8 then
        set rra_name[i] = "marked, unmarked for p1"
        call SetUnitRescuable(rra_u[i], Player(1), false)
    elseif i == 9 then
        set rra_name[i] = "range alone"
        call SetUnitRescueRange(rra_u[i], 600.0)
        call Rra_Level("range alone", rra_u[i])
    elseif i == 10 then
        set rra_name[i] = "marked again 1 s later"
    elseif i == 11 then
        set rra_name[i] = "given to p0"
        call SetUnitOwner(rra_u[i], Player(0), true)
    endif
    set p = null
endfunction

function Rra_Again takes nothing returns nothing
    call SetUnitRescuable(rra_u[10], Player(0), true)
endfunction

function Rra_Slot takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i > 11
        if rra_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Rra_Rescued takes nothing returns nothing
    local integer i = Rra_Slot(GetTriggerUnit())
    local string at = R2SW(TimerGetElapsed(rra_clock), 1, 2)
    if i < 0 then
        return
    endif
    set rra_hit[i] = true
    if rra_phase == 1 then
        call Preload("PROBE mark " + R2SW(rra_at[i], 1, 2) + " event " + at)
    elseif rra_phase == 2 then
        call Preload("PROBE come " + R2SW(rra_at[i], 1, 2) + " event " + at)
    elseif rra_phase > 2 then
        call Preload("PROBE who " + rra_name[i] + ": by " + UnitId2String(GetUnitTypeId(GetRescuer())) + "/p" + I2S(GetPlayerId(GetOwningPlayer(GetRescuer()))) + " trigger player " + I2S(GetPlayerId(GetTriggerPlayer())) + " at " + at)
        if rra_phase == 4 and i == 5 and not rra_again then
            set rra_again = true
            call SetUnitRescuable(GetTriggerUnit(), Player(0), true)
        elseif rra_phase == 4 and i == 7 then
            call Rra_Level("event", GetTriggerUnit())
        elseif rra_phase == 4 and i == 10 then
            call TimerStart(CreateTimer(), 1.0, false, function Rra_Again)
        endif
    endif
endfunction

function Rra_None takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        if not rra_hit[i] then
            call Preload("PROBE who " + rra_name[i] + ": nobody")
        endif
        set rra_hit[i] = false
        set i = i + 1
    endloop
    if rra_phase == 4 then
        call Rra_Level("end", rra_u[7])
    endif
endfunction

function Rra_Next takes nothing returns nothing
    local integer i = 0
    if rra_phase == 0 then
        call Rra_Read()
    elseif rra_phase > 2 then
        call Rra_None()
    endif
    call Rra_Clear()
    set rra_round = rra_round + 1
    if rra_phase != 0 or rra_round > 10 then
        set rra_phase = rra_phase + 1
        set rra_round = 0
    endif
    loop
        exitwhen i > 11
        if rra_phase == 0 and rra_round == 0 then
            set rra_lo[i] = 0.0
            set rra_hi[i] = 850.0
        endif
        set rra_hit[i] = false
        if rra_phase == 3 then
            call Rra_WhoA(i)
        elseif rra_phase == 4 then
            call Rra_WhoB(i)
        endif
        set i = i + 1
    endloop
    call TimerStart(rra_clock, 1000.0, false, null)
    if rra_phase == 0 then
        call Rra_Place()
        call TimerStart(rra_step, 1.5, false, null)
    elseif rra_phase < 3 then
        call Rra_Waiting(rra_phase == 2)
        call TimerStart(rra_step, 4.0, false, null)
    elseif rra_phase < 5 then
        call TimerStart(rra_step, 4.0, false, null)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("rescuerange.txt")
    endif
endfunction

function Rra_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Rra_Quiet takes player p, player q returns nothing
    call SetPlayerAlliance(p, q, ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(q, p, ALLIANCE_PASSIVE, true)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set rra_clock = CreateTimer()
    set rra_step = CreateTimer()
    set rra_x = GetRectMinX(bj_mapInitialPlayableArea) + 1200.0
    set rra_y = GetRectMinY(bj_mapInitialPlayableArea) + 1200.0
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rra_RemoveOne)
    call DestroyGroup(g)
    call SetPlayerController(Player(10), MAP_CONTROL_RESCUABLE)
    call Rra_Quiet(Player(0), Player(1))
    loop
        exitwhen i > 11
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_RESCUED, null)
        if i > 1 then
            call Rra_Quiet(Player(0), Player(i))
            call Rra_Quiet(Player(1), Player(i))
        endif
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Rra_Rescued)
    call Preload("PROBE controllers " + I2S(GetHandleId(GetPlayerController(Player(0)))) + " " + I2S(GetHandleId(GetPlayerController(Player(1)))) + " " + I2S(GetHandleId(GetPlayerController(Player(10)))) + " " + I2S(GetHandleId(GetPlayerController(Player(11)))))
    set t = CreateTrigger()
    call TriggerRegisterTimerExpireEvent(t, rra_step)
    call TriggerAddAction(t, function Rra_Next)
    call Rra_Next()
    set t = null
    set g = null
endfunction
