// Issue #1345. Where does a multiboard cut a word wider than its cell? Row r has "Inactive" in a cell
// 0.024 + 0.001 * r wide, a "|" cell, "zMidouz" in 0.008 + 0.001 * r and another "|" cell, all text only and white.
// Shoot at 1024x768. See docs/games/warcraft-3/multiboard-and-texttag.md (Cells).

function Cell takes multiboard b, integer r, integer c, string text, real width returns nothing
    local multiboarditem it = MultiboardGetItem(b, r, c)
    call MultiboardSetItemStyle(it, true, false)
    call MultiboardSetItemValue(it, text)
    call MultiboardSetItemWidth(it, width)
    call MultiboardReleaseItem(it)
endfunction

function Start takes nothing returns nothing
    local multiboard b = CreateMultiboard()
    local integer r = 0
    call MultiboardSetColumnCount(b, 4)
    call MultiboardSetRowCount(b, 22)
    call MultiboardSetTitleText(b, "Cut")
    loop
        exitwhen r == 22
        call Cell(b, r, 0, "Inactive", 0.024 + 0.001 * r)
        call Cell(b, r, 1, "|", 0.004)
        call Cell(b, r, 2, "zMidouz", 0.008 + 0.001 * r)
        call Cell(b, r, 3, "|", 0.004)
        set r = r + 1
    endloop
    call MultiboardDisplay(b, true)
    call SetCameraPosition(0.0, 0.0)
    call PreloadGenEnd("step-ready.txt")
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
