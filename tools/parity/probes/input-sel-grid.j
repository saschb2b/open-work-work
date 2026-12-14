// SCENE for input-probe.py: where a click lands. 25 Footmen of player 0 stand on a 5x5 grid, 192 apart, centred on
// player 0's start location, the camera on the same point. The script (input-sel-grid.txt) clicks a grid of screen
// positions one by one; each click that changes the selection logs "SEL fRC" (row R, column C). The same rows on both
// engines mean the cameras project the world alike and a click picks the same unit.
// globals
//     real ig_x = 0.0
//     real ig_y = 0.0
// endglobals

function Probe_Start takes nothing returns nothing
    local integer r = 0
    local integer c
    local unit u
    call IP_Clean()
    set ig_x = GetStartLocationX(0)
    set ig_y = GetStartLocationY(0)
    loop
        exitwhen r > 4
        set c = 0
        loop
            exitwhen c > 4
            set u = IP_Make(Player(0), 'hfoo', ig_x + I2R(c - 2) * 192.0, ig_y + I2R(2 - r) * 192.0, "f" + I2S(r) + I2S(c))
            call IP_Row("POS " + IP_Name(u) + " " + R2SW(GetUnitX(u), 1, 1) + " " + R2SW(GetUnitY(u), 1, 1) + " face " + R2SW(GetUnitFacing(u), 1, 0))
            set c = c + 1
        endloop
        set r = r + 1
    endloop
    call SetCameraPosition(ig_x, ig_y)
    call IP_Begin(60.0)
endfunction
