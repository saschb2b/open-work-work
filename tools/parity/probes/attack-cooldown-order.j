//===========================================================================
// PROBE (issue #1558): when does an Attack order given during the weapon cooldown swing? 8 Footmen (cooldown 1.35 s)
// face a paused Neutral Passive Peasant 80 east, already facing it. Footman i is ordered to attack at 1 s, told to
// stop at each swing, and ordered again 0.15 + 0.2 i s after it (0.15 to 1.55 s: inside the cooldown, at its end and
// after it). Line: "PROBE <absolute t> swing <i> <t since its previous swing> <t since the order>", to
// cooldownorder.txt at 24.5 s. Pack it as it is into a flat map maptool -newmap made; with a war3mapMisc.txt holding
// ReactionDelay=0 the draw is gone. The results are in docs/games/warcraft-3/attack-reaction-delay.md.
//===========================================================================
globals
    unit array atk
    unit array tgt
    real array t0
    real array last
    timer array again
    timer clock = null
    integer n = 0
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Order takes integer i returns nothing
    set t0[i] = TimerGetElapsed(clock)
    call IssueTargetOrder(atk[i], "attack", tgt[i])
endfunction

function Again takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetExpiredTimer() == again[i] then
            call Order(i)
        endif
        set i = i + 1
    endloop
endfunction

function Swing takes nothing returns nothing
    local integer i = 0
    local real t = TimerGetElapsed(clock)
    loop
        exitwhen i >= n
        if GetAttacker() == atk[i] then
            call Log(R2S(t) + " swing " + I2S(i) + " " + R2S(t - last[i]) + " " + R2S(t - t0[i]))
            set last[i] = t
            call IssueImmediateOrder(atk[i], "stop")
            call TimerStart(again[i], 0.15 + 0.2 * i, false, function Again)
        endif
        set i = i + 1
    endloop
endfunction

function First takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call Order(i)
        set i = i + 1
    endloop
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("cooldownorder.txt")
endfunction

function Add takes nothing returns nothing
    set atk[n] = CreateUnit(Player(0), 'hfoo', -1800. + 450. * n, 0., 0)
    set tgt[n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hpea', -1720. + 450. * n, 0., 180)
    call PauseUnit(tgt[n], true)
    set again[n] = CreateTimer()
    set n = n + 1
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= 8
        call Add()
        set i = i + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Swing)
    call TimerStart(CreateTimer(), 1.0, false, function First)
    call TimerStart(CreateTimer(), 24.5, false, function Done)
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
