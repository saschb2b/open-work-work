//===========================================================================
// PROBE (#3139): walking to a building whose nearest free ground is a closed pocket, as the rocks south of (4)LostTemple's
// west shelf make beside a Farm. The building stands at (-1024, 0); the ground south of it is two cells deep and shut in,
// and walls four cells wide reach half way up its sides.
// "ring": a paused unit in a closed room of 4x4 cells with walls two cells thick. The walker starts 560 to the east (or
// "w", 560 to the west) and gets the order; the row holds his place from the target's centre after 2, 4 and 8 s, his
// order then, what came of it (the target's lost life, or 1 for the walker being gone) and his own life.
//
// globals
//     string array cp_who
//     string array cp_order
//     string array cp_what
//     string array cp_wall
//     integer array cp_side
//     integer array cp_owner
//     integer cp_n = 0
//     integer cp_at = -1
//     integer cp_tick = 0
//     unit cp_unit = null
//     unit cp_foe = null
//     string cp_log = ""
//     real cp_life = 0.0
//     real cp_x = -1024.0
//     real cp_y = 0.0
// endglobals
//===========================================================================
function CP_Add takes string who, string order, string what, string wall, integer owner, integer side returns nothing
    set cp_who[cp_n] = who
    set cp_order[cp_n] = order
    set cp_what[cp_n] = what
    set cp_wall[cp_n] = wall
    set cp_owner[cp_n] = owner
    set cp_side[cp_n] = side
    set cp_n = cp_n + 1
endfunction

function CP_Cells takes real x0, real y0, real x1, real y1, boolean open returns nothing
    local real x
    local real y = y0 + 16.0
    loop
        exitwhen y > y1
        set x = x0 + 16.0
        loop
            exitwhen x > x1
            call SetTerrainPathable(cp_x + x, cp_y + y, PATHING_TYPE_WALKABILITY, open)
            set x = x + 32.0
        endloop
        set y = y + 32.0
    endloop
endfunction

// So that every building stands where the row puts it.
function CP_Buildable takes real x0, real y0, real x1, real y1 returns nothing
    local real x
    local real y = y0 + 16.0
    loop
        exitwhen y > y1
        set x = x0 + 16.0
        loop
            exitwhen x > x1
            call SetTerrainPathable(cp_x + x, cp_y + y, PATHING_TYPE_BUILDABILITY, true)
            set x = x + 32.0
        endloop
        set y = y + 32.0
    endloop
endfunction

function CP_Wall takes string wall, real h, boolean open returns nothing
    if wall == "pocket" then
        call CP_Cells(-h - 64.0, -h - 128.0, h + 64.0, -h - 64.0, open)
        call CP_Cells(-h - 128.0, -h - 64.0, -h, 0.0, open)
        call CP_Cells(h, -h - 64.0, h + 128.0, 0.0, open)
    elseif wall == "ring" then
        call CP_Cells(-128.0, -128.0, 128.0, -64.0, open)
        call CP_Cells(-128.0, 64.0, 128.0, 128.0, open)
        call CP_Cells(-128.0, -64.0, -64.0, 64.0, open)
        call CP_Cells(64.0, -64.0, 128.0, 64.0, open)
    endif
endfunction

function CP_Half takes string what returns real
    if what == "farm" or what == "orcburrow" then
        return 64.0
    endif
    return 128.0
endfunction

function CP_RemoveTree takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function CP_RemoveUnit takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CP_Place takes nothing returns string
    return I2S(R2I(GetUnitX(cp_unit) - GetUnitX(cp_foe))) + "," + I2S(R2I(GetUnitY(cp_unit) - GetUnitY(cp_foe)))
endfunction

function CP_Open takes nothing returns nothing
    local real dx = 560.0
    if cp_side[cp_at] < 0 then
        set dx = -560.0
    endif
    set cp_log = ""
    if cp_what[cp_at] == "goldmine" then
        set cp_foe = CreateUnit(Player(15), 'ngol', cp_x, cp_y, 270.0)
        call SetResourceAmount(cp_foe, 10000)
    else
        set cp_foe = CreateUnit(Player(cp_owner[cp_at]), UnitId(cp_what[cp_at]), cp_x, cp_y, 270.0)
    endif
    if cp_owner[cp_at] == 1 then
        call PauseUnit(cp_foe, true)
    endif
    if cp_order[cp_at] == "repair" then
        call SetUnitState(cp_foe, UNIT_STATE_LIFE, 100.0)
    endif
    call CP_Wall(cp_wall[cp_at], CP_Half(cp_what[cp_at]), false)
    set cp_unit = CreateUnit(Player(0), UnitId(cp_who[cp_at]), cp_x + dx, cp_y + 40.0, 180.0)
    call SetUnitAcquireRange(cp_unit, 0.0)
    set cp_life = GetUnitState(cp_foe, UNIT_STATE_LIFE)
    if cp_order[cp_at] == "militia" then
        if not IssueImmediateOrder(cp_unit, "militia") then
            set cp_log = " refused"
        endif
    elseif cp_order[cp_at] == "idle" then
        call SetUnitAcquireRange(cp_unit, 800.0)
    elseif not IssueTargetOrder(cp_unit, cp_order[cp_at], cp_foe) then
        set cp_log = " refused"
    endif
endfunction

function CP_Close takes nothing returns nothing
    local string hit = "0"
    if GetUnitState(cp_foe, UNIT_STATE_LIFE) < cp_life then
        set hit = "hurt"
    elseif GetUnitState(cp_foe, UNIT_STATE_LIFE) > cp_life + 5.0 then
        set hit = "healed"
    elseif IsUnitHidden(cp_unit) or IsUnitLoaded(cp_unit) then
        set hit = "in"
    endif
    call Preload("PROBE " + I2S(cp_at) + " " + cp_who[cp_at] + " " + cp_order[cp_at] + " " + cp_what[cp_at] + " " + cp_wall[cp_at] + " owner=" + I2S(cp_owner[cp_at]) + " side=" + I2S(cp_side[cp_at]) + " foe=" + I2S(R2I(GetUnitX(cp_foe) - cp_x)) + "," + I2S(R2I(GetUnitY(cp_foe) - cp_y)) + cp_log + " order=" + I2S(GetUnitCurrentOrder(cp_unit)) + " " + hit)
    call CP_Wall(cp_wall[cp_at], CP_Half(cp_what[cp_at]), true)
    call RemoveUnit(cp_unit)
    call RemoveUnit(cp_foe)
endfunction

function CP_Tick takes nothing returns nothing
    set cp_tick = cp_tick + 1
    if cp_tick == 1 then
        set cp_at = cp_at + 1
        if cp_at >= cp_n then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("chase-pocket.txt")
            return
        endif
        call CP_Open()
    elseif cp_tick == 3 or cp_tick == 5 or cp_tick == 9 then
        set cp_log = cp_log + " " + CP_Place()
    elseif cp_tick == 10 then
        call CP_Close()
        set cp_tick = 0
    endif
endfunction

function CP_Start takes nothing returns nothing
    local group g = CreateGroup()
    local rect r = Rect(cp_x - 900.0, cp_y - 700.0, cp_x + 900.0, cp_y + 700.0)
    call EnumDestructablesInRect(r, null, function CP_RemoveTree)
    call GroupEnumUnitsInRect(g, r, null)
    call ForGroup(g, function CP_RemoveUnit)
    call CP_Cells(-800.0, -608.0, 800.0, 608.0, true)
    call CP_Buildable(-800.0, -608.0, 800.0, 608.0)
    call TimerStart(GetExpiredTimer(), 1.0, true, function CP_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call CP_Add("footman", "attack", "farm", "pocket", 1, 1)
    call CP_Add("footman", "attack", "farm", "pocket", 1, -1)
    call CP_Add("footman", "smart", "farm", "pocket", 1, 1)
    call CP_Add("footman", "move", "farm", "pocket", 1, 1)
    call CP_Add("footman", "move", "farm", "none", 1, 1)
    call CP_Add("footman", "attack", "barracks", "pocket", 1, 1)
    call CP_Add("knight", "attack", "farm", "pocket", 1, 1)
    call CP_Add("peasant", "repair", "farm", "pocket", 0, 1)
    call CP_Add("peasant", "repair", "barracks", "pocket", 0, 1)
    call CP_Add("peasant", "harvest", "goldmine", "pocket", 15, 1)
    call CP_Add("peon", "smart", "orcburrow", "pocket", 0, 1)
    call CP_Add("peasant", "militia", "townhall", "pocket", 0, 1)
    call CP_Add("acolyte", "unsummon", "ziggurat", "pocket", 0, 1)
    call CP_Add("footman", "attack", "footman", "ring", 1, 1)
    call CP_Add("footman", "smart", "footman", "ring", 1, 1)
    call CP_Add("footman", "move", "footman", "ring", 1, 1)
    call CP_Add("footman", "attackonce", "footman", "ring", 1, -1)
    call CP_Add("rifleman", "attack", "footman", "ring", 1, 1)
    call CP_Add("footman", "idle", "footman", "ring", 1, 1)
    call TimerStart(CreateTimer(), 0.5, false, function CP_Start)
endfunction
