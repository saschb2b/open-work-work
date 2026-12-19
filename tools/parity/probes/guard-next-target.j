// #3014: what an idle unit does when its target dies while another enemy is in range. Lost Temple's centre creeps are
// removed first. Four rounds of three Footmen of Player 0, 1000 apart at y -100, each with two paused enemy Footmen.
// Rounds 1 and 2: the first stands 350 north from 2 s, the second 250 east of that from 3 s, and the script kills the
// first at 4.5, 4.6 and 4.7 s (round 1) or 4.8, 4.9 and 5.0 s (round 2), in the middle of the fight.
// Rounds 3 and 4: both come at 2 s, the first 480 north, and it is killed on the way, once the Footman has walked 130.
// The script kills the second 2.5 s after the first.
// "PROBE at <round> <ms after the kill> <n> <y> <x>" every 0.05 s until 1 s after the first kill, and 2 and 3 s after
// the second.
// globals
//     unit array gn_unit
//     unit array gn_foe
//     real array gn_x
//     integer array gn_after
//     integer gn_ms = 0
//     integer gn_round = 1
// endglobals

function Gn_Make takes nothing returns nothing
    local integer n = 1
    loop
        exitwhen n > 3
        if gn_unit[n] != null then
            call RemoveUnit(gn_unit[n])
            call RemoveUnit(gn_foe[n])
            call RemoveUnit(gn_foe[n + 3])
        endif
        set gn_x[n] = -2250.0 + 1000.0 * I2R(n)
        set gn_unit[n] = CreateUnit(Player(0), 'hfoo', gn_x[n], -100.0, 90.0)
        set gn_after[n] = -1
        set n = n + 1
    endloop
    set gn_ms = 0
endfunction

function Gn_Foe takes integer n, integer slot, real x, real y returns nothing
    set gn_foe[slot] = CreateUnit(Player(1), 'hfoo', gn_x[n] + x, y, 270.0)
    call PauseUnit(gn_foe[slot], true)
endfunction

function Gn_Due takes integer n returns boolean
    if gn_round <= 2 then
        return gn_ms == 4100 + 300 * gn_round + 100 * n
    endif
    return gn_ms > 2000 and GetUnitY(gn_unit[n]) > 30.0
endfunction

function Gn_Step takes integer n returns nothing
    if gn_ms == 2000 then
        if gn_round <= 2 then
            call Gn_Foe(n, n, 0.0, 250.0)
        else
            call Gn_Foe(n, n, 0.0, 380.0)
            call Gn_Foe(n, n + 3, 250.0, 380.0)
        endif
    elseif gn_ms == 3000 and gn_round <= 2 then
        call Gn_Foe(n, n + 3, 250.0, 250.0)
    endif
    if gn_after[n] >= 0 then
        set gn_after[n] = gn_after[n] + 50
    elseif Gn_Due(n) then
        set gn_after[n] = 0
        call KillUnit(gn_foe[n])
    endif
    if gn_after[n] == 2500 then
        call KillUnit(gn_foe[n + 3])
    endif
    if (gn_after[n] >= 0 and gn_after[n] <= 1000) or gn_after[n] == 2500 or gn_after[n] == 4500 or gn_after[n] == 5500 then
        call Preload("PROBE at " + I2S(gn_round) + " " + I2S(gn_after[n]) + " " + I2S(n) + " " + I2S(R2I(GetUnitY(gn_unit[n]) + 100.0)) + " " + I2S(R2I(GetUnitX(gn_unit[n]) - gn_x[n])))
    endif
endfunction

function Gn_Tick takes nothing returns nothing
    local integer n = 1
    set gn_ms = gn_ms + 50
    loop
        exitwhen n > 3
        call Gn_Step(n)
        set n = n + 1
    endloop
    if gn_ms == 11000 then
        set gn_round = gn_round + 1
        if gn_round == 5 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("guard-next-target.txt")
            call PauseTimer(GetExpiredTimer())
        else
            call Gn_Make()
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    call Gn_Make()
    call TimerStart(CreateTimer(), 0.05, true, function Gn_Tick)
endfunction
