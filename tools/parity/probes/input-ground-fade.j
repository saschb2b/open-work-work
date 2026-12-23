// SCENE for input-probe.py on a flat map (#3209, #2975): how the ground texture under a building comes and goes. From
// straight above; the buildings have vertex alpha 0, which leaves their ground textures whole. A Farm (HSMA, BirthTime 1,
// Decay 10), a Barracks (HMED, 1 and 2), a Town Hall (HTOW, 1 and 2) and an Ancient of War (EMDA, 5 and 2), west to east.
// The figures below them are the seconds since the stage began, as the picture was taken.
//   s1  they are created            s2  they are removed
//   s3  created again               s4  they are killed
//   s5  created again               s6  SetUnitAnimation "death" on the living ones, "stand" after 4 s
//   s7  black mask off, fog on: an enemy's four were made in the fog at s6; a Footman comes beside them
// globals
//     unit array gf_unit
//     texttag gf_tag = null
//     timer gf_clock = null
//     integer gf_side = 0
// endglobals

function GF_Tick takes nothing returns nothing
    call SetTextTagText(gf_tag, I2S(ip_stage) + "  " + R2SW(TimerGetElapsed(gf_clock), 1, 2), 0.06)
endfunction

function GF_Late takes nothing returns nothing
    call SetUnitAnimation(gf_unit[0], "stand")
    call SetUnitAnimation(gf_unit[1], "stand")
    call SetUnitAnimation(gf_unit[2], "stand")
    call SetUnitAnimation(gf_unit[3], "stand")
    call DestroyTimer(GetExpiredTimer())
endfunction

function GF_One takes integer i, integer id, player p returns nothing
    set gf_unit[i] = CreateUnit(p, id, -704.0 + 448.0 * I2R(i), 128.0, 270.0)
    call SetUnitVertexColor(gf_unit[i], 255, 255, 255, 0)
endfunction

function GF_All takes player p returns nothing
    call GF_One(0, 'hhou', p)
    call GF_One(1, 'hbar', p)
    call GF_One(2, 'htow', p)
    call GF_One(3, 'eaom', p)
endfunction

function GF_Remove takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 3
        if gf_unit[i] != null then
            call RemoveUnit(gf_unit[i])
            set gf_unit[i] = null
        endif
        set i = i + 1
    endloop
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    if gf_tag == null then
        set gf_tag = CreateTextTag()
        call SetTextTagPos(gf_tag, -200.0, -420.0, 0.0)
        call SetTextTagVisibility(gf_tag, true)
        set gf_clock = CreateTimer()
        call TimerStart(CreateTimer(), 0.02, true, function GF_Tick)
    endif
    call ClearSelection()
    if n == 1 or n == 3 or n == 5 then
        call GF_Remove()
        call GF_All(Player(0))
    elseif n == 2 then
        call GF_Remove()
    elseif n == 4 then
        loop
            exitwhen i > 3
            call KillUnit(gf_unit[i])
            set i = i + 1
        endloop
    elseif n == 6 then
        loop
            exitwhen i > 3
            call SetUnitAnimation(gf_unit[i], "death")
            set i = i + 1
        endloop
        call TimerStart(CreateTimer(), 4.0, false, function GF_Late)
    elseif n == 7 then
        call GF_Remove()
        call FogEnable(true)
        call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_SHARED_VISION, false)
        call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_SHARED_VISION, false)
        call GF_All(Player(1))
    elseif n == 8 then
        call CreateUnit(Player(0), 'hfoo', 0.0, -200.0, 90.0)
    endif
    call TimerStart(gf_clock, 1000.0, false, null)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(140.0)
endfunction
