// #3254: which creeps share a camp's disc and what hides it. A `maptool -newmap` map of 64 tiles, everything made in main.
// 1.29.2: a creep building ('ngnh') counts and may begin a camp; the 13th creep begins one of its own; a ward ('oeye')
// has no disc. A camp's disc hides while its spot is in sight, wherever its creeps are, and comes back under fog as long
// as one of them lives; a camp without creeps loses it for good once the spot was seen.
// Pack and run it as camp-disc-rows.j.
globals
    unit array L
    fogmodifier back
    fogmodifier back2
endglobals
function Make takes integer id, real x, real y returns unit
    return CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y, 0)
endfunction
function Twelve takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        call Make('ngno', 2400 + 80 * ModuloInteger(i, 4), -700 - 80 * (i / 4))
        set i = i + 1
    endloop
    call Make('ngno', 1900, -700)
endfunction
function See takes real x, real y returns fogmodifier
    local fogmodifier f = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, x, y, 300, true, false)
    call FogModifierStart(f)
    return f
endfunction
function Back takes nothing returns nothing
    call DestroyFogModifier(back)
    call DestroyFogModifier(back2)
endfunction
function Look takes nothing returns nothing
    call See(2400, -1800)
    call See(0, -2800)
    set back = See(-1600, 1500)
    set back2 = See(-1600, -700)
endfunction
function Act takes nothing returns nothing
    call KillUnit(L[0])
    call SetUnitPosition(L[1], 0, -2800)
    call KillUnit(L[2])
    call RemoveUnit(L[3])
endfunction
function Rows takes nothing returns nothing
    call Make('ngnh', 2400, 2600)
    call Make('ngno', 1600, 2600)
    call Make('ngnh', 2400, 1500)
    call Make('ngno', 2400, 400)
    call Make('ngnh', 1600, 400)
    call Make('ngno', 800, 400)
    call Twelve()
    set L[0] = Make('ngno', 2400, -1800)
    call Make('ngno', 1600, -1800)
    set L[1] = Make('ngno', 2400, -2800)
    call Make('ngno', 1600, -2800)
    set L[2] = Make('ngno', -1600, 1500)
    call Make('ngno', -2400, 1500)
    call Make('oeye', -1600, 400)
    set L[3] = Make('ngno', -1600, -700)
endfunction
function main takes nothing returns nothing
    local rect w = GetWorldBounds()
    local real l = GetRectMinX(w)+GetCameraMargin(CAMERA_MARGIN_LEFT)
    local real r = GetRectMaxX(w)-GetCameraMargin(CAMERA_MARGIN_RIGHT)
    local real b = GetRectMinY(w)+GetCameraMargin(CAMERA_MARGIN_BOTTOM)
    local real t = GetRectMaxY(w)-GetCameraMargin(CAMERA_MARGIN_TOP)
    call SetCameraBounds(l,b,r,t,l,t,r,b)
    call Rows()
    call TimerStart(CreateTimer(), 8, false, function Act)
    call TimerStart(CreateTimer(), 9, false, function Look)
    call TimerStart(CreateTimer(), 15, false, function Back)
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
