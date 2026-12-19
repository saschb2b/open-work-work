// SCENE for input-probe.py on the map of script-images.py (#3164): images and ubersplats a script makes.
//   s1   which calls show one, in three bands from south to north: seen, fogged and never seen. Nine images from the west:
//        no call, Show, Render, RenderAlways, Render and Show, RenderAlways and Show, RenderAlways and Show off,
//        RenderAlways and Render off, Render off; then ubersplats with the first eight of them
//   s2   size, origin and place: a square, a wide one, one with a size Z, origins of half and of all of the size
//   s3   types 0 to 6 over one another: in column i and row j one of type i made first and one of type j over half of it
//   s4   each type under a selected Footman, with the mark of TSTL and a blight-like stain of Thunder Clap under it
//   s5   hills: as made, with a Z of 60, with a constant height of 0 and of 60; two ubersplats
//   s6   the lake: as made, above water, above water with its alpha, with a constant height of 0; an ubersplat
//   s7   colour, half alpha, moved, another type, destroyed; s8 the same a moment later
//   s9   the row TSTP: as made, forcePaused, noBirthTime, both, then Finish after 1 s and after 3 s, Reset after 3 s,
//        Finish of a paused one after 3 s
//   s10  the row TSTA, a new column each half second, from south to north: as made, noBirthTime, Finish after 1 s, Finish
//        after 3 s, Reset after 3 s, forcePaused and Finish after 3 s, half alpha, forcePaused
//   s11  the lake: types 1 to 4 as made (south), above water and above water with its alpha (north)
//   s12  types 1 to 4 in the seen, the fogged and the never seen band
//   s13  type 1 changed to 4 under yellow type 2; red then blue of type 1 and of type 4; type 4 before and after TSTL;
//        in front types 1 to 3 made under Footmen selected before
// globals
//     image array im_made
//     integer im_count = 0
//     ubersplat array im_splat
//     integer im_splats = 0
//     timer im_timer = CreateTimer()
//     integer im_tick = 0
//     ubersplat array im_grid
// endglobals

function IM_Make takes string art, real w, real h, real x, real y, integer kind returns image
    set im_count = im_count + 1
    set im_made[im_count] = CreateImage("war3mapImported\\" + art + ".blp", w, h, 0.0, x, y, 0.0, 0.0, 0.0, 0.0, kind)
    return im_made[im_count]
endfunction

function IM_Show takes image i returns image
    call SetImageRenderAlways(i, true)
    call ShowImage(i, true)
    return i
endfunction

function IM_Mark takes string row, real x, real y, boolean paused, boolean grown returns ubersplat
    set im_splats = im_splats + 1
    set im_splat[im_splats] = CreateUbersplat(x, y, row, 255, 255, 255, 255, paused, grown)
    return im_splat[im_splats]
endfunction

function IM_ShowMark takes ubersplat s returns ubersplat
    call SetUbersplatRenderAlways(s, true)
    call ShowUbersplat(s, true)
    return s
endfunction

function IM_Colour takes image i, integer kind returns nothing
    if kind == 0 then
        call SetImageColor(i, 255, 0, 255, 255)
    elseif kind == 1 then
        call SetImageColor(i, 255, 0, 0, 255)
    elseif kind == 2 then
        call SetImageColor(i, 0, 255, 0, 255)
    elseif kind == 3 then
        call SetImageColor(i, 0, 0, 255, 255)
    elseif kind == 4 then
        call SetImageColor(i, 255, 255, 0, 255)
    elseif kind == 5 then
        call SetImageColor(i, 0, 255, 255, 255)
    endif
endfunction

function IM_Clear takes nothing returns nothing
    loop
        exitwhen im_count == 0
        call DestroyImage(im_made[im_count])
        set im_count = im_count - 1
    endloop
    loop
        exitwhen im_splats == 0
        call DestroyUbersplat(im_splat[im_splats])
        set im_splats = im_splats - 1
    endloop
endfunction

function IM_Look takes real x, real y, real distance, real angle returns nothing
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, distance, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, angle, 0.0)
    call SetCameraPosition(x, y)
endfunction

function IM_Flags takes real y returns nothing
    local integer n = 0
    local image i
    local ubersplat s
    loop
        exitwhen n == 9
        set i = IM_Make("sign", 120.0, 120.0, -1200.0 + 140.0 * n, y - 60.0, 1)
        if n == 1 or n == 4 or n == 5 then
            call ShowImage(i, true)
        elseif n == 6 then
            call ShowImage(i, false)
        endif
        if n == 2 or n == 4 then
            call SetImageRender(i, true)
        endif
        if n == 3 or n == 5 or n == 6 or n == 7 then
            call SetImageRenderAlways(i, true)
        endif
        if n == 7 or n == 8 then
            call SetImageRender(i, false)
        endif
        set n = n + 1
    endloop
    set n = 0
    loop
        exitwhen n == 8
        set s = IM_Mark("TSTL", 140.0 + 140.0 * n, y, false, false)
        if n == 1 or n == 4 or n == 5 then
            call ShowUbersplat(s, true)
        elseif n == 6 then
            call ShowUbersplat(s, false)
        endif
        if n == 2 or n == 4 then
            call SetUbersplatRender(s, true)
        endif
        if n == 3 or n == 5 or n == 6 or n == 7 then
            call SetUbersplatRenderAlways(s, true)
        endif
        if n == 7 then
            call SetUbersplatRender(s, false)
        endif
        set n = n + 1
    endloop
    set i = null
    set s = null
endfunction

function IM_Fog takes nothing returns nothing
    call FogEnable(true)
    call FogMaskEnable(true)
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_MASKED, Rect(-3000.0, 2300.0, 3000.0, 4000.0), false, false))
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_FOGGED, Rect(-3000.0, 1700.0, 3000.0, 2300.0), false, false))
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, Rect(-3000.0, -4000.0, 3000.0, 1700.0), false, false))
endfunction

function IM_Bands takes nothing returns nothing
    call IM_Fog()
    call IM_Flags(1400.0)
    call IM_Flags(2000.0)
    call IM_Flags(2600.0)
endfunction

function IM_Place takes nothing returns nothing
    local image i = IM_Show(IM_Make("sign", 120.0, 120.0, -600.0, 1800.0, 1))
    set i = IM_Show(IM_Make("sign", 240.0, 120.0, -400.0, 1800.0, 1))
    set im_count = im_count + 1
    set im_made[im_count] = CreateImage("war3mapImported\\sign.blp", 120.0, 120.0, 120.0, 0.0, 1800.0, 0.0, 0.0, 0.0, 0.0, 1)
    set i = IM_Show(im_made[im_count])
    set im_count = im_count + 1
    set im_made[im_count] = CreateImage("war3mapImported\\sign.blp", 120.0, 120.0, 0.0, 200.0, 1800.0, 0.0, 60.0, 60.0, 0.0, 1)
    set i = IM_Show(im_made[im_count])
    set im_count = im_count + 1
    set im_made[im_count] = CreateImage("war3mapImported\\sign.blp", 120.0, 120.0, 0.0, 400.0, 1800.0, 0.0, 120.0, 0.0, 0.0, 1)
    set i = IM_Show(im_made[im_count])
    call IM_ShowMark(IM_Mark("TSTL", -600.0, 1600.0, false, false))
    set i = null
endfunction

function IM_Pairs takes nothing returns nothing
    local integer i = 0
    local integer j
    loop
        exitwhen i == 7
        set j = 0
        loop
            exitwhen j == 7
            call IM_Colour(IM_Show(IM_Make("white", 100.0, 60.0, -700.0 + 200.0 * i, 1400.0 + 110.0 * j, i)), i)
            call IM_Colour(IM_Show(IM_Make("white", 100.0, 60.0, -650.0 + 200.0 * i, 1430.0 + 110.0 * j, j)), j)
            set j = j + 1
        endloop
        set i = i + 1
    endloop
endfunction

function IM_Under takes nothing returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i == 6
        call IM_ShowMark(IM_Mark("TSTL", -600.0 + 220.0 * i, 1760.0, false, false))
        call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, -660.0 + 220.0 * i, 1780.0, i)), i)
        set u = IP_Make(Player(0), 'hfoo', -600.0 + 220.0 * i, 1860.0, "stander")
        call SetUnitPosition(u, -600.0 + 220.0 * i, 1860.0)
        call SelectUnit(u, true)
        set i = i + 1
    endloop
    set u = null
endfunction

function IM_Hill takes real x, real y returns nothing
    local image i = IM_Show(IM_Make("sign", 180.0, 120.0, x, y, 1))
    set i = IM_Show(IM_Make("sign", 180.0, 120.0, x, y - 150.0, 1))
    call SetImagePosition(i, x, y - 150.0, 60.0)
    set i = IM_Show(IM_Make("sign", 180.0, 120.0, x, y - 300.0, 1))
    call SetImageConstantHeight(i, true, 0.0)
    set i = IM_Show(IM_Make("sign", 180.0, 120.0, x, y - 450.0, 1))
    call SetImageConstantHeight(i, true, 60.0)
    call IM_ShowMark(IM_Mark("TSTL", x + 90.0, y - 520.0, false, false))
    set i = null
endfunction

function IM_Lake takes real x returns nothing
    local image i = IM_Show(IM_Make("sign", 120.0, 120.0, x, 400.0, 1))
    set i = IM_Show(IM_Make("sign", 120.0, 120.0, x, 250.0, 1))
    call SetImageAboveWater(i, true, false)
    set i = IM_Show(IM_Make("sign", 120.0, 120.0, x, 100.0, 1))
    call SetImageAboveWater(i, true, true)
    set i = IM_Show(IM_Make("sign", 120.0, 120.0, x, -50.0, 1))
    call SetImageConstantHeight(i, true, 0.0)
    set i = IM_Show(IM_Make("sign", 120.0, 120.0, x, -200.0, 1))
    call SetImageConstantHeight(i, true, 0.0)
    call SetImageAboveWater(i, true, false)
    call IM_ShowMark(IM_Mark("TSTL", x + 60.0, -280.0, false, false))
    set i = null
endfunction

function IM_Change takes nothing returns nothing
    local integer n = 1
    loop
        exitwhen n == 7
        call IM_Show(IM_Make("sign", 120.0, 120.0, -600.0 + 160.0 * n, 1800.0, 1))
        set n = n + 1
    endloop
    call SetImageColor(im_made[2], 255, 128, 0, 255)
    call SetImageColor(im_made[3], 255, 255, 255, 128)
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, 260.0, 1860.0, 2)), 4)
endfunction

function IM_Changed takes nothing returns nothing
    call SetImagePosition(im_made[4], 40.0, 1600.0, 0.0)
    call SetImageType(im_made[5], 3)
    call DestroyImage(im_made[6])
endfunction

function IM_Beat takes nothing returns nothing
    set im_tick = im_tick + 1
    if im_tick == 1 then
        call FinishUbersplat(im_splat[5])
    elseif im_tick == 3 then
        call FinishUbersplat(im_splat[6])
        call ResetUbersplat(im_splat[7])
        call FinishUbersplat(im_splat[8])
        call PauseTimer(im_timer)
    endif
endfunction

function IM_Phases takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 8
        call IM_ShowMark(IM_Mark("TSTP", -600.0 + 170.0 * n, 1800.0, n == 1 or n == 3 or n == 7, n == 2 or n == 3))
        set n = n + 1
    endloop
    set im_tick = 0
    call TimerStart(im_timer, 1.0, true, function IM_Beat)
endfunction

function IM_Column takes nothing returns nothing
    local integer row = 0
    local integer n = im_tick
    loop
        exitwhen row == 8 or n > 15
        set im_grid[8 * n + row] = CreateUbersplat(-780.0 + 104.0 * n, 1500.0 + 100.0 * row, "TSTA", 255, 255, 255, 255, row == 5 or row == 7, row == 1)
        if row == 6 then
            call DestroyUbersplat(im_grid[8 * n + row])
            set im_grid[8 * n + row] = CreateUbersplat(-780.0 + 104.0 * n, 1500.0 + 100.0 * row, "TSTA", 255, 255, 255, 128, false, false)
        endif
        call IM_ShowMark(im_grid[8 * n + row])
        set row = row + 1
    endloop
    if n >= 2 and n < 18 then
        call FinishUbersplat(im_grid[8 * (n - 2) + 2])
    endif
    if n >= 6 and n < 22 then
        call FinishUbersplat(im_grid[8 * (n - 6) + 3])
        call ResetUbersplat(im_grid[8 * (n - 6) + 4])
        call FinishUbersplat(im_grid[8 * (n - 6) + 5])
    endif
    set im_tick = im_tick + 1
endfunction

function IM_Ages takes nothing returns nothing
    set im_tick = 0
    call TimerStart(im_timer, 0.5, true, function IM_Column)
endfunction

function IM_AgesEnd takes nothing returns nothing
    local integer n = 0
    call PauseTimer(im_timer)
    loop
        exitwhen n == 128
        call DestroyUbersplat(im_grid[n])
        set n = n + 1
    endloop
endfunction

function IM_Deep takes nothing returns nothing
    local integer kind = 1
    local integer row
    local image i
    loop
        exitwhen kind == 5
        set row = 0
        loop
            exitwhen row == 3
            set i = IM_Show(IM_Make("white", 120.0, 120.0, 300.0 + 150.0 * kind, -300.0 + 200.0 * row, kind))
            call IM_Colour(i, kind)
            if row > 0 then
                call SetImageAboveWater(i, true, row == 2)
            endif
            set row = row + 1
        endloop
        set kind = kind + 1
    endloop
    set i = null
endfunction

function IM_Seen takes nothing returns nothing
    local integer kind = 1
    loop
        exitwhen kind == 5
        call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, 150.0 * kind, 1500.0, kind)), kind)
        call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, 150.0 * kind, 1950.0, kind)), kind)
        call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, 150.0 * kind, 2500.0, kind)), kind)
        set kind = kind + 1
    endloop
endfunction

function IM_Order takes nothing returns nothing
    local integer kind = 1
    local unit u
    call IM_Show(IM_Make("sign", 120.0, 120.0, -600.0, 1800.0, 1))
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, -540.0, 1860.0, 2)), 4)
    call SetImageType(im_made[1], 4)
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, -350.0, 1800.0, 1)), 1)
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, -290.0, 1860.0, 1)), 3)
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, -100.0, 1800.0, 4)), 1)
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, -40.0, 1860.0, 4)), 3)
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, 150.0, 1800.0, 4)), 1)
    call IM_ShowMark(IM_Mark("TSTL", 270.0, 1920.0, false, false))
    call IM_ShowMark(IM_Mark("TSTL", 460.0, 1860.0, false, false))
    call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, 460.0, 1860.0, 4)), 1)
    loop
        exitwhen kind == 4
        set u = IP_Make(Player(0), 'hfoo', -700.0 + 200.0 * kind, 1560.0, "stander")
        call SetUnitPosition(u, -700.0 + 200.0 * kind, 1560.0)
        call SelectUnit(u, true)
        call IM_Colour(IM_Show(IM_Make("white", 120.0, 120.0, -760.0 + 200.0 * kind, 1500.0, kind)), 4)
        set kind = kind + 1
    endloop
    set u = null
endfunction

function Scene_Stage takes nothing returns nothing
    if ip_stage != 8 then
        call IP_Clean()
        call IM_Clear()
        call FogEnable(false)
        call FogMaskEnable(false)
    endif
    if ip_stage == 1 then
        call IM_Look(0.0, 2000.0, 2200.0, 270.0)
        call IM_Bands()
    elseif ip_stage == 2 then
        call IM_Look(0.0, 1800.0, 1300.0, 270.0)
        call IM_Place()
    elseif ip_stage == 3 then
        call IM_Look(0.0, 1800.0, 1400.0, 270.0)
        call IM_Pairs()
    elseif ip_stage == 4 then
        call IM_Look(0.0, 1800.0, 1200.0, 304.0)
        call IM_Under()
    elseif ip_stage == 5 then
        call IM_Look(-500.0, -2300.0, 1500.0, 304.0)
        call IM_Hill(-860.0, -2000.0)
        call IM_Hill(-640.0, -2000.0)
        call IM_Hill(-160.0, -2000.0)
    elseif ip_stage == 6 then
        call IM_Look(200.0, 100.0, 1700.0, 304.0)
        call IM_Lake(-500.0)
        call IM_Lake(0.0)
        call IM_Lake(500.0)
        call IM_Lake(850.0)
    elseif ip_stage == 7 then
        call IM_Look(0.0, 1800.0, 1200.0, 270.0)
        call IM_Change()
    elseif ip_stage == 8 then
        call IM_Changed()
    elseif ip_stage == 9 then
        call IM_Look(0.0, 1800.0, 1300.0, 270.0)
        call IM_Phases()
    elseif ip_stage == 10 then
        call IM_Look(0.0, 1800.0, 1700.0, 270.0)
        call IM_Ages()
    elseif ip_stage == 11 then
        call IM_AgesEnd()
        call IM_Look(600.0, 0.0, 1300.0, 304.0)
        call IM_Deep()
    elseif ip_stage == 12 then
        call IM_Fog()
        call IM_Look(0.0, 2000.0, 2000.0, 270.0)
        call IM_Seen()
    elseif ip_stage == 13 then
        call IM_Look(0.0, 1800.0, 1200.0, 270.0)
        call IM_Order()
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
