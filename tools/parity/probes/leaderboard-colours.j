// Shot scene: what LeaderboardSetLabelColor and LeaderboardSetValueColor colour in 1.29.2 (Gem TD's board drew its rows white, its title gold).
// Rows: "before" (Player 1), "red first" (Player 2, its own red set before the board's green), then the board's label
// and value colours green, then "after" (Player 3) and "red after" (Player 4, its own red set after the board's green).
// globals
//     leaderboard probe_lb = null
// endglobals

function Probe_Board takes nothing returns nothing
    set probe_lb = CreateLeaderboardBJ(GetPlayersAll(), "Probe Title")
    call LeaderboardAddItemBJ(Player(1), probe_lb, "before", 1)
    call LeaderboardAddItemBJ(Player(2), probe_lb, "red first", 2)
    call LeaderboardSetItemLabelColor(probe_lb, 1, 255, 0, 0, 255)
    call LeaderboardSetItemValueColor(probe_lb, 1, 255, 0, 0, 255)
    call LeaderboardSetLabelColor(probe_lb, 0, 255, 0, 255)
    call LeaderboardSetValueColor(probe_lb, 0, 255, 0, 255)
    call LeaderboardAddItemBJ(Player(3), probe_lb, "after", 3)
    call LeaderboardAddItemBJ(Player(4), probe_lb, "red after", 4)
    call LeaderboardSetItemLabelColor(probe_lb, 3, 255, 0, 0, 255)
    call LeaderboardSetItemValueColor(probe_lb, 3, 255, 0, 0, 255)
endfunction

function Probe_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Board)
endfunction
