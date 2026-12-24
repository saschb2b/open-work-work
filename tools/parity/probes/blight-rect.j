// PROBE (#3092): which 128-unit tiles SetBlightRect turns, on flat ground at (0, 0): eleven rectangles laid on clear
// ground and three cleared out of Blight, one after the other. The tiles' middles are read right after.
//   PROBE rect <n> <laid|cleared> <min x> <min y> <max x> <max y>
//   PROBE rect <n> row <tile row, 0 = north of world 0> <the tiles -6 to 5 of it from the west, 1 = blighted>
// Run: tools/oww.py parity blight-rect --ensure --timeout 200 --stock build/parity/plain.w3x
//
// globals
//     integer bre_n = 0
// endglobals

function BRE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function BRE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function BRE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("blight-rect.txt")
endfunction

function BRE_Read takes nothing returns nothing
    local integer j = 5
    local integer i
    local string s
    loop
        exitwhen j < -6
        set s = ""
        set i = -6
        loop
            exitwhen i > 5
            if IsPointBlighted(128.0 * i + 64.0, 128.0 * j + 64.0) then
                set s = s + "1"
            else
                set s = s + "0"
            endif
            set i = i + 1
        endloop
        call Preload("PROBE rect " + I2S(bre_n) + " row " + I2S(j) + " " + s)
        set j = j - 1
    endloop
endfunction

function BRE_Rect takes real x0, real y0, real x1, real y1, boolean add returns nothing
    local rect r = Rect(x0, y0, x1, y1)
    local string s = "cleared"
    if add then
        set s = "laid"
    endif
    call SetBlight(Player(0), 0.0, 0.0, 2000.0, not add)
    set bre_n = bre_n + 1
    call Preload("PROBE rect " + I2S(bre_n) + " " + s + " " + I2S(R2I(x0)) + " " + I2S(R2I(y0)) + " " + I2S(R2I(x1)) + " " + I2S(R2I(y1)))
    call SetBlightRect(Player(0), r, add)
    call BRE_Read()
    call RemoveRect(r)
endfunction

function BRE_More takes nothing returns nothing
    call BRE_Rect(64.0, 64.0, 192.0, 192.0, true)
    call BRE_Rect(-64.0, -64.0, 64.0, 64.0, true)
    call BRE_Rect(-400.0, 100.0, 300.0, 500.0, true)
    call BRE_Rect(0.0, 0.0, 256.0, 0.0, true)
    call BRE_Rect(-256.0, -256.0, 256.0, 256.0, false)
    call BRE_Rect(-320.0, -320.0, 320.0, 320.0, false)
    call BRE_Rect(10.0, 10.0, 100.0, 100.0, false)
    call SetBlight(Player(0), 0.0, 0.0, 2000.0, false)
    call BRE_End()
endfunction

function BRE_Run takes nothing returns nothing
    call BRE_Rect(-256.0, -256.0, 256.0, 256.0, true)
    call BRE_Rect(-320.0, -320.0, 320.0, 320.0, true)
    call BRE_Rect(-319.0, -319.0, 319.0, 319.0, true)
    call BRE_Rect(-192.0, -192.0, -64.0, -64.0, true)
    call BRE_Rect(10.0, 10.0, 50.0, 50.0, true)
    call BRE_Rect(10.0, 10.0, 100.0, 100.0, true)
    call BRE_Rect(-100.0, -100.0, -10.0, -10.0, true)
    call TimerStart(CreateTimer(), 0.5, false, function BRE_More)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function BRE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function BRE_Run)
endfunction
