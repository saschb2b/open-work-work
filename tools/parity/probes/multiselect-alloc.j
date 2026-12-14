//===========================================================================
// PROBE (issue #806): where 1.29.2 lists units made after removals in the multiselect panel. Footmen stand in a row,
// position n at x = -1200 + 300 n with life 400 - 40 n, so each panel slot's health bar names its unit (p0 fullest).
// Every step is 2 s apart. Set `scenario` before building:
//   0: make p0..p5, remove p1, remove p4, make p6, p7, p8
//   1: make p0..p5, remove p4, remove p1, make p6, p7, p8
//   2: make p0..p5, remove p1, make p6, remove p3, make p7, p8
// Then every unit is selected (SelectUnit in position order) and alloc-ready.txt is written for one frame of the
// panel (step-shots-driver.py); alloc.txt follows 3 s later with the handle of each position.
//===========================================================================
globals
    integer scenario = 0
    integer tick = 0
    unit array units
endglobals

function Make takes integer n returns nothing
    set units[n] = CreateUnit(Player(0), 'hfoo', -1200.0 + 300.0 * n, 0.0, 270.0)
    call SetUnitState(units[n], UNIT_STATE_LIFE, 400.0 - 40.0 * n)
    call Preload("PR make p" + I2S(n) + " handle=" + I2S(GetHandleId(units[n])))
endfunction

function Drop takes integer n returns nothing
    call Preload("PR remove p" + I2S(n) + " handle=" + I2S(GetHandleId(units[n])))
    call RemoveUnit(units[n])
    set units[n] = null
endfunction

function SelectAll takes nothing returns nothing
    local integer i = 0
    call ClearSelection()
    loop
        exitwhen i > 8
        if units[i] != null then
            call SelectUnit(units[i], true)
        endif
        set i = i + 1
    endloop
    call SetCameraPosition(0.0, -200.0)
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    set tick = tick + 1
    if tick == 1 then
        loop
            exitwhen i > 5
            call Make(i)
            set i = i + 1
        endloop
    elseif tick == 2 then
        if scenario == 1 then
            call Drop(4)
        else
            call Drop(1)
        endif
    elseif tick == 3 then
        if scenario == 0 then
            call Drop(4)
        elseif scenario == 1 then
            call Drop(1)
        else
            call Make(6)
        endif
    elseif tick == 4 then
        if scenario == 2 then
            call Drop(3)
        else
            call Make(6)
        endif
    elseif tick == 5 then
        call Make(7)
    elseif tick == 6 then
        call Make(8)
    elseif tick == 7 then
        call SelectAll()
    elseif tick == 8 then
        call PreloadGenEnd("alloc-ready.txt")
    elseif tick == 10 then
        call PreloadGenEnd("alloc.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 2.0, true, function Step)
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
