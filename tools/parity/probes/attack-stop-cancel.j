//===========================================================================
// PROBE (issue #1589): what a swing stopped before its damage point leaves. 6 Footmen (cooldown 1.35 s, damage point
// 0.5) face a paused Neutral Passive Peasant 80 east. Each is ordered to attack at 1 s and told to stop at its swing.
// Footman 0 and 1 are never ordered again; 2 to 5 are ordered again 0.2, 0.45, 0.55 and 0.8 s after each swing.
// Lines: "PROBE <t> swing <i> <since its previous swing>" and "PROBE <t> life <i> <Peasant life>", the life 0.4, 0.6
// and 1.0 s after each swing, to stopcancel.txt at 12 s. Pack it as it is into a flat map maptool -newmap made, with
// a war3mapMisc.txt holding ReactionDelay=0. The results are in docs/games/warcraft-3/attack-reaction-delay.md.
//===========================================================================
globals
    unit array atk
    unit array tgt
    real array last
    real array delay
    timer array again
    real array look
    integer n = 0
    timer clock = null
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Again takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetExpiredTimer() == again[i] then
            call IssueTargetOrder(atk[i], "attack", tgt[i])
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
            call Log(R2S(t) + " swing " + I2S(i) + " " + R2S(t - last[i]))
            set last[i] = t
            call IssueImmediateOrder(atk[i], "stop")
            if delay[i] > 0. then
                call TimerStart(again[i], delay[i], false, function Again)
            endif
        endif
        set i = i + 1
    endloop
endfunction

function Look takes nothing returns nothing
    local integer i = 0
    local real t = TimerGetElapsed(clock)
    local real s
    loop
        exitwhen i >= n
        set s = t - last[i]
        if last[i] > 0. and ((s >= 0.395 and s < 0.405) or (s >= 0.595 and s < 0.605) or (s >= 0.995 and s < 1.005)) then
            call Log(R2S(t) + " life " + I2S(i) + " " + R2S(GetWidgetLife(tgt[i])))
        endif
        set i = i + 1
    endloop
endfunction

function First takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call IssueTargetOrder(atk[i], "attack", tgt[i])
        set i = i + 1
    endloop
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("stopcancel.txt")
endfunction

function Add takes real d returns nothing
    set atk[n] = CreateUnit(Player(0), 'hfoo', -1500. + 500. * n, 0., 0)
    set tgt[n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hpea', -1420. + 500. * n, 0., 180)
    call PauseUnit(tgt[n], true)
    set delay[n] = d
    set again[n] = CreateTimer()
    set last[n] = 0.
    set n = n + 1
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call Add(0.)
    call Add(0.)
    call Add(0.2)
    call Add(0.45)
    call Add(0.55)
    call Add(0.8)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Swing)
    call TimerStart(CreateTimer(), 1.0, false, function First)
    call TimerStart(CreateTimer(), 0.01, true, function Look)
    call TimerStart(CreateTimer(), 12.0, false, function Done)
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
