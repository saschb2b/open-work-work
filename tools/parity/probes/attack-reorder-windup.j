//===========================================================================
// PROBE (issue #1589): does an order given during a swing's windup, without a stop, undo the swing? 5 Footmen (damage
// point 0.5, cooldown 1.35) face a paused Neutral Passive Peasant A 80 east, a second Peasant B 80 north. Ordered to
// attack A at 1 s; 0.25 s after each swing Footman 0 is ordered to attack A again, 1 right-clicks A ("smart"), 2 is
// ordered to attack B, 3 to move 10 west and 0.05 s later to attack A, 4 is left alone. Lines: "PROBE <t> swing <i>
// <target A or B> <since its previous swing>" and "PROBE <t> life <i> <A's life> <B's life>" 0.6 s after each swing,
// to reorderwindup.txt at 12 s. Pack it as it is into a flat map maptool -newmap made, with a war3mapMisc.txt holding
// ReactionDelay=0. The results are in docs/games/warcraft-3/attack-reaction-delay.md.
//===========================================================================
globals
    unit array atk
    unit array ta
    unit array tb
    real array last
    timer array again
    timer array later
    timer array look
    integer n = 0
    timer clock = null
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Then takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetExpiredTimer() == later[i] then
            call IssueTargetOrder(atk[i], "attack", ta[i])
        endif
        set i = i + 1
    endloop
endfunction

function Again takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetExpiredTimer() == again[i] then
            if i == 0 then
                call IssueTargetOrder(atk[i], "attack", ta[i])
            elseif i == 1 then
                call IssueTargetOrder(atk[i], "smart", ta[i])
            elseif i == 2 then
                call IssueTargetOrder(atk[i], "attack", tb[i])
            elseif i == 3 then
                call IssuePointOrder(atk[i], "move", GetUnitX(atk[i]) - 10., GetUnitY(atk[i]))
                call TimerStart(later[i], 0.05, false, function Then)
            endif
        endif
        set i = i + 1
    endloop
endfunction

function Look takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetExpiredTimer() == look[i] then
            call Log(R2S(TimerGetElapsed(clock)) + " life " + I2S(i) + " " + R2S(GetWidgetLife(ta[i])) + " " + R2S(GetWidgetLife(tb[i])))
        endif
        set i = i + 1
    endloop
endfunction

function Swing takes nothing returns nothing
    local integer i = 0
    local real t = TimerGetElapsed(clock)
    local string w = "A"
    loop
        exitwhen i >= n
        if GetAttacker() == atk[i] then
            if GetTriggerUnit() == tb[i] then
                set w = "B"
            endif
            call Log(R2S(t) + " swing " + I2S(i) + " " + w + " " + R2S(t - last[i]))
            set last[i] = t
            if i < 4 then
                call TimerStart(again[i], 0.25, false, function Again)
            endif
            call TimerStart(look[i], 0.6, false, function Look)
        endif
        set i = i + 1
    endloop
endfunction

function First takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call IssueTargetOrder(atk[i], "attack", ta[i])
        set i = i + 1
    endloop
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("reorderwindup.txt")
endfunction

function Add takes nothing returns nothing
    set atk[n] = CreateUnit(Player(0), 'hfoo', -1500. + 600. * n, 0., 0)
    set ta[n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hpea', -1420. + 600. * n, 0., 180)
    set tb[n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hpea', -1500. + 600. * n, 80., 270)
    call PauseUnit(ta[n], true)
    call PauseUnit(tb[n], true)
    set again[n] = CreateTimer()
    set later[n] = CreateTimer()
    set look[n] = CreateTimer()
    set last[n] = 0.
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
        exitwhen i >= 5
        call Add()
        set i = i + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Swing)
    call TimerStart(CreateTimer(), 1.0, false, function First)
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
