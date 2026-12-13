//===========================================================================
// PROBE (issue #811): how 1.29.2 runs periodic timers shorter than its game step. Over 2 s of game time it counts a
// 0.02 s periodic timer's expiries and how many of them saw the same TimerGetElapsed of a long reference timer as
// the expiry before (several expiries in one step), and a 0.0 s periodic timer's, which stops itself at 100000 so a
// timer that expires without end inside one step cannot hang the game. Result timer-subframe.txt, lines "PR ...".
// docs/games/warcraft-3/jass-timers.md#periods-shorter-than-a-frame has the commands.
//===========================================================================
globals
    timer ref = null
    integer c20 = 0
    integer same20 = 0
    real last20 = -1.0
    integer c0 = 0
    real cap0 = -1.0
    integer steps0 = 0
    real last0 = -1.0
endglobals

function T20 takes nothing returns nothing
    local real e = TimerGetElapsed(ref)
    set c20 = c20 + 1
    if e == last20 then
        set same20 = same20 + 1
    endif
    set last20 = e
endfunction

function T0 takes nothing returns nothing
    local real e = TimerGetElapsed(ref)
    set c0 = c0 + 1
    if e != last0 then
        set steps0 = steps0 + 1
    endif
    set last0 = e
    if c0 >= 100000 then
        set cap0 = e
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Report takes nothing returns nothing
    call Preload("PR c20=" + I2S(c20) + " same20=" + I2S(same20) + " c0=" + I2S(c0) + " steps0=" + I2S(steps0) + " cap0=" + R2S(cap0) + " t=" + R2S(TimerGetElapsed(ref)))
    call PreloadGenEnd("timer-subframe.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set ref = CreateTimer()
    call TimerStart(ref, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function T20)
    call TimerStart(CreateTimer(), 0.0, true, function T0)
    call TimerStart(CreateTimer(), 2.0, false, function Report)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
