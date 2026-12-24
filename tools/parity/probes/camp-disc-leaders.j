// #3254: where a creep camp's disc stands on the minimap once its leader is gone or away. Pairs of Gnolls 800 apart made
// in main, out of everybody's sight; at 8 s the leader (the first made, at x 2400) of each row is killed, removed, put
// elsewhere, sent away or given away. A `maptool -newmap` map of 64 tiles.
// 1.29.2: every row keeps its one disc at x 2400, before and after.
// Pack and run it as camp-disc-rows.j.
globals
    unit array L
    unit array M
endglobals
function Pair takes integer i, real y returns nothing
    set L[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 2400, y, 0)
    set M[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 1600, y, 0)
endfunction
function Act takes nothing returns nothing
    call KillUnit(L[0])
    call RemoveUnit(L[1])
    call SetUnitPosition(L[2], 0, 400)
    call IssuePointOrder(L[3], "move", 0, -700)
    call KillUnit(M[4])
    call SetUnitOwner(L[5], Player(1), true)
endfunction
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    local real l = GetRectMinX(w)+GetCameraMargin(CAMERA_MARGIN_LEFT)
    local real r = GetRectMaxX(w)-GetCameraMargin(CAMERA_MARGIN_RIGHT)
    local real b = GetRectMinY(w)+GetCameraMargin(CAMERA_MARGIN_BOTTOM)
    local real t = GetRectMaxY(w)-GetCameraMargin(CAMERA_MARGIN_TOP)
    call SetCameraBounds(l,b,r,t,l,t,r,b)
    call Pair(0, 2600)
    call Pair(1, 1500)
    call Pair(2, 400)
    call Pair(3, -700)
    call Pair(4, -1800)
    call Pair(5, -2800)
    call TimerStart(CreateTimer(), 8, false, function Act)
    call InitBlizzard()
    call SetCameraPosition(-1400,-1400)
endfunction
function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -1400.0, -1400.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
