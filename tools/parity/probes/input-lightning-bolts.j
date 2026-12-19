// SCENE for input-probe.py on lightning-bolts.w3x of lightning-bolts.py (#3165): bolts whose texture is a ruler, from
// straight above on black ground.
//   s1  no noise. Left, 700 long: rows T000 to T007. Right, T000: 40, 90, 110, 160, 240, 260, 390 and 700 long
//   s2  noise. Left, 700 long: rows T100 to T107. Right, T101 with the lengths of s1
//   s3  the stock rows, 700 long, in the order of the table
//   s5  thin lines with noise: left N000 to N007, right N000 with the lengths of s1
//   s6  N000 500 long at four heights, from the side
//   s7  T000 1400, 3000 and 6000 long, from far above
//   s8  T000 made 0, 0.3 and 0.6 s after the stage, and one that moves
//   s9  hills: one under AddLightning, one through AddLightningEx at height 50, which also runs through a Farm
//   s10 bends of few joints: J000 700 and 350 long, J001 to J003 700 long
//   s11 J000 500 and 250 long from the side
//   s12 B000 700 long: a colour for each segment
//   s4  seen from the side: T000 along x, along y, across, standing up and behind a Farm; tints T200 to T203
// globals
//     lightning array lb_bolts
//     integer lb_count = 0
//     unit lb_farm = null
//     boolean lb_hills = false
//     real lb_move = 0.0
// endglobals
function LB_Add takes string row, real x, real y, real x2, real y2 returns nothing
    set lb_bolts[lb_count] = AddLightning(row, false, x, y, x2, y2)
    set lb_count = lb_count + 1
endfunction

function LB_AddEx takes string row, real x, real y, real z, real x2, real y2, real z2 returns nothing
    set lb_bolts[lb_count] = AddLightningEx(row, false, x, y, z, x2, y2, z2)
    set lb_count = lb_count + 1
endfunction

function LB_Clear takes nothing returns nothing
    loop
        exitwhen lb_count == 0
        set lb_count = lb_count - 1
        call DestroyLightning(lb_bolts[lb_count])
    endloop
endfunction

function LB_Length takes integer n returns real
    if n < 4 then
        if n < 2 then
            return 40.0 + 50.0 * n
        endif
        return 110.0 + 50.0 * (n - 2)
    elseif n < 6 then
        return 240.0 + 20.0 * (n - 4)
    elseif n == 6 then
        return 390.0
    endif
    return 700.0
endfunction

function LB_Rows takes string kind, string same returns nothing
    local integer n = 0
    loop
        exitwhen n == 8
        call LB_Add(kind + I2S(n), -800.0, 600.0 - 130.0 * n, -100.0, 600.0 - 130.0 * n)
        call LB_Add(same, 50.0, 600.0 - 130.0 * n, 50.0 + LB_Length(n), 600.0 - 130.0 * n)
        set n = n + 1
    endloop
endfunction

function LB_Stock takes string row, integer n returns nothing
    local real x = -800.0
    if n >= 8 then
        set x = 50.0
        set n = n - 8
    endif
    call LB_Add(row, x, 600.0 - 130.0 * n, x + 700.0, 600.0 - 130.0 * n)
endfunction

function LB_Sides takes nothing returns nothing
    call LB_AddEx("T000", -700.0, 0.0, 50.0, -200.0, 0.0, 50.0)
    call LB_AddEx("T000", 0.0, -300.0, 50.0, 0.0, 300.0, 50.0)
    call LB_AddEx("T000", 100.0, -300.0, 50.0, 500.0, 300.0, 50.0)
    call LB_AddEx("T000", 600.0, 0.0, 0.0, 600.0, 0.0, 300.0)
    set lb_farm = CreateUnit(Player(0), 'hhou', -450.0, -300.0, 270.0)
    call LB_AddEx("T000", -700.0, -200.0, 50.0, -200.0, -200.0, 50.0)
    call LB_AddEx("T200", -700.0, 300.0, 50.0, -400.0, 300.0, 50.0)
    call LB_AddEx("T201", -700.0, 400.0, 50.0, -400.0, 400.0, 50.0)
    call LB_AddEx("T202", -300.0, 300.0, 50.0, -100.0, 300.0, 50.0)
    call LB_AddEx("T203", -300.0, 400.0, 50.0, -100.0, 400.0, 50.0)
endfunction

function LB_Later takes nothing returns nothing
    call LB_Add("T000", -300.0, 400.0 - 130.0 * lb_count, 400.0, 400.0 - 130.0 * lb_count)
    call DestroyTimer(GetExpiredTimer())
endfunction

function LB_Move takes nothing returns nothing
    if ip_stage != 8 then
        call DestroyTimer(GetExpiredTimer())
        return
    endif
    set lb_move = lb_move + 10.0
    call MoveLightning(lb_bolts[0], false, -300.0, 400.0, 100.0 + lb_move, 400.0)
endfunction

function LB_Hills takes nothing returns nothing
    if not lb_hills then
        set lb_hills = true
        call TerrainDeformCrater(-300.0, 2300.0, 250.0, -200.0, 1, true)
        call TerrainDeformCrater(-300.0, 1900.0, 250.0, -200.0, 1, true)
    endif
    call LB_Add("T000", -700.0, 2300.0, 100.0, 2300.0)
    call LB_Add("T000", -300.0, 2300.0, -300.0, 2700.0)
    call LB_AddEx("T000", -700.0, 1900.0, 50.0, 100.0, 1900.0, 50.0)
    set lb_farm = CreateUnit(Player(0), 'hhou', 400.0, 2300.0, 270.0)
    call LB_AddEx("T000", 150.0, 2300.0, 50.0, 700.0, 2300.0, 50.0)
    call LB_AddEx("T000", 150.0, 1900.0, 0.0, 700.0, 1900.0, 0.0)
endfunction

function LB_More takes nothing returns nothing
    local integer n = 0
    if ip_stage == 5 then
        call LB_Rows("N00", "N000")
    elseif ip_stage == 6 then
        loop
            exitwhen n == 4
            call LB_AddEx("N000", -250.0, 0.0, 50.0 + 130.0 * n, 250.0, 0.0, 50.0 + 130.0 * n)
            set n = n + 1
        endloop
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340.0, 0.0)
    elseif ip_stage == 7 then
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 5000.0, 0.0)
        call LB_Add("T000", -2500.0, 1500.0, -1100.0, 1500.0)
        call LB_Add("T000", -2500.0, 800.0, 500.0, 800.0)
        call LB_Add("T000", -3000.0, 0.0, 3000.0, 0.0)
    elseif ip_stage == 8 then
        set lb_move = 0.0
        call LB_Later()
        call LB_Later()
        call TimerStart(CreateTimer(), 0.3, false, function LB_Later)
        call TimerStart(CreateTimer(), 0.6, false, function LB_Later)
        call TimerStart(CreateTimer(), 0.05, true, function LB_Move)
    elseif ip_stage == 9 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
        call SetCameraPosition(0.0, 2200.0)
        call LB_Hills()
    elseif ip_stage == 10 then
        call LB_Add("J000", -750.0, 250.0, -50.0, 250.0)
        call LB_Add("J001", 50.0, 250.0, 750.0, 250.0)
        call LB_Add("J002", -750.0, -100.0, -50.0, -100.0)
        call LB_Add("J003", 50.0, -100.0, 750.0, -100.0)
        call LB_Add("J000", -750.0, 450.0, -400.0, 450.0)
    elseif ip_stage == 12 then
        call LB_Add("B000", -750.0, 300.0, -50.0, 300.0)
        call LB_Add("B000", 50.0, 300.0, 750.0, 300.0)
        call LB_Add("B000", -750.0, 0.0, -50.0, 0.0)
        call LB_Add("B000", 50.0, 0.0, 750.0, 0.0)
    elseif ip_stage == 11 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 345.0, 0.0)
        call LB_AddEx("J000", -250.0, 0.0, 200.0, 250.0, 0.0, 200.0)
        call LB_AddEx("J000", -125.0, 0.0, 450.0, 125.0, 0.0, 450.0)
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    call LB_Clear()
    call RemoveUnit(lb_farm)
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1400.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
    if ip_stage == 1 then
        call LB_Rows("T00", "T000")
    elseif ip_stage == 2 then
        call LB_Rows("T10", "T101")
    elseif ip_stage == 3 then
        call LB_Stock("INIT", 0)
        call LB_Stock("CLPB", 1)
        call LB_Stock("CLSB", 2)
        call LB_Stock("MBUR", 3)
        call LB_Stock("CHIM", 4)
        call LB_Stock("AFOD", 5)
        call LB_Stock("HWPB", 6)
        call LB_Stock("HWSB", 7)
        call LB_Stock("MFPB", 8)
        call LB_Stock("DRAB", 9)
        call LB_Stock("DRAL", 10)
        call LB_Stock("DRAM", 11)
        call LB_Stock("FORK", 12)
        call LB_Stock("SPLK", 13)
        call LB_Stock("LEAS", 14)
    elseif ip_stage == 4 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
        call LB_Sides()
    else
        call LB_More()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    call SuspendTimeOfDay(true)
    call SetTimeOfDay(12.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(90.0)
endfunction
