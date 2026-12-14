//===========================================================================
// PROBE (issue #537): the script dialog's box height. One dialog at a time: a one-line title with 1..8 buttons
// (steps 0-7), no title with 1..8 buttons (steps 8-15), a two-line title with 3 buttons (step 16). A shown dialog
// pauses single player, so timers stop: the first button's hotkey A moves to the next step, and the driver
// (dialog-heights-driver.py) takes a frame of each dialog, then presses A, so the pointer never moves. The gold
// border's rows are read at x = 420 of a 1024x576 screen. dialog-clicks.txt asks for one right click on the world's
// right edge first, to park the pointer outside every dialog. dialog-ready.txt is written as step 0 shows,
// dialog-heights.txt after the last.
//===========================================================================
globals
    timer clock = null
    dialog box = null
    trigger next = null
    integer step = 0
endglobals

function Now takes nothing returns string
    return R2SW(TimerGetElapsed(clock), 1, 2)
endfunction

function Step takes nothing returns nothing
    local integer n
    local integer i = 0
    if step > 16 then
        call PreloadGenEnd("dialog-heights.txt")
        return
    endif
    set box = DialogCreate()
    if step < 8 then
        set n = step + 1
        call DialogSetMessage(box, "Dialog Title")
    elseif step < 16 then
        set n = step - 7
    else
        set n = 3
        call DialogSetMessage(box, "Dialog Title|nSecond Line")
    endif
    loop
        exitwhen i >= n
        set i = i + 1
        if i == 1 then
            call DialogAddButton(box, "Choice " + I2S(i), 'A')
        else
            call DialogAddButton(box, "Choice " + I2S(i), 0)
        endif
    endloop
    call TriggerRegisterDialogEvent(next, box)
    call DialogDisplay(Player(0), box, true)
    call Preload("PR step=" + I2S(step) + " t=" + Now() + " buttons=" + I2S(n))
    if step == 0 then
        call PreloadGenEnd("dialog-ready.txt")
    endif
    set step = step + 1
endfunction

function Start takes nothing returns nothing
    set next = CreateTrigger()
    call TriggerAddAction(next, function Step)
    call Step()
endfunction

function Park takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("CLICK 1 3 1020 400")
    call PreloadGenEnd("dialog-clicks.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 2.0, false, function Start)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 2.0, false, function Park)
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
