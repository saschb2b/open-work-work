// SCENE for input-probe.py (native side): units die all over the map, stop by stop, so that blood lies on every cliff.
// "ALL STOPS" after 150 s means that no stain crashed the renderer, as the first turned ones did (#3151).
// globals
//     integer bl_at = 0
//     group bl_g = CreateGroup()
// endglobals
function Scene_Stage takes nothing returns nothing
endfunction

function Bl_Kill takes nothing returns nothing
    call KillUnit(GetEnumUnit())
endfunction

function Bl_Next takes nothing returns nothing
    local real x
    local real y
    local integer i = 0
    if bl_at == 100 then
        call IP_Row("ALL STOPS")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set x = -6300.0 + 1400.0 * ModuloInteger(bl_at, 10)
    set y = -6300.0 + 1400.0 * (bl_at / 10)
    set bl_at = bl_at + 1
    call SetCameraPosition(x, y)
    call IP_Clean()
    loop
        exitwhen i == 48
        set i = i + 1
        call GroupAddUnit(bl_g, CreateUnit(Player(0), 'hfoo', x - 900.0 + 260.0 * ModuloInteger(i, 8), y - 600.0 + 240.0 * (i / 8), 47.0 * i))
    endloop
    call ForGroup(bl_g, function Bl_Kill)
    call GroupClear(bl_g)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(900.0)
    call TimerStart(CreateTimer(), 1.5, true, function Bl_Next)
endfunction
