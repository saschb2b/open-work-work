// PROBE (#3185): how long a unit's sight lasts after its death, its removal and its hiding. A lone unit of player 0 and an
// enemy Knight 400 away, by day. Rows: the unit, what happens to it at 2 s, then each change of what player 0 sees: the
// Knight (k) and the ground there (g), in seconds after the cut.
// Run: tools/oww.py parity dead-sight --ensure --timeout 200 --stock MAP (flat ground at start 0)
//
// globals
//     timer dsi_clock = null
//     unit dsi_u = null
//     unit dsi_k = null
//     string dsi_row = ""
//     integer dsi_at = 0
//     boolean dsi_sk = false
//     boolean dsi_sg = false
//     real dsi_cut = 0.0
//     real dsi_x = 0.0
//     real dsi_y = 0.0
// endglobals

function DSI_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function DSI_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function DSI_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("dead-sight.txt")
endfunction

function DSI_Look takes nothing returns nothing
    local boolean k
    local boolean g
    if dsi_k == null then
        return
    endif
    set k = IsUnitVisible(dsi_k, Player(0))
    set g = IsVisibleToPlayer(dsi_x + 400.0, dsi_y, Player(0))
    if k != dsi_sk then
        set dsi_row = dsi_row + " | k " + DSI_B(k) + " " + R2SW(TimerGetElapsed(dsi_clock) - dsi_cut, 1, 2)
        set dsi_sk = k
    endif
    if g != dsi_sg then
        set dsi_row = dsi_row + " | g " + DSI_B(g) + " " + R2SW(TimerGetElapsed(dsi_clock) - dsi_cut, 1, 2)
        set dsi_sg = g
    endif
endfunction

function DSI_Cut takes nothing returns nothing
    set dsi_cut = TimerGetElapsed(dsi_clock)
    set dsi_row = dsi_row + " | cut"
    if dsi_at == 1 or dsi_at == 2 or dsi_at == 3 or dsi_at == 7 then
        call KillUnit(dsi_u)
    elseif dsi_at == 4 then
        call RemoveUnit(dsi_u)
    elseif dsi_at == 5 then
        call ShowUnit(dsi_u, false)
    elseif dsi_at == 6 then
        call SetUnitPosition(dsi_u, dsi_x - 3000.0, dsi_y)
    endif
endfunction

function DSI_Next takes nothing returns nothing
    local integer id = 'hfoo'
    if dsi_at > 0 then
        call Preload(dsi_row)
        call RemoveUnit(dsi_u)
        call RemoveUnit(dsi_k)
        set dsi_k = null
    endif
    set dsi_at = dsi_at + 1
    if dsi_at > 7 then
        call PauseTimer(GetExpiredTimer())
        call DSI_End()
        return
    endif
    set dsi_sk = false
    set dsi_sg = false
    set dsi_cut = TimerGetElapsed(dsi_clock)
    if dsi_at == 1 then
        set dsi_row = "PROBE Footman killed"
    elseif dsi_at == 2 then
        set id = 'Ofar'
        set dsi_row = "PROBE Far Seer killed"
    elseif dsi_at == 3 then
        set id = 'hhou'
        set dsi_row = "PROBE Farm killed"
    elseif dsi_at == 4 then
        set dsi_row = "PROBE Footman removed"
    elseif dsi_at == 5 then
        set dsi_row = "PROBE Footman hidden"
    elseif dsi_at == 6 then
        set dsi_row = "PROBE Footman moved 3000 away"
    else
        set id = 'hgyr'
        set dsi_row = "PROBE Flying Machine killed"
    endif
    set dsi_u = CreateUnit(Player(0), id, dsi_x, dsi_y, 0.0)
    set dsi_k = CreateUnit(Player(1), 'hkni', dsi_x + 400.0, dsi_y, 180.0)
    call UnitRemoveAbility(dsi_k, 'Aatk')
    call UnitRemoveAbility(dsi_u, 'Aatk')
    call TimerStart(CreateTimer(), 2.0, false, function DSI_Cut)
endfunction

function DSI_Run takes nothing returns nothing
    set dsi_clock = CreateTimer()
    set dsi_x = GetStartLocationX(0) - 600.0
    set dsi_y = GetStartLocationY(0) - 700.0
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(dsi_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.03, true, function DSI_Look)
    call TimerStart(CreateTimer(), 14.0, true, function DSI_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function DSI_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function DSI_Run)
endfunction
