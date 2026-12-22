// PROBE (issue #3280): whether a backswing that is already running follows a change of the attacker's rate in 1.29.2, as
// its cooldown does (running-cooldown.j). A Mountain King (damage point 0.35 s, backswing 0.65 s) hits a paused Footman.
// After the hit of the second swing the Footman is put 500 away, so the hero walks once his backswing is over. Every
// line has t, the thousandths of a second since that second swing began, then
//   a the swing begins, h it hits, x the hero's agility changes, f the Footman is put away, w the hero's first step
// Cases: "control" stays at agility 20 and "fast" at 120. "up" goes from 20 to 120 at 0.3 s, "down" from 120 to 20 at
// 0.15 s, both after the hit.
// Run: tools/oww.py parity running-backswing --ensure --timeout 300
//
// globals
//     integer rbs_case = -1
//     integer rbs_swings = 0
//     unit rbs_a = null
//     unit rbs_foe = null
//     real rbs_x = 0.0
//     real rbs_y = 0.0
//     timer rbs_clock = null
//     timer rbs_wait = null
//     timer rbs_change = null
//     timer rbs_away = null
//     timer rbs_look = null
//     trigger rbs_hit = null
//     boolean rbs_quiet = true
// endglobals

function Rbs_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(rbs_clock) * 1000.0 + 0.5)) + " " + s)
endfunction

function Rbs_Title takes integer i returns string
    return SubString("control fast    up      down    ", i * 8, i * 8 + 8)
endfunction

// The hero stands still until his backswing is over.
function Rbs_Look takes nothing returns nothing
    if GetUnitX(rbs_a) != rbs_x or GetUnitY(rbs_a) != rbs_y then
        call PauseTimer(rbs_look)
        call Rbs_Log("w")
    endif
endfunction

function Rbs_Away takes nothing returns nothing
    call SetUnitPosition(rbs_foe, rbs_x + 500.0, rbs_y)
    call Rbs_Log("f")
    set rbs_x = GetUnitX(rbs_a)
    set rbs_y = GetUnitY(rbs_a)
    call TimerStart(rbs_look, 0.01, true, function Rbs_Look)
endfunction

function Rbs_Change takes nothing returns nothing
    if rbs_case == 2 then
        call SetHeroAgi(rbs_a, 120, true)
    elseif rbs_case == 3 then
        call SetHeroAgi(rbs_a, 20, true)
    endif
    call Rbs_Log("x agi " + I2S(GetHeroAgi(rbs_a, true)))
endfunction

function Rbs_Attacked takes nothing returns nothing
    if rbs_quiet or GetTriggerUnit() != rbs_foe or GetAttacker() != rbs_a then
        return
    endif
    call SetWidgetLife(rbs_foe, 420.0)
    set rbs_swings = rbs_swings + 1
    if rbs_swings != 2 then
        return
    endif
    call TimerStart(rbs_clock, 1000.0, false, null)
    if rbs_case == 1 or rbs_case == 3 then
        call TimerStart(rbs_change, 0.15, false, function Rbs_Change)
        call TimerStart(rbs_away, 0.2, false, function Rbs_Away)
    else
        call TimerStart(rbs_change, 0.3, false, function Rbs_Change)
        call TimerStart(rbs_away, 0.35, false, function Rbs_Away)
    endif
    call Rbs_Log("a")
endfunction

function Rbs_Hit takes nothing returns nothing
    if not rbs_quiet and rbs_swings == 2 then
        call Rbs_Log("h")
    endif
endfunction

function Rbs_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Rbs_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rbs_RemoveOne)
    call DestroyGroup(g)
    set g = null
    if rbs_hit != null then
        call DestroyTrigger(rbs_hit)
        set rbs_hit = null
    endif
endfunction

function Rbs_Fight takes nothing returns nothing
    set rbs_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', rbs_x + 110.0, rbs_y, 180.0)
    call PauseUnit(rbs_foe, true)
    set rbs_hit = CreateTrigger()
    call TriggerRegisterUnitEvent(rbs_hit, rbs_foe, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(rbs_hit, function Rbs_Hit)
    set rbs_swings = 0
    set rbs_quiet = false
    call IssueTargetOrder(rbs_a, "attack", rbs_foe)
endfunction

function Rbs_Next takes nothing returns nothing
    if rbs_case >= 0 and rbs_quiet then
        call Rbs_Fight()
        call TimerStart(rbs_wait, 8.0, false, function Rbs_Next)
        return
    endif
    set rbs_quiet = true
    call PauseTimer(rbs_change)
    call PauseTimer(rbs_away)
    call PauseTimer(rbs_look)
    call Rbs_Clear()
    set rbs_case = rbs_case + 1
    if rbs_case > 3 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("runningbackswing.txt")
        return
    endif
    call Preload("PROBE case " + I2S(rbs_case) + " " + Rbs_Title(rbs_case))
    set rbs_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set rbs_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    set rbs_a = CreateUnit(Player(0), 'Hmkg', rbs_x, rbs_y, 0.0)
    if rbs_case == 1 or rbs_case == 3 then
        call SetHeroAgi(rbs_a, 120, true)
    else
        call SetHeroAgi(rbs_a, 20, true)
    endif
    call TimerStart(rbs_wait, 3.0, false, function Rbs_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set rbs_clock = CreateTimer()
    set rbs_wait = CreateTimer()
    set rbs_change = CreateTimer()
    set rbs_away = CreateTimer()
    set rbs_look = CreateTimer()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Rbs_Attacked)
    call Rbs_Next()
    set t = null
endfunction
