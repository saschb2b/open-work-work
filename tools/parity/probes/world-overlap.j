// Pairs of see-through units, one in front of the other, for a before/after/retail picture of #2942: whatever is nearer
// the camera covers what is farther. Writes overlap-ready.txt four seconds in (step-shots-driver.py shoots after it)
// and overlap-done.txt at 16 s. world-layers.py measures the rule itself.
globals
endglobals

function Pair takes integer back, integer front, real x, real y returns nothing
    call CreateUnit(Player(0), back, x, y + 40.0, 270.0)
    call CreateUnit(Player(0), front, x + 20.0, y - 40.0, 270.0)
endfunction

function Look takes nothing returns nothing
    call ShowInterface(false, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1000.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
endfunction

function Ready takes nothing returns nothing
    call PreloadGenEnd("overlap-ready.txt")
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("overlap-done.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call PreloadGenClear()
    call PreloadGenStart()
    // Banshee, Shade, Wisp, Water Elemental
    call Pair('uban', 'ushd', -400.0, 130.0)
    call Pair('ushd', 'uban', -200.0, 130.0)
    call Pair('uban', 'ewsp', 0.0, 130.0)
    call Pair('ewsp', 'uban', 200.0, 130.0)
    call Pair('hwat', 'ushd', -400.0, -130.0)
    call Pair('ushd', 'hwat', -200.0, -130.0)
    call Pair('hwat', 'ewsp', 0.0, -130.0)
    call Pair('ewsp', 'hwat', 200.0, -130.0)
    call AddSpecialEffect("Doodads\\Cinematic\\ShimmeringPortal\\ShimmeringPortal.mdl", 400.0, -60.0)
    call TimerStart(CreateTimer(), 1.0, false, function Look)
    call TimerStart(CreateTimer(), 4.0, false, function Ready)
    call TimerStart(CreateTimer(), 16.0, false, function Done)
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
