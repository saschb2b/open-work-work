// Scene for input-probe.py (issue #2108): which of a leaderboard, a timer dialog and a typed chat line ShowInterface(false)
// leaves on screen, and whether showing them again in cinematic mode brings them back
// (docs/games/warcraft-3/cinematics.md#layers-visible-during-cinematics). The chat line s1 starts step 1, a step follows
// every 3 s (1.29.2 takes no chat line in cinematic mode), and a game text names it.
//   1 a leaderboard and a timer dialog are shown    2 ShowInterface(false)
//   3 LeaderboardDisplay(true) and TimerDialogDisplay(true) again    4 another leaderboard, created and shown now
//   5 ShowInterface(false) again    6 ShowInterface(true)
//
// globals
//     leaderboard cb_board = null
//     timerdialog cb_dialog = null
//     integer cb_step = 0
// endglobals
function Cb_Board takes string s returns nothing
    set cb_board = CreateLeaderboard()
    call PlayerSetLeaderboard(Player(0), cb_board)
    call LeaderboardSetLabel(cb_board, s)
    call LeaderboardAddItem(cb_board, "item", 7, Player(0))
    call LeaderboardSetSizeByItemCount(cb_board, 1)
    call LeaderboardDisplay(cb_board, true)
endfunction

function Cb_Step takes nothing returns nothing
    set cb_step = cb_step + 1
    call ClearTextMessages()
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 60.0, "step " + I2S(cb_step))
    if cb_step == 1 then
        call Cb_Board("first board")
        set cb_dialog = CreateTimerDialog(CreateTimer())
        call TimerDialogSetTitle(cb_dialog, "dialog")
        call TimerDialogDisplay(cb_dialog, true)
    elseif cb_step == 2 then
        call ShowInterface(false, 0.0)
    elseif cb_step == 3 then
        call LeaderboardDisplay(cb_board, true)
        call TimerDialogDisplay(cb_dialog, true)
    elseif cb_step == 4 then
        call Cb_Board("second board")
    elseif cb_step == 5 then
        call ShowInterface(false, 0.0)
    elseif cb_step == 6 then
        call ShowInterface(true, 0.0)
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    call Cb_Step()
    call TimerStart(CreateTimer(), 3.0, true, function Cb_Step)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Begin(105.0)
endfunction
