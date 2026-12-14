//===========================================================================
// PROBE (issue #1511): when does an attacker swing after an Attack order, by the turn it needs? 42 attackers, three
// rounds of Footmen at 0, 30, 60, 90, 120, 150, 180 and -90 degrees and Forest Trolls at 0, 45, 90, 135, 180 and -90,
// stand facing east, each with a paused Neutral Passive Peasant 80 away at that angle (nothing attacks one
// unordered). Attacker k is ordered at 0.305 (k + 1) s, which steps the order moment through the 0.03 s update in
// 0.005 s steps. Its first swing (EVENT_PLAYER_UNIT_ATTACKED) writes "PROBE <t since order> swing <k> <facing>",
// to swingturn.txt at 15 s. Pack it as it is into a flat map maptool -newmap made; the results are in
// docs/games/warcraft-3/attack-reaction-delay.md.
//===========================================================================
globals
    unit array atk
    unit array tgt
    real array ang
    real array t0
    boolean array done
    timer clock = null
    integer cur = 0
    integer n = 0
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Swing takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetAttacker() == atk[i] and i <= cur and not done[i] then // i == cur: a swing in its order call
            set done[i] = true
            call Log(R2S(TimerGetElapsed(clock) - t0[i]) + " swing " + I2S(i) + " " + R2S(GetUnitFacing(atk[i])))
        endif
        set i = i + 1
    endloop
endfunction

function Go takes nothing returns nothing
    set t0[cur] = TimerGetElapsed(clock)
    call IssueTargetOrder(atk[cur], "attack", tgt[cur])
    set cur = cur + 1
    if cur >= n then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("swingturn.txt")
endfunction

function Add takes integer id, real a returns nothing
    set atk[n] = CreateUnit(Player(0), id, -1500. + 420. * ModuloInteger(n, 8), 1500. - 420. * (n / 8), 0)
    set ang[n] = a
    set tgt[n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hpea', GetUnitX(atk[n]) + 80.0 * Cos(a * bj_DEGTORAD), GetUnitY(atk[n]) + 80.0 * Sin(a * bj_DEGTORAD), 0)
    call PauseUnit(tgt[n], true)
    set n = n + 1
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer r = 0
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen r > 2
        call Add('hfoo', 0.)
        call Add('hfoo', 30.)
        call Add('hfoo', 60.)
        call Add('hfoo', 90.)
        call Add('hfoo', 120.)
        call Add('hfoo', 150.)
        call Add('hfoo', 180.)
        call Add('hfoo', -90.)
        call Add('nftr', 0.)
        call Add('nftr', 45.)
        call Add('nftr', 90.)
        call Add('nftr', 135.)
        call Add('nftr', 180.)
        call Add('nftr', -90.)
        set r = r + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Swing)
    call TimerStart(CreateTimer(), 1.0, false, null)
    call TimerStart(CreateTimer(), 0.305, true, function Go)
    call TimerStart(CreateTimer(), 15.0, false, function Done)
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
