// SCENE for input-probe.py (#3092): the ground Blight leaves behind. A Lost Temple start without its units, then a circle
// of Blight on it, then the circle taken away again: 1.29.2 shows dirt where the grass was, with single corners of dirt
// round it. Which corners those are is random, so two pictures of 1.29.2 differ there too.
//   s1 the map's own ground
//   s2 Blight of radius 500
//   s3 that Blight is taken away
// globals
//     real bd_x = 0.0
//     real bd_y = 0.0
// endglobals

function Scene_Stage takes nothing returns nothing
    set ip_keep = true
    if ip_stage == 2 then
        call SetBlight(Player(0), bd_x, bd_y, 500.0, true)
    elseif ip_stage == 3 then
        call SetBlight(Player(0), bd_x, bd_y, 500.0, false)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set bd_x = 128.0 * R2I(GetStartLocationX(0) / 128.0)
    set bd_y = 128.0 * R2I(GetStartLocationY(0) / 128.0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(bd_x, bd_y)
    call IP_Begin(40.0)
endfunction
