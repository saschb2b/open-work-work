// PROBE (#3159): which cell beside a building a walker goes to, by the row or column it starts in. Clear ground, a paused
// enemy building, four Footmen at once 600 to its east, west, north and south, each moved sideways by d. Each is ordered to
// the building with "move" and stops in the cell its way ends at.
//   hhou  4x4 solid cells    hbar  8x8    htow  12x12
//   +     the building stands 64 to the east and north, half a tile on
// Rows: the end of each of the four from the building's middle, in units.
// Run: tools/oww.py parity building-rows --ensure --timeout 600
//
// globals
//     integer brw_scene = -1
//     integer brw_step = 0
//     unit brw_foe = null
//     unit array brw_u
//     timer brw_t = null
//     real brw_x = -1024.0
//     real brw_y = 0.0
// endglobals

function BRW_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BRW_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function BRW_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("building-rows.txt")
endfunction

function BRW_What takes integer i returns integer
    if i == 0 or i == 3 then
        return 'hhou'
    elseif i == 1 then
        return 'hbar'
    endif
    return 'htow'
endfunction

function BRW_Clear2 takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function BRW_Gone takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BRW_Ground takes nothing returns nothing
    local real x
    local real y = -784.0
    loop
        exitwhen y > 800.0
        set x = -784.0
        loop
            exitwhen x > 800.0
            call SetTerrainPathable(brw_x + x, brw_y + y, PATHING_TYPE_WALKABILITY, true)
            call SetTerrainPathable(brw_x + x, brw_y + y, PATHING_TYPE_BUILDABILITY, true)
            set x = x + 32.0
        endloop
        set y = y + 32.0
    endloop
endfunction

function BRW_Make takes integer i, real dx, real dy returns nothing
    set brw_u[i] = CreateUnit(Player(0), 'hfoo', brw_x + dx, brw_y + dy, bj_RADTODEG * Atan2(-dy, -dx))
    call SetUnitAcquireRange(brw_u[i], 0.0)
endfunction

function BRW_Open takes nothing returns nothing
    local integer b = brw_scene / 15
    local real d = -432.0 + 64.0 * ModuloInteger(brw_scene, 15)
    local integer i = 0
    if brw_scene == 45 then
        set brw_x = brw_x + 64.0
        set brw_y = brw_y + 64.0
    endif
    set brw_foe = CreateUnit(Player(1), BRW_What(b), brw_x, brw_y, 270.0)
    call PauseUnit(brw_foe, true)
    call BRW_Make(0, 592.0, d)
    call BRW_Make(1, -592.0, d)
    call BRW_Make(2, d, 592.0)
    call BRW_Make(3, d, -592.0)
    loop
        exitwhen i > 3
        call IssueTargetOrder(brw_u[i], "move", brw_foe)
        set i = i + 1
    endloop
endfunction

function BRW_Tidy takes nothing returns nothing
    local integer i = 0
    local string s = "PROBE " + I2S(brw_scene) + " " + SubString("hhouhbarhtowhho+hto+", (brw_scene / 15) * 4, (brw_scene / 15) * 4 + 4) + " d=" + I2S(-432 + 64 * ModuloInteger(brw_scene, 15)) + " foe=" + I2S(R2I(GetUnitX(brw_foe))) + "," + I2S(R2I(GetUnitY(brw_foe)))
    loop
        exitwhen i > 3
        set s = s + " " + SubString("EWNS", i, i + 1) + " " + I2S(R2I(GetUnitX(brw_u[i]) - GetUnitX(brw_foe))) + "," + I2S(R2I(GetUnitY(brw_u[i]) - GetUnitY(brw_foe)))
        call RemoveUnit(brw_u[i])
        set i = i + 1
    endloop
    call RemoveUnit(brw_foe)
    call Preload(s)
endfunction

function BRW_Beat takes nothing returns nothing
    set brw_step = brw_step + 1
    if brw_step == 1 then
        set brw_scene = brw_scene + 1
        if brw_scene == 75 then
            call PauseTimer(brw_t)
            call BRW_End()
            return
        endif
        call BRW_Open()
    elseif brw_step == 9 then
        call BRW_Tidy()
        set brw_step = 0
    endif
endfunction

function BRW_Run takes nothing returns nothing
    local group g = CreateGroup()
    local rect r = Rect(brw_x - 900.0, brw_y - 900.0, brw_x + 900.0, brw_y + 900.0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call EnumDestructablesInRect(r, null, function BRW_Clear2)
    call GroupEnumUnitsInRect(g, r, null)
    call ForGroup(g, function BRW_Gone)
    call BRW_Ground()
    set brw_t = CreateTimer()
    call TimerStart(brw_t, 0.5, true, function BRW_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function BRW_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function BRW_Run)
endfunction
