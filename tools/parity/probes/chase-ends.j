// PROBE (#3160): when the order of a unit that chases somebody it cannot reach ends. A paused enemy Footman stands in a
// closed room of 8x8 cells whose walls are two cells thick, on open ground, so that no Footman's weapon reaches him.
//   attack, smart  a Footman 560 to the east gets the order          near    he stands 250 to the east already
//   three    three Footmen get it at once                            later   the room is closed only 1 s after the order
//   tight    the room is 4x4 cells, so a Footman at its wall reaches him or not by a few units
//   aside    the enemy stands 80 to the west of the middle
//   idle     no order, the Footman's acquisition range is 800        idle500 the same with the stock range
//   amove    an attack-move past the room, stock range               patrol  a patrol past the room, stock range
// Rows: every change of the first Footman's order with its time and his place from the enemy, and his place each half second.
// Run: tools/oww.py parity chase-ends --ensure --timeout 300
//
// globals
//     string array cen_name
//     integer cen_count = 0
//     integer cen_i = 0
//     integer cen_step = 0
//     integer cen_last = -1
//     unit cen_foe = null
//     unit array cen_u
//     integer cen_n = 0
//     string cen_trail = ""
//     timer cen_t = null
//     real cen_x = 2240.0
//     real cen_y = 3008.0
// endglobals

function CEN_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CEN_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function CEN_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("chase-ends.txt")
endfunction

function CEN_Cells takes real x0, real y0, real x1, real y1, boolean open returns nothing
    local real x
    local real y = y0 + 16.0
    loop
        exitwhen y > y1
        set x = x0 + 16.0
        loop
            exitwhen x > x1
            call SetTerrainPathable(cen_x + x, cen_y + y, PATHING_TYPE_WALKABILITY, open)
            set x = x + 32.0
        endloop
        set y = y + 32.0
    endloop
endfunction

function CEN_Room takes real h, boolean open returns nothing
    call CEN_Cells(-h - 64.0, -h - 64.0, h + 64.0, -h, open)
    call CEN_Cells(-h - 64.0, h, h + 64.0, h + 64.0, open)
    call CEN_Cells(-h - 64.0, -h, -h, h, open)
    call CEN_Cells(h, -h, h + 64.0, h, open)
endfunction

function CEN_Half takes nothing returns real
    if cen_name[cen_i] == "tight" then
        return 64.0
    endif
    return 128.0
endfunction

function CEN_Place takes nothing returns string
    return I2S(R2I(GetUnitX(cen_u[0]) - cen_x)) + "," + I2S(R2I(GetUnitY(cen_u[0]) - cen_y))
endfunction

function CEN_Make takes real dx, real dy returns nothing
    set cen_u[cen_n] = CreateUnit(Player(0), 'hfoo', cen_x + dx, cen_y + dy, 180.0)
    call SetUnitAcquireRange(cen_u[cen_n], 0.0)
    set cen_n = cen_n + 1
endfunction

function CEN_Open takes nothing returns nothing
    local string c = cen_name[cen_i]
    local integer k = 0
    set cen_n = 0
    set cen_last = -1
    set cen_trail = ""
    set cen_foe = CreateUnit(Player(1), 'hfoo', cen_x, cen_y, 0.0)
    if c == "aside" then
        call SetUnitX(cen_foe, cen_x - 80.0)
    endif
    call PauseUnit(cen_foe, true)
    if c != "later" then
        call CEN_Room(CEN_Half(), false)
    endif
    if c == "near" then
        call CEN_Make(250.0, 16.0)
    else
        call CEN_Make(560.0, 40.0)
    endif
    if c == "three" then
        call CEN_Make(560.0, 140.0)
        call CEN_Make(560.0, -60.0)
    endif
    if c == "idle" then
        call SetUnitAcquireRange(cen_u[0], 800.0)
    elseif c == "idle500" then
        call SetUnitX(cen_u[0], cen_x + 400.0)
        call SetUnitAcquireRange(cen_u[0], 500.0)
    elseif c == "amove" then
        call SetUnitAcquireRange(cen_u[0], 500.0)
        call IssuePointOrder(cen_u[0], "attack", cen_x - 560.0, cen_y + 40.0)
    elseif c == "patrol" then
        call SetUnitAcquireRange(cen_u[0], 500.0)
        call IssuePointOrder(cen_u[0], "patrol", cen_x - 560.0, cen_y + 40.0)
    elseif c == "smart" then
        call IssueTargetOrder(cen_u[0], "smart", cen_foe)
    else
        loop
            exitwhen k == cen_n
            call IssueTargetOrder(cen_u[k], "attack", cen_foe)
            set k = k + 1
        endloop
    endif
endfunction

function CEN_Tidy takes nothing returns nothing
    local integer k = 0
    call Preload("PROBE " + cen_name[cen_i] + " trail" + cen_trail)
    loop
        exitwhen k == cen_n
        if k > 0 then
            call Preload("PROBE " + cen_name[cen_i] + " other " + I2S(k) + " at " + I2S(R2I(GetUnitX(cen_u[k]) - cen_x)) + "," + I2S(R2I(GetUnitY(cen_u[k]) - cen_y)) + " order " + I2S(GetUnitCurrentOrder(cen_u[k])))
        endif
        call RemoveUnit(cen_u[k])
        set k = k + 1
    endloop
    call RemoveUnit(cen_foe)
    call CEN_Room(CEN_Half(), true)
endfunction

function CEN_Beat takes nothing returns nothing
    local integer order
    if cen_step == 0 then
        if cen_i == cen_count then
            call PauseTimer(cen_t)
            call CEN_End()
            return
        endif
        call CEN_Open()
    elseif cen_step == 10 and cen_name[cen_i] == "later" then
        call CEN_Room(CEN_Half(), false)
    endif
    if cen_step < 120 then
        set order = GetUnitCurrentOrder(cen_u[0])
        if order != cen_last then
            call Preload("PROBE " + cen_name[cen_i] + " " + R2S(cen_step * 0.1) + " s order " + I2S(order) + " at " + CEN_Place())
            set cen_last = order
        endif
        if ModuloInteger(cen_step, 5) == 0 then
            set cen_trail = cen_trail + " " + CEN_Place()
        endif
    elseif cen_step == 120 then
        call CEN_Tidy()
    elseif cen_step == 125 then
        set cen_i = cen_i + 1
        set cen_step = -1
    endif
    set cen_step = cen_step + 1
endfunction

function CEN_Case takes string c returns nothing
    set cen_name[cen_count] = c
    set cen_count = cen_count + 1
endfunction

function CEN_Run takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call CEN_Case("attack")
    call CEN_Case("smart")
    call CEN_Case("near")
    call CEN_Case("three")
    call CEN_Case("later")
    call CEN_Case("tight")
    call CEN_Case("aside")
    call CEN_Case("idle")
    call CEN_Case("idle500")
    call CEN_Case("amove")
    call CEN_Case("patrol")
    set cen_t = CreateTimer()
    call TimerStart(cen_t, 0.1, true, function CEN_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CEN_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CEN_Run)
endfunction
