// Scene for input-probe.py (issue #2987): the places of the boards and of a script dialog, at 2000 pixels a UI unit.
//   1 a leaderboard of one row alone    2 a multiboard of 2 columns, never sized    3 both    4 columns of 0.1 and the leaderboard
//   5 a multiboard of 3 columns, never sized    6 of 3 columns of 0.05    7 icons and texts, 2 columns never sized
//   8 a leaderboard of 3 rows alone    9 a dialog of 2 buttons    10 a dialog of 1 button
//
// globals
//     leaderboard bp_scores = null
//     leaderboard bp_long = null
//     multiboard bp_two = null
//     multiboard bp_wide = null
//     multiboard bp_three = null
//     multiboard bp_five = null
//     multiboard bp_icons = null
//     dialog bp_dialog = null
//     dialog bp_single = null
// endglobals
function Bp_Table takes integer columns, real width, boolean icons returns multiboard
    local multiboard b = CreateMultiboard()
    call MultiboardSetRowCount(b, 4)
    call MultiboardSetColumnCount(b, columns)
    call MultiboardSetTitleText(b, "Table")
    call MultiboardSetItemsValue(b, "cell")
    call MultiboardSetItemsStyle(b, true, icons)
    if icons then
        call MultiboardSetItemsIcon(b, "ReplaceableTextures\\CommandButtons\\BTNFootman.blp")
    endif
    if width > 0.0 then
        call MultiboardSetItemsWidth(b, width)
    endif
    return b
endfunction

function Bp_Boards takes nothing returns nothing
    set bp_scores = CreateLeaderboard()
    call LeaderboardSetLabel(bp_scores, "Scores")
    call LeaderboardAddItem(bp_scores, "Player one", 12, Player(0))
    call LeaderboardSetSizeByItemCount(bp_scores, 1)
    set bp_long = CreateLeaderboard()
    call LeaderboardSetLabel(bp_long, "Scores")
    call LeaderboardAddItem(bp_long, "Player one", 12, Player(0))
    call LeaderboardAddItem(bp_long, "Player two", 3, Player(1))
    call LeaderboardAddItem(bp_long, "Player three", 105, Player(2))
    call LeaderboardSetSizeByItemCount(bp_long, 3)
    set bp_two = Bp_Table(2, 0.0, false)
    set bp_wide = Bp_Table(2, 0.1, false)
    set bp_three = Bp_Table(3, 0.0, false)
    set bp_five = Bp_Table(3, 0.05, false)
    set bp_icons = Bp_Table(2, 0.0, true)
endfunction

function Bp_Hide takes nothing returns nothing
    call MultiboardDisplay(bp_two, false)
    call MultiboardDisplay(bp_wide, false)
    call MultiboardDisplay(bp_three, false)
    call MultiboardDisplay(bp_five, false)
    call MultiboardDisplay(bp_icons, false)
    call LeaderboardDisplay(bp_scores, false)
    call LeaderboardDisplay(bp_long, false)
endfunction

function Bp_Show takes multiboard b returns nothing
    call MultiboardDisplay(b, true)
    call MultiboardMinimize(b, false)
endfunction

function Scene_Stage takes nothing returns nothing
    if bp_scores == null then
        call Bp_Boards()
    endif
    call Bp_Hide()
    if ip_stage == 1 or ip_stage == 3 or ip_stage == 4 then
        call PlayerSetLeaderboard(Player(0), bp_scores)
        call LeaderboardDisplay(bp_scores, true)
    elseif ip_stage == 8 then
        call PlayerSetLeaderboard(Player(0), bp_long)
        call LeaderboardDisplay(bp_long, true)
    endif
    if ip_stage == 2 or ip_stage == 3 then
        call Bp_Show(bp_two)
    elseif ip_stage == 4 then
        call Bp_Show(bp_wide)
    elseif ip_stage == 5 then
        call Bp_Show(bp_three)
    elseif ip_stage == 6 then
        call Bp_Show(bp_five)
    elseif ip_stage == 7 then
        call Bp_Show(bp_icons)
    elseif ip_stage == 9 then
        set bp_dialog = DialogCreate()
        call DialogSetMessage(bp_dialog, "A question")
        call DialogAddButton(bp_dialog, "Yes", 0)
        call DialogAddButton(bp_dialog, "No", 0)
        call DialogDisplay(Player(0), bp_dialog, true)
    elseif ip_stage == 10 then
        call DialogDisplay(Player(0), bp_dialog, false)
        set bp_single = DialogCreate()
        call DialogSetMessage(bp_single, "A question")
        call DialogAddButton(bp_single, "Only one", 0)
        call DialogDisplay(Player(0), bp_single, true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call IP_Begin(90.0)
endfunction
