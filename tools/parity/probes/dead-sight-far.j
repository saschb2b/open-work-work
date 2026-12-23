// PROBE (#3185): how far a dead unit's owner still sees round it, and for how long. A lone unit of player 0 by day dies at
// 2 s. Rows: the unit, then for some moments after its death the farthest of the points 100, 200 ... 2000 west and east of
// it that player 0 sees, one after the other from the near end.
// Run: tools/oww.py parity dead-sight-far --ensure --timeout 200 --stock MAP (flat ground at start 0)
//
// globals
//     timer dsf_clock = null
//     unit dsf_u = null
//     string dsf_row = ""
//     string dsf_last = ""
//     integer dsf_at = 0
//     boolean dsf_dead = false
//     real dsf_cut = 0.0
//     real dsf_x = 0.0
//     real dsf_y = 0.0
// endglobals

function DSF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function DSF_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function DSF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("dead-sight-far.txt")
endfunction

function DSF_Far takes real way returns integer
    local integer i = 1
    loop
        exitwhen i > 20
        if not IsVisibleToPlayer(dsf_x + way * 100.0 * i, dsf_y, Player(0)) then
            return i - 1
        endif
        set i = i + 1
    endloop
    return 20
endfunction

function DSF_Look takes nothing returns nothing
    local string now
    if dsf_u == null then
        return
    endif
    set now = I2S(DSF_Far(-1.0)) + "-" + I2S(DSF_Far(1.0))
    if now != dsf_last then
        set dsf_last = now
        set dsf_row = dsf_row + " | " + now + " " + R2SW(TimerGetElapsed(dsf_clock) - dsf_cut, 1, 1)
    endif
endfunction

function DSF_Cut takes nothing returns nothing
    set dsf_cut = TimerGetElapsed(dsf_clock)
    set dsf_row = dsf_row + " | dies"
    call KillUnit(dsf_u)
endfunction

function DSF_Next takes nothing returns nothing
    local integer id = 'hfoo'
    local integer who = 0
    if dsf_at > 0 then
        call Preload(dsf_row)
        call RemoveUnit(dsf_u)
        set dsf_u = null
    endif
    set dsf_at = dsf_at + 1
    if dsf_at > 9 then
        call PauseTimer(GetExpiredTimer())
        call DSF_End()
        return
    endif
    set dsf_last = ""
    set dsf_cut = TimerGetElapsed(dsf_clock)
    if dsf_at <= 3 then
        set dsf_row = "PROBE Footman"
    elseif dsf_at == 4 then
        set id = 'Ofar'
        set dsf_row = "PROBE Far Seer"
    elseif dsf_at == 5 then
        set id = 'hhou'
        set dsf_row = "PROBE Farm"
    elseif dsf_at == 6 then
        set id = 'hgyr'
        set dsf_row = "PROBE Flying Machine"
    elseif dsf_at == 7 then
        set id = 'hhou'
        set dsf_row = "PROBE Farm again"
    elseif dsf_at == 8 then
        set id = 'hpea'
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
        set dsf_row = "PROBE Peasant by night"
    else
        set who = 1
        set dsf_row = "PROBE Footman of an enemy"
    endif
    set dsf_u = CreateUnit(Player(who), id, dsf_x, dsf_y, 0.0)
    call TimerStart(CreateTimer(), 2.0, false, function DSF_Cut)
endfunction

function DSF_Run takes nothing returns nothing
    set dsf_clock = CreateTimer()
    set dsf_x = GetStartLocationX(0) - 600.0
    set dsf_y = GetStartLocationY(0) - 700.0
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(dsf_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function DSF_Look)
    call TimerStart(CreateTimer(), 8.0, true, function DSF_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function DSF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function DSF_Run)
endfunction
