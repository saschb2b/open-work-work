// #3254: rows of Gnolls on a `maptool -newmap` map of 64 tiles, made in main in the order given: which of them share a
// camp's disc on the minimap, and where the disc stands. A creep joins the nearest camp leader less than 832 away
// (creep-camp.j); a chain of creeps 800 apart is one camp only if distance alone counts.
// 1.29.2, x of the discs: 2400 1600 800 -> 2400 and 800, in either order; five 800 apart -> 2400, 800 and -800;
// 2400 2000 1200 -> 2400 and 1200; 2400 1600 -400 -> 2400 and -400; one alone at its own place.
// Pack onto a 64-tile `maptool -newmap` map: maptool -script new.w3x -data War3.mpq -data War3x.mpq
// -j camp-disc-rows.j -save camp-disc-rows.w3x. Run oww.py retail camp-disc-rows.w3x (absolute path) --size 1600x1200
// --do "wait 45; shot a"; read the minimap in the picture.
function Row takes real y, integer n, integer order, real step returns nothing
    local integer i = 0
    local integer k
    loop
        exitwhen i >= n
        set k = i
        if order == 1 and i == 1 then
            set k = 2
        elseif order == 1 and i == 2 then
            set k = 1
        endif
        call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 2400 - step * k, y, 0)
        set i = i + 1
    endloop
endfunction
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    local real l = GetRectMinX(w)+GetCameraMargin(CAMERA_MARGIN_LEFT)
    local real r = GetRectMaxX(w)-GetCameraMargin(CAMERA_MARGIN_RIGHT)
    local real b = GetRectMinY(w)+GetCameraMargin(CAMERA_MARGIN_BOTTOM)
    local real t = GetRectMaxY(w)-GetCameraMargin(CAMERA_MARGIN_TOP)
    call SetCameraBounds(l,b,r,t,l,t,r,b)
    call Row(2600, 3, 0, 800)
    call Row(1500, 3, 1, 800)
    call Row(400, 5, 0, 800)
    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 2400, -700, 0)
    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 2000, -700, 0)
    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 1200, -700, 0)
    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 2400, -1800, 0)
    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 1600, -1800, 0)
    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', -400, -1800, 0)
    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', 2400, -2800, 0)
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
