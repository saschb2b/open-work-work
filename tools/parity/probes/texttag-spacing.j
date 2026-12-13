//===========================================================================
// PROBE (issues #905, #953): how far apart 1.29.2 sets FRIZQT glyphs. Each row is one string, drawn as a white text
// tag at sizes 12, 20 and 30 side by side. A row of one glyph repeated gives its pen step; a row of a kerned pair
// (FRIZQT's kern table: 11 -162, AV -79, VA -75, LT -75, 17 -128, 71 -93 of 1000) beside the unkerned rows gives
// how much of the kern 1.29.2 applies; the spaced rows give a space's step. Grab a frame at 1280x720
// (tools/oww.py retail MAP --size 1280x720 --fullscreen --driver "sleep 30; ffmpeg ... -frames:v 1 shot.png"), then
// measure each row's ink. docs/text-glyph-spacing.md has the result.
//===========================================================================
globals
    string array row
    integer rows = 8
endglobals

function Tag takes string s, real size, real x, real y returns nothing
    local texttag t = CreateTextTag()
    call SetTextTagText(t, s, TextTagSize2Height(size))
    call SetTextTagPos(t, x, y, 0.0)
    call SetTextTagColor(t, 255, 255, 255, 255)
    call SetTextTagPermanent(t, true)
    call SetTextTagVisibility(t, true)
endfunction

function Start takes nothing returns nothing
    local integer i = 0
    set row[0] = "HHHHHHHHHH"
    set row[1] = "1111111111"
    set row[2] = "AVAVAVAVAV"
    set row[3] = "LTLTLTLTLT"
    set row[4] = "1717171717"
    set row[5] = "H H H H H H"
    set row[6] = "oooooooooo"
    set row[7] = "IIIIIIIIII"
    call SetCameraPosition(0.0, 0.0)
    loop
        exitwhen i >= rows
        call Tag(row[i], 12.0, -1150.0, 600.0 - 140.0 * i)
        call Tag(row[i], 20.0, -750.0, 600.0 - 140.0 * i)
        call Tag(row[i], 30.0, -100.0, 600.0 - 140.0 * i)
        set i = i + 1
    endloop
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 1.0, false, function Start)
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
