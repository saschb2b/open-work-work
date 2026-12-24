// Trees that fall while units are on their way: does anybody stop for them? Our units that followed a route field did, at each
// tree and each building anywhere on the map (#3397). A Footman walks from each of Lost Temple's four start locations to the next
// one, far beyond sight. For 8 s nothing else happens, then for 8 s a tree of the map falls every half a second, the last ones of
// the list, which stand on nobody's way.
// Lines: "PROBE <i> calm <d>" and "PROBE <i> trees <d>" with the way Footman i has covered in each 8 s, and
// "PROBE <i> stops <n> <m>" with how many tenths of a second it stood still in each.
// `python3 tools/oww.py parity route-trees --stock "Maps/FrozenThrone/(4)LostTemple.w3x" --record`.
// See docs/games/warcraft-3/pathfinding.md.
// globals
// unit array rt_man
// real array rt_x
// real array rt_y
// real array rt_way
// integer array rt_stood
// destructable array rt_tree
// integer rt_trees = 0
// integer rt_tick = 0
// endglobals

function Trees_List takes nothing returns nothing
    set rt_tree[rt_trees] = GetEnumDestructable()
    set rt_trees = rt_trees + 1
endfunction

function Trees_Look takes nothing returns nothing
    local integer i = 0
    local integer part = 0
    local real way
    set rt_tick = rt_tick + 1
    if rt_tick > 100 then
        set part = 4
    endif
    loop
        exitwhen i == 4
        set way = SquareRoot((GetUnitX(rt_man[i]) - rt_x[i]) * (GetUnitX(rt_man[i]) - rt_x[i]) + (GetUnitY(rt_man[i]) - rt_y[i]) * (GetUnitY(rt_man[i]) - rt_y[i]))
        set rt_x[i] = GetUnitX(rt_man[i])
        set rt_y[i] = GetUnitY(rt_man[i])
        if rt_tick > 20 then
            set rt_way[i + part] = rt_way[i + part] + way
            if way < 1.0 then
                set rt_stood[i + part] = rt_stood[i + part] + 1
            endif
        endif
        set i = i + 1
    endloop
    if rt_tick >= 100 and rt_tick < 180 and rt_tick / 5 * 5 == rt_tick then
        set rt_trees = rt_trees - 1
        call KillDestructable(rt_tree[rt_trees])
    endif
    if rt_tick == 180 then
        set i = 0
        loop
            exitwhen i == 4
            call Preload("PROBE " + I2S(i) + " calm " + I2S(R2I(rt_way[i])))
            call Preload("PROBE " + I2S(i) + " trees " + I2S(R2I(rt_way[i + 4])))
            call Preload("PROBE " + I2S(i) + " stops " + I2S(rt_stood[i]) + " " + I2S(rt_stood[i + 4]))
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("route-trees.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Trees_Go takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    call EnumDestructablesInRect(GetWorldBounds(), null, function Trees_List)
    loop
        exitwhen i == 4
        set rt_man[i] = CreateUnit(Player(0), 'hfoo', GetStartLocationX(i), GetStartLocationY(i), 0.0)
        set rt_x[i] = GetUnitX(rt_man[i])
        set rt_y[i] = GetUnitY(rt_man[i])
        call IssuePointOrder(rt_man[i], "move", GetStartLocationX((i + 1) - (i + 1) / 4 * 4), GetStartLocationY((i + 1) - (i + 1) / 4 * 4))
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.1, true, function Trees_Look)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function Trees_Go)
endfunction
