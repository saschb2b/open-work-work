// SCENE for input-probe.py on the map of splat-blend.py (#3111): splats of every blend mode, seen from straight above.
//   s1   the bare ground at noon  s2   at midnight
//   s3   flat squares at noon, UberSplatData's above SplatData's, and a line of stock blood; the columns are CELLS there
//   s4   the same at midnight
//   s5   Thunder Clap, Flame Strike's two and the Demon Gate from their stock rows, at noon
//   s6   at midnight
//   s7   colours above 255 (OVER there; four of UberSplatData, four of SplatData), and below them TURNED: a stain, a
//        footprint and Thunder Clap's cracks of effects that face east, north-east, north ... south-east
//   s8   Footmen walk to the eight sides
//   s9   the stain, a stock stain and a stock footprint on unseen Footmen who face the eight sides, then the stock ones
//        of effects turned as in s7
//   s10  Murlocs die at noon, Footmen walk by to the north-east, seen from near

function SB_Line takes integer line, integer count, real step, real y returns nothing
    local integer n = 0
    loop
        exitwhen n == count
        call AddSpecialEffect("sb" + I2S(line) + "_" + I2S(n) + ".mdx", (n - (count - 1) / 2.0) * step, y)
        set n = n + 1
    endloop
endfunction

function SB_Turned takes integer line, real y returns nothing
    local integer n = 0
    local effect e
    loop
        exitwhen n == 8
        set e = AddSpecialEffect("st" + I2S(line) + ".mdx", (n - 3.5) * 160.0, y)
        call BlzSetSpecialEffectYaw(e, n * 45.0 * bj_DEGTORAD)
        set n = n + 1
    endloop
    set e = null
endfunction

function SB_Worn takes integer line, real y returns nothing
    local integer n = 0
    local unit u
    loop
        exitwhen n == 8
        set u = CreateUnit(Player(0), 'hfoo', (n - 3.5) * 160.0, y, n * 45.0)
        call UnitAddAbility(u, 'Aloc')
        call SetUnitVertexColor(u, 255, 255, 255, 0)
        call AddSpecialEffectTarget("st" + I2S(line) + ".mdx", u, "origin")
        set n = n + 1
    endloop
    set u = null
endfunction

function SB_Walk takes real y returns nothing
    local integer n = 0
    local unit u
    loop
        exitwhen n == 8
        set u = IP_Make(Player(0), 'hfoo', 60.0 * Cos(n * 45.0 * bj_DEGTORAD), y + 60.0 * Sin(n * 45.0 * bj_DEGTORAD), "walker")
        call SetUnitFacing(u, n * 45.0)
        call IssuePointOrder(u, "move", 1000.0 * Cos(n * 45.0 * bj_DEGTORAD), y + 1000.0 * Sin(n * 45.0 * bj_DEGTORAD))
        set n = n + 1
    endloop
    set u = null
endfunction

function SB_Murlocs takes real x returns nothing
    local integer n = 0
    local unit u
    loop
        exitwhen n == 3
        call KillUnit(IP_Make(Player(0), 'nmrl', x + 150.0, 150.0 - 150.0 * n, "murloc"))
        set u = IP_Make(Player(0), 'hfoo', x - 260.0 + 90.0 * n, -170.0, "walker")
        call SetUnitFacing(u, 45.0)
        call IssuePointOrder(u, "move", x - 260.0 + 90.0 * n + 700.0, 530.0)
        set n = n + 1
    endloop
    set u = null
endfunction

function Scene_Stage takes nothing returns nothing
    local real x = 0.0
    local real y = 0.0
    if ip_stage == 3 then
        call SB_Line(0, 8, 160.0, 200.0)
        call SB_Line(1, 8, 160.0, 0.0)
        call SB_Line(2, 8, 160.0, -200.0)
    elseif ip_stage == 7 then
        set y = 2500.0
        call SB_Line(4, 8, 256.0, y + 200.0)
        call SB_Turned(0, y)
        call SB_Turned(1, y - 130.0)
        call SB_Turned(2, y - 260.0)
    elseif ip_stage == 10 then
        set x = 2500.0
        call SB_Murlocs(x)
    elseif ip_stage == 9 then
        set y = -2500.0
        call SB_Worn(0, y + 200.0)
        call SB_Worn(3, y + 50.0)
        call SB_Worn(4, y - 50.0)
        call SB_Turned(3, y - 180.0)
        call SB_Turned(4, y - 280.0)
    elseif ip_stage == 8 then
        set y = 0.0
        call SB_Walk(y)
    elseif ip_stage > 4 then
        set y = -2500.0
        call SB_Line(3, 4, 700.0, y)
    endif
    if ModuloInteger(ip_stage, 2) == 1 or ip_stage == 8 or ip_stage == 10 then
        call SetTimeOfDay(12.0)
    else
        call SetTimeOfDay(0.0)
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    if ip_stage == 5 or ip_stage == 6 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 3500.0, 0.0)
    else
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1600.0, 0.0)
    endif
    if ip_stage == 10 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 800.0, 0.0)
    endif
    call SetCameraPosition(x, y)
    call IP_Row("TOD " + R2S(GetFloatGameState(GAME_STATE_TIME_OF_DAY)))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(60.0)
endfunction
