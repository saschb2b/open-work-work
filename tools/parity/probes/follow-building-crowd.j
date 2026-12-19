// #3009: twelve Footmen sent to an own building 500 east of them, four rounds: a GroupTargetOrder `smart` and `move` at a
// Farm, then IssueTargetOrder `move` to each at a Farm and at a Barracks. How long those that find no room beside it keep
// their order, and how far off they stand: "PROBE order <round> <group's answer or accepted orders>" and every 0.5 s for
// 8 s "PROBE t=<ms> <round> over=<orders that read 0> near=<least distance> far=<greatest distance>".
// globals
//     unit array fc_unit
//     unit fc_goal = null
//     integer fc_ms = 0
//     integer fc_round = 0
// endglobals

function Fc_Begin takes nothing returns nothing
    local group g = CreateGroup()
    local integer n = 0
    local integer id = 'hhou'
    local integer taken = 0
    if fc_round == 3 then
        set id = 'hbar'
    endif
    if fc_goal != null then
        call RemoveUnit(fc_goal)
    endif
    set fc_goal = CreateUnit(Player(0), id, -2496.0, -2880.0, 270.0)
    loop
        exitwhen n == 12
        if fc_unit[n] != null then
            call RemoveUnit(fc_unit[n])
        endif
        set fc_unit[n] = CreateUnit(Player(0), 'hfoo', -3096.0 + 70.0 * I2R(n - (n / 3) * 3), -2985.0 + 70.0 * I2R(n / 3), 0.0)
        call GroupAddUnit(g, fc_unit[n])
        set n = n + 1
    endloop
    if fc_round == 0 and GroupTargetOrder(g, "smart", fc_goal) then
        set taken = 1
    elseif fc_round == 1 and GroupTargetOrder(g, "move", fc_goal) then
        set taken = 1
    elseif fc_round > 1 then
        set n = 0
        loop
            exitwhen n == 12
            if IssueTargetOrder(fc_unit[n], "move", fc_goal) then
                set taken = taken + 1
            endif
            set n = n + 1
        endloop
    endif
    call Preload("PROBE order " + I2S(fc_round) + " " + I2S(taken))
    call DestroyGroup(g)
    set fc_ms = 0
endfunction

function Fc_Tick takes nothing returns nothing
    local integer n = 0
    local integer over = 0
    local real near = 99999.0
    local real far = 0.0
    local real dx
    local real dy
    local real away
    set fc_ms = fc_ms + 500
    loop
        exitwhen n == 12
        set dx = GetUnitX(fc_unit[n]) - GetUnitX(fc_goal)
        set dy = GetUnitY(fc_unit[n]) - GetUnitY(fc_goal)
        set away = SquareRoot(dx * dx + dy * dy)
        if away < near then
            set near = away
        endif
        if away > far then
            set far = away
        endif
        if GetUnitCurrentOrder(fc_unit[n]) == 0 then
            set over = over + 1
        endif
        set n = n + 1
    endloop
    call Preload("PROBE t=" + I2S(fc_ms) + " " + I2S(fc_round) + " over=" + I2S(over) + " near=" + I2S(R2I(near)) + " far=" + I2S(R2I(far)))
    if fc_ms >= 8000 then
        set fc_round = fc_round + 1
        if fc_round == 4 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("follow-building-crowd.txt")
            call PauseTimer(GetExpiredTimer())
        else
            call Fc_Begin()
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Fc_Begin()
    call TimerStart(CreateTimer(), 0.5, true, function Fc_Tick)
endfunction
