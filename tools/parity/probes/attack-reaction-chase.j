//===========================================================================
// PROBE (issue #1511): does an Attack order out of range start its chase at once? 12 Footmen each face a paused
// Neutral Passive Peasant 400 east. Footman i is ordered to attack it at 0.505 (i + 1) s (0.005 s steps through the
// 0.03 s update); a 0.01 s timer writes "PROBE <t since order> <i> <x>" for 0.5 s after each order (x is offset; its
// first change is the start), to chasestart.txt at 8 s. Pack it as it is into a flat map maptool -newmap made; the
// results are in docs/games/warcraft-3/attack-reaction-delay.md.
//===========================================================================
globals
    unit array atk
    unit array tgt
    timer clock = null
    integer n = 0
    integer cur = -1
    real t0 = 0.
endglobals

function Sample takes nothing returns nothing
    if cur >= 0 and TimerGetElapsed(clock) - t0 < 0.5 then
        call Preload("PROBE " + R2S(TimerGetElapsed(clock) - t0) + " " + I2S(cur) + " " + R2S(GetUnitX(atk[cur]) + 1500. - 400. * cur))
    endif
endfunction

function Go takes nothing returns nothing
    set cur = cur + 1
    set t0 = TimerGetElapsed(clock)
    call IssueTargetOrder(atk[cur], "attack", tgt[cur])
    call Sample()
    if cur >= n - 1 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("chasestart.txt")
endfunction

function main takes nothing returns nothing
    local integer i = 0
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i > 11
        set atk[i] = CreateUnit(Player(0), 'hfoo', -1500. + 400. * ModuloInteger(i, 4) - 1500. * 0., 1200. - 900. * (i / 4), 0)
        set tgt[i] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hpea', GetUnitX(atk[i]) + 400., GetUnitY(atk[i]), 180)
        call PauseUnit(tgt[i], true)
        set i = i + 1
    endloop
    set n = 12
    call TimerStart(CreateTimer(), 0.01, true, function Sample)
    call TimerStart(CreateTimer(), 0.505, true, function Go)
    call TimerStart(CreateTimer(), 8.0, false, function Done)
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
