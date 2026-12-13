//===========================================================================
// PROBE (issue #906): where 1.29.2 breaks a word longer than a game message's line. Four messages, each one long
// word of a single glyph: wide W and M, narrow i and l. If the glyph that crosses the line's width stays on the line,
// the W and M lines end past the i and l lines; if it moves to the next line, they end short of them. Grab a frame
// at 1280x720 (tools/oww.py retail MAP --size 1280x720 --fullscreen --driver "sleep 30; ffmpeg ... -frames:v 1
// shot.png") and compare the right ink edges of each message's first line. docs/text-line-breaking.md has the result.
//===========================================================================
function Rep takes string c, integer n returns string
    local string s = ""
    loop
        exitwhen n <= 0
        set s = s + c
        set n = n - 1
    endloop
    return s
endfunction

function Start takes nothing returns nothing
    call ClearTextMessages()
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, Rep("W", 120))
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, Rep("i", 300))
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, Rep("M", 120))
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, Rep("l", 300))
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
