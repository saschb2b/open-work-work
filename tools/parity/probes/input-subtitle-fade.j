// Scene for input-probe.py (issue #2108): how a gameplay transmission's subtitle sits among the game texts and how it
// goes, with ForceCinematicSubtitles(true). The chat line sN starts case N, the leaderboard shows the case's second
// (docs/games/warcraft-3/triggered-dialogue.md#the-subtitle-line). Second 0 shows "case N", second 1 starts a scene of
// 4 s (8 s in cases 3 to 6, 9 and 10), and at second 3:
//   1 a later game text    2 a second scene    3 EndCinematicScene    4 ClearTextMessages
//   5 ShowInterface(false), true again at second 6
//   6 the scene starts in cinematic mode, ShowInterface(true) at second 3
//   7 nothing, but "case 7" stood at (0.2, 0.1)
//   8 a script dialog stops the game (the input script closes it with its key)
//   9 ShowInterface(true) though the interface is shown
//   10 ShowInterface(false) in cinematic mode, where the scene started
//
// globals
//     integer sf_tick = 99
//     leaderboard sf_clock = null
// endglobals
function Sf_Text takes string s, real seconds returns nothing
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, seconds, s)
endfunction

function Sf_Scene takes string s, real seconds returns nothing
    call SetCinematicScene('Hpal', PLAYER_COLOR_RED, "Paladin", s, seconds, seconds - 1.0)
endfunction

function Sf_Dialog takes nothing returns nothing
    local dialog d = DialogCreate()
    call DialogSetMessage(d, "Choose")
    call DialogAddButton(d, "Go", 'G')
    call DialogDisplay(Player(0), d, true)
endfunction

function Sf_Change takes integer c returns nothing
    if c == 1 then
        call Sf_Text("a later text", 9.0)
    elseif c == 2 then
        call Sf_Scene("second line", 4.0)
    elseif c == 3 then
        call EndCinematicScene()
    elseif c == 4 then
        call ClearTextMessages()
    elseif c == 5 or c == 10 then
        call ShowInterface(false, 0.0)
    elseif c == 6 or c == 9 then
        call ShowInterface(true, 0.0)
    elseif c == 8 then
        call Sf_Dialog()
    endif
endfunction

// Second T of case C.
function Sf_Step takes integer c, integer t returns nothing
    if t == 0 then
        call ShowInterface(c != 6 and c != 10, 0.0)
        if c == 7 then
            call DisplayTimedTextToPlayer(Player(0), 0.2, 0.1, 20.0, "case 7")
        else
            call Sf_Text("case " + I2S(c), 20.0)
        endif
    elseif t == 1 and (c >= 3 and c <= 6 or c >= 9) then
        call Sf_Scene("first line", 8.0)
    elseif t == 1 then
        call Sf_Scene("first line", 4.0)
    elseif t == 3 then
        call Sf_Change(c)
    elseif t == 6 then
        call ShowInterface(true, 0.0)
    endif
endfunction

function Sf_Tick takes nothing returns nothing
    set sf_tick = sf_tick + 1
    if sf_clock == null then
        set sf_clock = CreateLeaderboard()
        call PlayerSetLeaderboard(Player(0), sf_clock)
        call LeaderboardAddItem(sf_clock, "second", 0, Player(0))
        call LeaderboardSetSizeByItemCount(sf_clock, 1)
        call LeaderboardDisplay(sf_clock, true)
    endif
    call LeaderboardSetItemValue(sf_clock, 0, sf_tick)
    call Sf_Step(ip_stage, sf_tick)
endfunction

function Scene_Stage takes nothing returns nothing
    call EndCinematicScene()
    call ClearTextMessages()
    set sf_tick = -1
endfunction

function Probe_Start takes nothing returns nothing
    call ForceCinematicSubtitles(true)
    call TimerStart(CreateTimer(), 1.0, true, function Sf_Tick)
    call IP_Begin(105.0)
endfunction
