//===========================================================================
// PROBE (#3139): which side and which row of a building a walker from off its axis goes to. Clear ground, the building
// at (-1024, 0), four walkers of Player 0 at once from far apart starts, one scene each 6 s. Rows: each walker's start and
// end from the building's middle.
//
// globals
//     string array bf_who
//     string array bf_order
//     string array bf_what
//     integer array bf_set
//     integer bf_n = 0
//     integer bf_at = -1
//     unit bf_foe = null
//     unit array bf_unit
//     real bf_x = -1024.0
//     real bf_y = 0.0
//     real array bf_sx
//     real array bf_sy
// endglobals
//===========================================================================
function BF_Add takes string who, string order, string what, integer starts returns nothing
    set bf_who[bf_n] = who
    set bf_order[bf_n] = order
    set bf_what[bf_n] = what
    set bf_set[bf_n] = starts
    set bf_n = bf_n + 1
endfunction

function BF_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BF_RemoveTree takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function BF_Clear takes nothing returns nothing
    local real x
    local real y = -800.0 + 16.0
    loop
        exitwhen y > 800.0
        set x = -800.0 + 16.0
        loop
            exitwhen x > 800.0
            call SetTerrainPathable(bf_x + x, bf_y + y, PATHING_TYPE_WALKABILITY, true)
            call SetTerrainPathable(bf_x + x, bf_y + y, PATHING_TYPE_BUILDABILITY, true)
            set x = x + 32.0
        endloop
        set y = y + 32.0
    endloop
endfunction

function BF_Next takes nothing returns nothing
    local integer i = 0
    local integer k
    local string s
    if bf_at >= 0 then
        set s = "PROBE " + bf_who[bf_at] + " " + bf_order[bf_at] + " " + bf_what[bf_at]
        loop
            exitwhen i > 3
            set k = 4 * bf_set[bf_at] + i
            set s = s + " | " + I2S(R2I(bf_sx[k])) + "," + I2S(R2I(bf_sy[k])) + " > " + I2S(R2I(GetUnitX(bf_unit[i]) - GetUnitX(bf_foe))) + "," + I2S(R2I(GetUnitY(bf_unit[i]) - GetUnitY(bf_foe)))
            call RemoveUnit(bf_unit[i])
            set i = i + 1
        endloop
        call Preload(s)
        call RemoveUnit(bf_foe)
    endif
    set bf_at = bf_at + 1
    if bf_at >= bf_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("building-face.txt")
        return
    endif
    set bf_foe = CreateUnit(Player(1), UnitId(bf_what[bf_at]), bf_x, bf_y, 270.0)
    call PauseUnit(bf_foe, true)
    call SetUnitInvulnerable(bf_foe, false)
    call SetWidgetLife(bf_foe, 500.0)
    set i = 0
    loop
        exitwhen i > 3
        set k = 4 * bf_set[bf_at] + i
        set bf_unit[i] = CreateUnit(Player(0), UnitId(bf_who[bf_at]), bf_x + bf_sx[k], bf_y + bf_sy[k], bj_RADTODEG * Atan2(-bf_sy[k], -bf_sx[k]))
        call SetUnitAcquireRange(bf_unit[i], 0.0)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 3
        call IssueTargetOrder(bf_unit[i], bf_order[bf_at], bf_foe)
        set i = i + 1
    endloop
endfunction

function BF_Start takes nothing returns nothing
    local group g = CreateGroup()
    local rect r = Rect(bf_x - 900.0, bf_y - 900.0, bf_x + 900.0, bf_y + 900.0)
    call EnumDestructablesInRect(r, null, function BF_RemoveTree)
    call GroupEnumUnitsInRect(g, r, null)
    call ForGroup(g, function BF_Remove)
    call BF_Clear()
    call BF_Next()
    call TimerStart(GetExpiredTimer(), 6.0, true, function BF_Next)
endfunction

function BF_From takes integer k, real x, real y returns nothing
    set bf_sx[k] = x
    set bf_sy[k] = y
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call BF_From(0, 600.0, 200.0)
    call BF_From(1, -600.0, 100.0)
    call BF_From(2, 100.0, 600.0)
    call BF_From(3, -200.0, -600.0)
    call BF_From(4, 600.0, -300.0)
    call BF_From(5, -600.0, -450.0)
    call BF_From(6, -300.0, 600.0)
    call BF_From(7, 20.0, -600.0)
    call BF_Add("footman", "move", "farm", 0)
    call BF_Add("footman", "move", "farm", 1)
    call BF_Add("footman", "attack", "farm", 0)
    call BF_Add("footman", "attack", "farm", 1)
    call BF_Add("footman", "move", "townhall", 0)
    call BF_Add("footman", "attack", "townhall", 0)
    call BF_Add("footman", "attack", "townhall", 1)
    call BF_Add("knight", "attack", "barracks", 0)
    call BF_Add("knight", "move", "barracks", 1)
    call BF_Add("rifleman", "attack", "farm", 0)
    call TimerStart(CreateTimer(), 0.5, false, function BF_Start)
endfunction
