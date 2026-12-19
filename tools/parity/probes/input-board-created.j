// Scene for input-probe.py (issue #521): a multiboard and a leaderboard beside a timer dialog, with the board's
// creation, its display and the dialog each at a time of its own. One case every 10 s, one word of it a second, shots
// at 3.5, 4.5 and 7.2 s: under the dialog, then after it went. A side that lags is a second late, so read the clock
// in the dialog. The case's number stands in the game text. The answer depends on the screen's shape, so run it at
// 1024x768 and at 1280x720 (docs/games/warcraft-3/multiboard-and-texttag.md#boards-and-timer-dialogs).
// Everything is created from a timer: retail drops titles and cells that main() sets. After four to six cases retail
// stops drawing boards and dialogs at all, so add no more cases here.
//
// Letters of a case: M creates the multiboard, m shows it, h hides it; L creates the leaderboard and gives it its
// player, whose display it then is; D creates the timer dialog, d shows it, x hides it; l shows the leaderboard.
//
// globals
//     string array bc_case
//     integer bc_cases = 0
//     integer bc_tick = -1
//     timerdialog bc_td = null
//     multiboard bc_mb = null
//     leaderboard bc_lb = null
// endglobals
function Bc_Cells takes nothing returns nothing
    call MultiboardSetRowCount(bc_mb, 2)
    call MultiboardSetColumnCount(bc_mb, 2)
    call MultiboardSetTitleText(bc_mb, "Multiboard")
endfunction

function Bc_Board takes nothing returns nothing
    set bc_lb = CreateLeaderboard()
    call LeaderboardSetLabel(bc_lb, "King HP")
    call PlayerSetLeaderboard(Player(0), bc_lb)
    call LeaderboardAddItem(bc_lb, "King", 100, Player(0))
    call LeaderboardSetSizeByItemCount(bc_lb, 1)
endfunction

function Bc_Dialog takes nothing returns nothing
    local timer t = CreateTimer()
    call TimerStart(t, 90.0, false, null)
    set bc_td = CreateTimerDialog(t)
    call TimerDialogSetTitle(bc_td, "Starts in")
endfunction

function Bc_Do takes string c returns nothing
    if c == "M" then
        set bc_mb = CreateMultiboard()
        call Bc_Cells()
    elseif c == "m" then
        call MultiboardDisplay(bc_mb, true)
    elseif c == "h" then
        call MultiboardDisplay(bc_mb, false)
    elseif c == "L" then
        call Bc_Board()
    elseif c == "l" then
        call LeaderboardDisplay(bc_lb, true)
    elseif c == "D" then
        call Bc_Dialog()
    elseif c == "d" then
        call TimerDialogDisplay(bc_td, true)
    elseif c == "x" then
        call TimerDialogDisplay(bc_td, false)
    endif
endfunction

function Bc_Clean takes nothing returns nothing
    if bc_mb != null then
        call MultiboardDisplay(bc_mb, false)
        call DestroyMultiboard(bc_mb)
    endif
    if bc_lb != null then
        call LeaderboardDisplay(bc_lb, false)
        call DestroyLeaderboard(bc_lb)
    endif
    if bc_td != null then
        call DestroyTimerDialog(bc_td)
    endif
    set bc_mb = null
    set bc_lb = null
    set bc_td = null
endfunction

// The letters of second T of a case: its words are five letters each, "." for nothing.
function Bc_Tick takes nothing returns nothing
    local integer t
    local integer i = 0
    local string s
    set bc_tick = bc_tick + 1
    set t = ModuloInteger(bc_tick, 10)
    if bc_tick / 10 >= bc_cases then
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set s = bc_case[bc_tick / 10]
    if t == 0 then
        call ClearTextMessages()
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 7.0, "case " + I2S(bc_tick / 10) + ": " + s)
    elseif t == 9 then
        call Bc_Clean()
    elseif t <= 6 then
        loop
            exitwhen i >= 5
            call Bc_Do(SubString(s, (t - 1) * 5 + i, (t - 1) * 5 + i + 1))
            set i = i + 1
        endloop
    endif
endfunction

function Bc_Add takes string s returns nothing
    set bc_case[bc_cases] = s
    set bc_cases = bc_cases + 1
endfunction

function Probe_Start takes nothing returns nothing
    call Bc_Add("Dd...Mm...Ll.............x....")  // 0 the dialog, then each board created and shown at once; hidden
    call Bc_Add("Mm...Ll...Dd.............x....")  // 1 both boards, then the dialog; hidden
    call Bc_Add("Dd...Ll..................x....")  // 2 the dialog, the leaderboard alone; hidden
    call Bc_Add("M....Dd...m...................")  // 3 the board created, the dialog, the board shown
    call TimerStart(CreateTimer(), 1.0, true, function Bc_Tick)
    call IP_Begin(48.0)
endfunction
