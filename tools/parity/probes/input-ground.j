// SCENE for input-probe.py: which world point a screen pixel is. A fast Footman (move speed 522) is ordered to move by a
// right-click at one screen position after another, 2.5 s apart; each chat line sN (the script sends one before every click)
// logs "AT n x y", where the Footman stands (exact to 0.1, so a click's target is the point the previous one reached).
// The same row on both engines means a click lands on the same ground point; a constant shift of x or y is a pointer or
// projection offset. The camera is on the start location, no unit near it besides the Footman.
// globals
//     unit gr_u = null
//     real gr_x = 0.0
//     real gr_y = 0.0
// endglobals

function Scene_Stage takes nothing returns nothing
    if gr_u == null then
        set gr_u = IP_Make(Player(0), 'hfoo', gr_x, gr_y, "foot")
        call SetUnitMoveSpeed(gr_u, 522.0)
        call SetUnitInvulnerable(gr_u, true)
        call SelectUnit(gr_u, true)
        call SetCameraPosition(gr_x, gr_y)
        call IP_Row("START " + R2SW(GetUnitX(gr_u), 1, 1) + " " + R2SW(GetUnitY(gr_u), 1, 1))
    else
        call IP_Row("AT " + I2S(ip_stage - 1) + " " + R2SW(GetUnitX(gr_u), 1, 1) + " " + R2SW(GetUnitY(gr_u), 1, 1))
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    set gr_x = GetStartLocationX(0)
    set gr_y = GetStartLocationY(0)
    call SetCameraPosition(gr_x, gr_y)
    call IP_Begin(900.0)
endfunction
