// PROBE (#3092): where Blight cannot be laid. Corners all over the map, 448 apart, each with the 5x5 corners round it
// clear and on one cliff level or not, get SetBlightPoint once.
//   PROBE at <n> <x> <y> <ground type> cliff=<level> same=<of the 9 corners round it, those on its cliff level>
//             path=<walk, fly, build, peon, blight, float, amphibious: 1 = the way is open there> before=<0|1 blighted>
//             now=<IsPointBlighted right after SetBlightPoint> later=<0.1 s later> ground=<the type 0.1 s later>
//             near=<the four points 32 off the corner, north-east, north-west, south-west, south-east, blighted 0.1 s later>
// Run: tools/oww.py parity blight-refused --ensure --timeout 300
//
// globals
//     integer brf_n = 0
//     integer brf_step = 0
//     real brf_row = 0.0
//     real array brf_x
//     real array brf_y
//     string array brf_s
//     string brf_table = "0123456789:;<=>?~ABCDEFGHIJKLMNOPQRSTUVWXYZ[/]^_`abcdefghijklmnopqrstuvwxyz"
// endglobals

function BRF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BRF_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function BRF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("blight-refused.txt")
endfunction

function BRF_Code takes integer id returns string
    local string s = ""
    local integer c
    loop
        exitwhen id <= 0
        set c = ModuloInteger(id, 256) - 48
        set s = SubString(brf_table, c, c + 1) + s
        set id = id / 256
    endloop
    return s
endfunction

function BRF_Bit takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function BRF_Path takes real x, real y returns string
    local string s = BRF_Bit(not IsTerrainPathable(x, y, PATHING_TYPE_WALKABILITY))
    set s = s + BRF_Bit(not IsTerrainPathable(x, y, PATHING_TYPE_FLYABILITY))
    set s = s + BRF_Bit(not IsTerrainPathable(x, y, PATHING_TYPE_BUILDABILITY))
    set s = s + BRF_Bit(not IsTerrainPathable(x, y, PATHING_TYPE_PEONHARVESTPATHING))
    set s = s + BRF_Bit(not IsTerrainPathable(x, y, PATHING_TYPE_BLIGHTPATHING))
    set s = s + BRF_Bit(not IsTerrainPathable(x, y, PATHING_TYPE_FLOATABILITY))
    return s + BRF_Bit(not IsTerrainPathable(x, y, PATHING_TYPE_AMPHIBIOUSPATHING))
endfunction

function BRF_Same takes real x, real y returns integer
    local integer i = 0
    local integer n = 0
    loop
        exitwhen i == 9
        if GetTerrainCliffLevel(x + 128.0 * (ModuloInteger(i, 3) - 1), y + 128.0 * (i / 3 - 1)) == GetTerrainCliffLevel(x, y) then
            set n = n + 1
        endif
        set i = i + 1
    endloop
    return n
endfunction

function BRF_Site takes real x, real y returns nothing
    set brf_x[brf_n] = x
    set brf_y[brf_n] = y
    set brf_s[brf_n] = I2S(R2I(x)) + " " + I2S(R2I(y)) + " " + BRF_Code(GetTerrainType(x, y)) + " cliff=" + I2S(GetTerrainCliffLevel(x, y)) + " same=" + I2S(BRF_Same(x, y)) + " path=" + BRF_Path(x, y) + " before=" + BRF_Bit(IsPointBlighted(x, y))
    call SetBlightPoint(Player(0), x, y, true)
    set brf_s[brf_n] = brf_s[brf_n] + " now=" + BRF_Bit(IsPointBlighted(x, y))
    set brf_n = brf_n + 1
endfunction

function BRF_Row takes nothing returns nothing
    local real x = I2R(R2I(GetRectMinX(bj_mapInitialPlayableArea) / 128.0)) * 128.0 + 64.0 * 2.0
    loop
        exitwhen x > GetRectMaxX(bj_mapInitialPlayableArea) - 128.0
        call BRF_Site(x, brf_row)
        set x = x + 512.0
    endloop
endfunction

function BRF_Tell takes nothing returns nothing
    local integer i = brf_step
    local real x
    local real y
    loop
        exitwhen i == brf_n or i == brf_step + 40
        set x = brf_x[i]
        set y = brf_y[i]
        call Preload("PROBE at " + I2S(i) + " " + brf_s[i] + " later=" + BRF_Bit(IsPointBlighted(x, y)) + " ground=" + BRF_Code(GetTerrainType(x, y)) + " near=" + BRF_Bit(IsPointBlighted(x + 32.0, y + 32.0)) + BRF_Bit(IsPointBlighted(x - 32.0, y + 32.0)) + BRF_Bit(IsPointBlighted(x - 32.0, y - 32.0)) + BRF_Bit(IsPointBlighted(x + 32.0, y - 32.0)))
        set i = i + 1
    endloop
    set brf_step = i
    if i == brf_n then
        call PauseTimer(GetExpiredTimer())
        call BRF_End()
    endif
endfunction

function BRF_Run takes nothing returns nothing
    set brf_row = I2R(R2I(GetRectMinY(bj_mapInitialPlayableArea) / 128.0)) * 128.0 + 128.0
    loop
        exitwhen brf_row > GetRectMaxY(bj_mapInitialPlayableArea) - 128.0
        call ExecuteFunc("BRF_Row")
        set brf_row = brf_row + 512.0
    endloop
    call TimerStart(CreateTimer(), 0.1, true, function BRF_Tell)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function BRF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function BRF_Run)
endfunction
