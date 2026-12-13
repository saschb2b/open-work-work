// Issue #1016. Measure the distance between the left stems of the two Hs in each cell.
// Compare the title, the portrait and the last row at 1024x768. See docs/text-glyph-spacing.md.
globals
    string array sample
endglobals

function Row takes real height, real y returns nothing
    local integer i = 0
    local texttag t
    loop
        exitwhen i == 6
        set t = CreateTextTag()
        call SetTextTagText(t, sample[i], height)
        // Keep the six columns clear of each other and the screen edges as the terrain recedes.
        call SetTextTagPos(t, (-815.0 + 279.0 * i) * (1.0 + 0.00029 * y), y, 0.0)
        call SetTextTagColor(t, 255, 255, 255, 255)
        call SetTextTagPermanent(t, true)
        call SetTextTagVisibility(t, true)
        set i = i + 1
    endloop
endfunction

function Start takes nothing returns nothing
    local multiboard b = CreateMultiboard()
    local unit u = CreateUnit(Player(0), 'hfoo', 0.0, -580.0, 0.0)
    call BlzSetUnitMaxHP(u, 111111)
    call SetWidgetLife(u, 111111.0)
    call SelectUnit(u, true)
    call MultiboardSetColumnCount(b, 1)
    call MultiboardSetRowCount(b, 1)
    call MultiboardSetItemsWidth(b, 0.62)
    call MultiboardSetTitleText(b, "HH    H1H    H11H    H7H    H17H    H71H    H111111H")
    call MultiboardSetTitleTextColor(b, 255, 255, 255, 255)
    call MultiboardDisplay(b, true)
    set sample[0] = "HH"
    set sample[1] = "H1H"
    set sample[2] = "H11H"
    set sample[3] = "H7H"
    set sample[4] = "H17H"
    set sample[5] = "H71H"
    call SetCameraPosition(0.0, 0.0)
    call Row(TextTagSize2Height(30.0), 420.0)
    call Row(0.05, 275.0)
    call Row(TextTagSize2Height(24.0), 145.0)
    call Row(TextTagSize2Height(20.0), 35.0)
    call Row(TextTagSize2Height(18.0), -55.0)
    call Row(TextTagSize2Height(15.0), -135.0)
    call Row(TextTagSize2Height(12.0), -200.0)
    call Row(TextTagSize2Height(10.0), -255.0)
    call Row(TextTagSize2Height(9.0), -300.0)
    call Row(TextTagSize2Height(8.0), -340.0)
    call Row(0.011 / 0.6, -380.0)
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
