// A multiboard drawn before a timer dialog, the dialog's title beside its time, and a title too long for the dialog
// (Footmen Frenzy FFA's "Leaderboard" board and its "Next Payload Spawning:" dialog). 1 s: a 3x12 board titled
// "Leaderboard" is displayed and tdt-ready.txt written; 5 s: a 299 s dialog "Next Payload Spawning:" is displayed;
// 9 s: the board is hidden and displayed again (the map's reflow); 13 s: a second dialog with a long title;
// 17 s: tdt.txt.
//   maptool -script new.w3x -data War3.mpq -data War3x.mpq -j timer-dialog-title.j -save tdt.w3x
//   STEP_SHOTS=DIR STEP_READY=tdt-ready.txt STEP_SECONDS=2 STEP_COUNT=8 tools/oww.py retail tdt.w3x
//     --result tdt.txt --fullscreen --size 1280x720 --driver "python3 tools/parity/probes/step-shots-driver.py"
// Results: docs/games/warcraft-3/timer-dialogs.md (title and time).
globals
    multiboard board = null
endglobals
function Ready takes nothing returns nothing
    local integer r = 0
    set board = CreateMultiboard()
    call MultiboardSetRowCount(board, 12)
    call MultiboardSetColumnCount(board, 3)
    call MultiboardSetTitleText(board, "Leaderboard")
    call MultiboardSetItemsStyle(board, true, false)
    call MultiboardSetItemsWidth(board, 0.05)
    loop
        exitwhen r >= 12
        call MultiboardSetItemValue(MultiboardGetItem(board, r, 0), "Player " + I2S(r))
        call MultiboardSetItemValue(MultiboardGetItem(board, r, 1), "0/0")
        call MultiboardSetItemValue(MultiboardGetItem(board, r, 2), "0/0")
        set r = r + 1
    endloop
    call MultiboardDisplay(board, true)
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("ready")
    call PreloadGenEnd("tdt-ready.txt")
endfunction
function First takes nothing returns nothing
    local timer t = CreateTimer()
    local timerdialog d
    call TimerStart(t, 299, false, null)
    set d = CreateTimerDialog(t)
    call TimerDialogSetTitle(d, "Next Payload Spawning:")
    call TimerDialogDisplay(d, true)
endfunction
function Reflow takes nothing returns nothing
    call MultiboardDisplay(board, false)
    call MultiboardDisplay(board, true)
endfunction
function Second takes nothing returns nothing
    local timer t = CreateTimer()
    local timerdialog d
    call TimerStart(t, 3599, false, null)
    set d = CreateTimerDialog(t)
    call TimerDialogSetTitle(d, "A much longer title than the dialog has room for:")
    call TimerDialogDisplay(d, true)
endfunction
function Done takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("TDT done")
    call PreloadGenEnd("tdt.txt")
endfunction
function main takes nothing returns nothing
    call InitBlizzard()
    call TimerStart(CreateTimer(), 1, false, function Ready)
    call TimerStart(CreateTimer(), 5, false, function First)
    call TimerStart(CreateTimer(), 9, false, function Reflow)
    call TimerStart(CreateTimer(), 13, false, function Second)
    call TimerStart(CreateTimer(), 17, false, function Done)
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
