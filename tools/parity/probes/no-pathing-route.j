//===========================================================================
// PROBE (#2939): the way a unit without pathing takes. Twelve units stand 1700 by 1400 apart on a flat map, each with a
// wall of trees, towers or cells half way to its goal, and get one move order east at 1 s. 'h000' is a Footman type and
// 'h001' a Gryphon type without a movement type, "unpathed" a stock Footman after SetUnitPathing(u, false).
// "NP <wall>, <distance> x off" rows after 6.5 s: the place past the wall and the farthest it left the straight line.
// The map is maptool's (docs/games/warcraft-3/empty-unit-fields.md has the commands):
//   maptool -newmap ... -save flat.w3x
//   maptool -objects flat.w3x ... -new hfoo -new hgry -obj "h000.umvt=" -obj "h001.umvt=" -save types.w3x
//   maptool -script types.w3x ... -j tools/parity/probes/no-pathing-route.j -save route.w3x
// Run: tools/oww.py retail route.w3x --timeout 150 --result no-pathing-route.txt
//===========================================================================
globals
    unit array np_u
    string array np_name
    real array np_gap
    real array np_off
    integer np_n = 0
    integer np_t = 0
endglobals

function NP_X takes integer n returns real
    return -1700.0 + 1700.0 * ModuloInteger(n, 3)
endfunction

function NP_Y takes integer n returns real
    return -2100.0 + 1400.0 * (n / 3)
endfunction

function NP_Trees takes integer deep, integer n, real gap returns nothing
    local integer x = 0
    local integer y
    loop
        exitwhen x >= deep
        set y = 0
        loop
            exitwhen y >= n
            call CreateDestructable('LTlt', NP_X(np_n) - 64.0 * (deep - 1) + 128.0 * x, NP_Y(np_n) - gap * (n - 1) / 2.0 + gap * y, 270.0, 1.0, 0)
            set y = y + 1
        endloop
        set x = x + 1
    endloop
endfunction

function NP_Cells takes pathingtype t, integer half returns nothing
    local integer i = -half
    loop
        exitwhen i > half
        call SetTerrainPathable(NP_X(np_n), NP_Y(np_n) + 32.0 * i, t, false)
        call SetTerrainPathable(NP_X(np_n) + 32.0, NP_Y(np_n) + 32.0 * i, t, false)
        set i = i + 1
    endloop
endfunction

function NP_Towers takes integer n returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call CreateUnit(Player(0), 'hgtw', NP_X(np_n), NP_Y(np_n) - 64.0 * (n - 1) + 128.0 * i, 270.0)
        set i = i + 1
    endloop
endfunction

function NP_New takes string name, integer id, real gap returns nothing
    set np_name[np_n] = name
    set np_u[np_n] = CreateUnit(Player(0), id, NP_X(np_n) - gap, NP_Y(np_n), 0.0)
    set np_gap[np_n] = gap
    set np_n = np_n + 1
endfunction

function NP_Tick takes nothing returns nothing
    local integer i = 0
    local string row = "NP"
    set np_t = np_t + 1
    loop
        exitwhen i >= np_n
        if np_t == 10 then
            call IssuePointOrder(np_u[i], "move", NP_X(i) + np_gap[i], NP_Y(i))
        elseif np_t > 10 then
            set np_off[i] = RMaxBJ(np_off[i], RAbsBJ(GetUnitY(np_u[i]) - NP_Y(i)))
        endif
        if np_t == 75 then
            call Preload("NP " + np_name[i] + " x " + R2SW(GetUnitX(np_u[i]) - NP_X(i), 1, 0) + " off " + R2SW(np_off[i], 1, 1))
        endif
        set i = i + 1
    endloop
    if np_t == 75 then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("no-pathing-route.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call NP_Trees(1, 5, 64.0)
    call NP_New("5 trees 64 apart, 320", 'h000', 160.0)
    call NP_Trees(1, 5, 64.0)
    call NP_New("5 trees 64 apart, 1300", 'h000', 650.0)
    call NP_Trees(1, 8, 128.0)
    call NP_New("8 trees 128 apart, 320", 'h000', 160.0)
    call NP_Trees(1, 16, 64.0)
    call NP_New("16 trees 64 apart, 320", 'h000', 160.0)
    call NP_Cells(PATHING_TYPE_WALKABILITY, 14)
    call NP_New("29 unwalkable cells, 1300", 'h000', 650.0)
    call NP_Cells(PATHING_TYPE_FLYABILITY, 14)
    call NP_New("29 unflyable cells, 1300", 'h000', 650.0)
    call NP_Towers(7)
    call NP_New("7 towers, 1300", 'h000', 650.0)
    call NP_Towers(3)
    call NP_New("3 towers, 1300", 'hfoo', 650.0)
    call SetUnitPathing(np_u[np_n - 1], false)
    call NP_Trees(1, 1, 64.0)
    call NP_New("1 tree, 1300", 'h000', 650.0)
    call NP_Cells(PATHING_TYPE_WALKABILITY, 4)
    call NP_New("9 unwalkable cells, 1300", 'h000', 650.0)
    call NP_New("nothing, 1300", 'h000', 650.0)
    call NP_Trees(1, 5, 64.0)
    call NP_New("5 trees unpathed, 1300", 'hfoo', 650.0)
    call SetUnitPathing(np_u[np_n - 1], false)
    call TimerStart(CreateTimer(), 0.1, true, function NP_Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 512.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_COMPUTER)
    call InitGenericPlayerSlots()
endfunction
