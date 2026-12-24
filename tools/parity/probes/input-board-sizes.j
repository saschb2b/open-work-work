// Scene for input-probe.py (issue #2987): how the boards grow with their columns and rows, at 2000 pixels a UI unit.
//   1-4 a multiboard of 1, 4, 6 and 8 columns of 0.03    5 a leaderboard with a title, 3 items, size 1    6 the same, size 5
//   7 no title text, 3 items, size 2 (LeaderboardResizeBJ)    8 no title text, size 3    9 a title its style hides, size 3
//   10 a title and 3 items whose values are hidden    11 a multiboard of 4 columns folded    12 the title text alone wider than the cells
//
// globals
//     leaderboard array bp_lead
//     multiboard array bp_table
//     boolean bp_made = false
// endglobals
function Bp_Table takes integer slot, integer columns, real width, string title returns nothing
    set bp_table[slot] = CreateMultiboard()
    call MultiboardSetRowCount(bp_table[slot], 2)
    call MultiboardSetColumnCount(bp_table[slot], columns)
    call MultiboardSetTitleText(bp_table[slot], title)
    call MultiboardSetItemsValue(bp_table[slot], "cell")
    call MultiboardSetItemsStyle(bp_table[slot], true, false)
    if width > 0.0 then
        call MultiboardSetItemsWidth(bp_table[slot], width)
    endif
endfunction

function Bp_Lead takes integer slot, string title, integer size returns nothing
    set bp_lead[slot] = CreateLeaderboard()
    call LeaderboardSetLabel(bp_lead[slot], title)
    call LeaderboardAddItem(bp_lead[slot], "Player one", 12, Player(0))
    call LeaderboardAddItem(bp_lead[slot], "Player two", 3, Player(1))
    call LeaderboardAddItem(bp_lead[slot], "Player three", 105, Player(2))
    call LeaderboardSetSizeByItemCount(bp_lead[slot], size)
endfunction

function Bp_Make takes nothing returns nothing
    set bp_made = true
    call Bp_Table(1, 1, 0.0, "T")
    call Bp_Table(2, 4, 0.0, "T")
    call Bp_Table(3, 6, 0.0, "T")
    call Bp_Table(4, 8, 0.0, "T")
    call Bp_Lead(5, "Scores", 1)
    call Bp_Lead(6, "Scores", 5)
    call Bp_Lead(7, "", 2)
    call Bp_Lead(8, "", 3)
    call Bp_Lead(9, "Scores", 3)
    call LeaderboardSetStyle(bp_lead[9], false, true, true, true)
    call Bp_Lead(10, "Scores", 3)
    call LeaderboardSetStyle(bp_lead[10], true, true, false, false)
    call Bp_Table(11, 4, 0.0, "T")
    call Bp_Table(12, 1, 0.0, "A title wider than its cells")
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 1
    if not bp_made then
        call Bp_Make()
    endif
    loop
        exitwhen i > 12
        if bp_table[i] != null then
            call MultiboardDisplay(bp_table[i], false)
        endif
        if bp_lead[i] != null then
            call LeaderboardDisplay(bp_lead[i], false)
        endif
        set i = i + 1
    endloop
    if bp_table[ip_stage] != null then
        call MultiboardDisplay(bp_table[ip_stage], true)
        call MultiboardMinimize(bp_table[ip_stage], ip_stage == 11)
    endif
    if bp_lead[ip_stage] != null then
        call PlayerSetLeaderboard(Player(0), bp_lead[ip_stage])
        call LeaderboardDisplay(bp_lead[ip_stage], true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call IP_Begin(90.0)
endfunction
