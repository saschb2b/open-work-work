// SCENE for input-probe.py on the map of splat-water.py (#3152): splats in a lake whose bed falls from west to east.
//   s1   from straight above, effects at points: a line of stains and one of footprints along the slope, where green is
//        the row itself and magenta its Water row, and the same of stock rows, human blood and boots
//   s2   the same of effects on unseen units, the own stain, the own footprint and the stock ones, through the player's
//        camera and down into the deep
//   s3   Footmen walk to the east from the dry bank, from near: the first print in the water tells the depth
//   s4   Footmen, Grunts and Murlocs die in it
//   s5   a bridge over the deep end: an own stain of an effect on a unit on it, a Footman who walks on it and dies there
//   s6   on dry land, a stain whose row names the colour sheet as its file
//   s7   from near, effects on units where the bed goes below their event node: the node 20 below the unit's origin, at
//        it and 36.8 above it; and effects at points, with the first two nodes
//   s8   the same without the units, whose shadows cover the stains
//   s9   effects on a unit that flies over the lake, on one that wades under it and on a ship
//   s10  on dry land, effects at points and on units with the nodes of LADDER, from west to east
//   s17  the same from afar
//   s11  for the ear, one after the other: a row with a Sound on dry land, one whose Water row has it in the water and on
//        dry land, the first one at a point in the water, an ubersplat, and a Footman who wades
//   s12  hills, stains with the node at the model's origin and 100 above it and an ubersplat: on them, above them
//   s13  from near, the first stains of s7 in the water, at points and on units, every 2 units; s14 without the units
//   s15  from near, a stain on a slope of one in two
//   s16  a row whose Water is no row, in the water, and ones without Lifespan, without Decay
//        and without both on dry land, the last one also as an ubersplat
//   s18  2400 stains at once on dry land, made in rows from the south-west: how many stay
// globals
//     effect array sp_made
//     integer sp_count = 0
//     integer sp_tick = 0
//     unit sp_unit = null
//     timer sp_timer = CreateTimer()
// endglobals

function SP_At takes string name, real x, real y returns nothing
    set sp_made[sp_count] = AddSpecialEffect("sw_" + name + ".mdx", x, y)
    set sp_count = sp_count + 1
endfunction

function SP_Look takes real x, real y, real distance, real angle returns nothing
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, distance, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, angle, 0.0)
    call SetCameraPosition(x, y)
endfunction

function SP_Slope takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 64
        if ModuloInteger(n, 2) == 0 then
            call SP_At("land", -1024.0 + 32.0 * n, 200.0)
            call SP_At("foot", -1024.0 + 32.0 * n, 100.0)
        endif
        if ModuloInteger(n, 4) == 0 then
            call SP_At("stock", -1024.0 + 32.0 * n, -50.0)
            call SP_At("boot", -1024.0 + 32.0 * n, -250.0)
        endif
        set n = n + 1
    endloop
endfunction

function SP_WornAt takes string name, integer id, real x, real y returns unit
    set sp_unit = IP_Make(Player(0), id, x, y, "wearer")
    call UnitAddAbility(sp_unit, 'Aloc')
    call SetUnitPosition(sp_unit, x, y)
    call SetUnitVertexColor(sp_unit, 255, 255, 255, 0)
    call AddSpecialEffectTarget("sw_" + name + ".mdx", sp_unit, "origin")
    return sp_unit
endfunction

function SP_Fine takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 40
        call SP_WornAt("low", 'hfoo', -1100.0 + 12.0 * n, 200.0)
        call SP_WornAt("base", 'hfoo', -600.0 + 12.0 * n, 150.0)
        call SP_WornAt("high", 'hfoo', 300.0 + 12.0 * n, 100.0)
        call SP_At("low", -1100.0 + 48.0 * n, 0.0)
        call SP_At("base", -1100.0 + 48.0 * n, -50.0)
        set n = n + 1
    endloop
endfunction

function SP_Ladder takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 12
        call SP_At("n" + I2S(n), -550.0 + 100.0 * n, 1900.0)
        call SP_WornAt("n" + I2S(n), 'hfoo', -550.0 + 100.0 * n, 1700.0)
        set n = n + 1
    endloop
endfunction

function SP_Hills takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 15
        call SP_At("hill0", -1024.0 + 128.0 * n, -1920.0)
        call SP_At("hill100", -1024.0 + 128.0 * n, -2112.0)
        call SP_At("mark", -1024.0 + 128.0 * n, -2304.0)
        call SP_At("hill0", -960.0 + 128.0 * n, -2496.0)
        set n = n + 1
    endloop
endfunction

function SP_Many takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 2400
        call SP_At("base", -944.0 + 32.0 * ModuloInteger(n, 60), 1400.0 + 20.0 * (n / 60))
        set n = n + 1
    endloop
endfunction

function SP_Finer takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 60
        call SP_At("low", -500.0 + 2.0 * n, -80.0 - 20.0 * ModuloInteger(n, 6))
        call SP_WornAt("base", 'hfoo', -500.0 + 2.0 * n, 120.0 - 20.0 * ModuloInteger(n, 6))
        set n = n + 1
    endloop
endfunction

function SP_Above takes nothing returns nothing
    local unit u = SP_WornAt("base", 'hfoo', 300.0, 0.0)
    call UnitAddAbility(u, 'Amrf')
    call SetUnitFlyHeight(u, 100.0, 0.0)
    call SP_WornAt("base", 'hfoo', 350.0, 0.0)
    call SP_WornAt("base", 'hbot', 1400.0, 0.0)
    call SP_WornAt("low", 'hbot', 1400.0, 100.0)
    set u = null
endfunction

function SP_Heard takes nothing returns nothing
    local unit u
    set sp_tick = sp_tick + 1
    call IP_Row("sound " + I2S(sp_tick))
    if sp_tick == 1 then
        call SP_At("heard", 800.0, 1200.0)
    elseif sp_tick == 2 then
        call SP_WornAt("wet", 'hfoo', 800.0, 600.0)
    elseif sp_tick == 3 then
        call SP_WornAt("wet", 'hfoo', 800.0, 1200.0)
    elseif sp_tick == 4 then
        call SP_At("heard", 800.0, 600.0)
    elseif sp_tick == 5 then
        call SP_At("uber", 800.0, 1200.0)
    elseif sp_tick == 6 then
        set u = IP_Make(Player(0), 'hfoo', 400.0, 600.0, "wader")
        call SetUnitPosition(u, 400.0, 600.0)
        call IssuePointOrder(u, "move", 900.0, 600.0)
        call PauseTimer(sp_timer)
    endif
    set u = null
endfunction

function SP_Worn takes string name, real y returns nothing
    local integer n = 0
    local unit u
    loop
        exitwhen n == 16
        set u = IP_Make(Player(0), 'hfoo', -800.0 + 150.0 * n, y, "wearer")
        call SetUnitPosition(u, -800.0 + 150.0 * n, y)
        call UnitAddAbility(u, 'Aloc')
        call SetUnitVertexColor(u, 255, 255, 255, 0)
        call AddSpecialEffectTarget("sw_" + name + ".mdx", u, "origin")
        set n = n + 1
    endloop
    set u = null
endfunction

function SP_Wade takes nothing returns nothing
    local integer n = 0
    local unit u
    loop
        exitwhen n == 8
        set u = IP_Make(Player(0), 'hfoo', -760.0 - 12.0 * n, -580.0 + 60.0 * n, "wader")
        call SetUnitPosition(u, -760.0 - 12.0 * n, -580.0 + 60.0 * n)
        call SetUnitFacingTimed(u, 0.0, 0.0)
        call IssuePointOrder(u, "move", 300.0, -580.0 + 60.0 * n)
        set n = n + 1
    endloop
    set u = null
endfunction

function SP_Dead takes nothing returns nothing
    local integer n = 0
    local integer id = 'hfoo'
    local unit u
    loop
        exitwhen n == 8
        if ModuloInteger(n, 3) == 1 then
            set id = 'ogru'
        elseif ModuloInteger(n, 3) == 2 then
            set id = 'nmrl'
        else
            set id = 'hfoo'
        endif
        set u = IP_Make(Player(0), id, -1000.0 + 190.0 * n, -500.0, "dead")
        call SetUnitPosition(u, -1000.0 + 190.0 * n, -500.0)
        call KillUnit(u)
        set n = n + 1
    endloop
    set u = null
endfunction

function SP_Bridge takes nothing returns nothing
    local unit u
    call CreateDestructableZ('LT04', 1400.0, 0.0, -60.0, 270.0, 1.0, 0)
    set u = IP_Make(Player(0), 'hfoo', 1400.0, 150.0, "wearer")
    call SetUnitPosition(u, 1400.0, 150.0)
    call AddSpecialEffectTarget("sw_large.mdx", u, "origin")
    call KillUnit(u)
    set u = IP_Make(Player(0), 'hfoo', 1400.0, 0.0, "walker")
    call SetUnitPosition(u, 1400.0, 0.0)
    call SetUnitFacingTimed(u, 270.0, 0.0)
    call IssuePointOrder(u, "move", 1400.0, -700.0)
    set u = null
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = 0
    call IP_Clean()
    if ip_stage == 1 then
        call SP_Look(0.0, 0.0, 2600.0, 270.0)
        call SP_Slope()
    elseif ip_stage == 2 then
        call SP_Look(300.0, 0.0, 2400.0, 304.0)
        call SP_Worn("large", 400.0)
        call SP_Worn("foot", 200.0)
        call SP_Worn("stock", 0.0)
        call SP_Worn("boot", -200.0)
    elseif ip_stage == 3 then
        call SP_Look(-400.0, -370.0, 800.0, 270.0)
        call SP_Wade()
    elseif ip_stage == 4 then
        call SP_Look(-340.0, -500.0, 1200.0, 304.0)
        call SP_Dead()
    elseif ip_stage == 5 then
        call SP_Look(1400.0, 0.0, 1400.0, 304.0)
        call SP_Bridge()
    elseif ip_stage == 6 then
        call SP_Look(0.0, 1800.0, 800.0, 270.0)
        call SP_At("file", 0.0, 1800.0)
    elseif ip_stage == 7 then
        call SP_Look(0.0, 100.0, 2300.0, 270.0)
        call SP_Fine()
    elseif ip_stage == 9 then
        call SP_Look(900.0, 0.0, 1600.0, 270.0)
        call SP_Above()
    elseif ip_stage == 10 then
        call SP_Look(0.0, 1800.0, 1600.0, 270.0)
        call SP_Ladder()
    elseif ip_stage == 18 then
        call SP_Look(0.0, 1800.0, 1800.0, 270.0)
        call SP_Many()
    elseif ip_stage == 17 then
        call SP_Look(0.0, 1800.0, 3000.0, 304.0)
    elseif ip_stage == 13 then
        call SP_Look(-440.0, 0.0, 500.0, 270.0)
        call SP_Finer()
    elseif ip_stage == 15 then
        call SP_Look(-768.0, -2400.0, 400.0, 270.0)
        call SP_At("hill0", -768.0, -2400.0)
    elseif ip_stage == 16 then
        call SP_Look(800.0, 900.0, 1200.0, 304.0)
        call SP_WornAt("lost", 'hfoo', 700.0, 600.0)
        call SP_WornAt("large", 'hfoo', 900.0, 600.0)
        call SP_At("zero0", 500.0, 1100.0)
        call SP_At("zero1", 700.0, 1100.0)
        call SP_At("zero2", 900.0, 1100.0)
        call SP_At("zero3", 1100.0, 1100.0)
    elseif ip_stage == 12 then
        call SP_Look(-100.0, -2240.0, 2000.0, 270.0)
        call SP_Hills()
    elseif ip_stage == 11 then
        call SP_Look(800.0, 900.0, 1200.0, 304.0)
        call TimerStart(sp_timer, 1.5, true, function SP_Heard)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(150.0)
endfunction
