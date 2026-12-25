// SCENE for input-probe.py --stock '<flat map>' (#2935): SetUnitLookAt and ResetUnitLookAt. Seven units in a row face the
// camera, the first without a look. A Peasant out of the picture is the target of all, and each unit's offset puts the
// place where it is wanted: straight ahead, half left, right, ahead and high up, behind, ahead and below the ground.
//   s1 bone_head   s2 bone_chest   s3 the same heads walking   s4 the target is gone   s5 reset
//   s6 four other types in the frame that made them   s7 the same calls again   s8 their chests
//   s9 seven types whose head is a bone or a helper of the file   s10 all look behind them   s11 so do their chests
//   s12 other words, all behind: none, chest, nonsense, bone_foot, a chest then a head, bone_head alternate, BONE_CHEST
//   s13 they die
// globals
//     unit array la_u
//     unit la_t = null
//     integer array la_id
// endglobals

function LA_Look takes integer i, string bone, real dx, real dy, real dz returns nothing
    call SetUnitLookAt(la_u[i], bone, la_t, GetUnitX(la_u[i]) + dx - GetUnitX(la_t), GetUnitY(la_u[i]) + dy - GetUnitY(la_t), dz)
endfunction

function LA_All takes string bone returns nothing
    call LA_Look(1, bone, 0.0, -300.0, 90.0)
    call LA_Look(2, bone, 300.0, -300.0, 90.0)
    call LA_Look(3, bone, -300.0, 0.0, 90.0)
    call LA_Look(4, bone, 0.0, -300.0, 500.0)
    call LA_Look(5, bone, 0.0, 300.0, 90.0)
    call LA_Look(6, bone, 0.0, -300.0, -200.0)
endfunction

function LA_Behind takes string bone returns nothing
    local integer i = 0
    loop
        exitwhen i > 6
        call LA_Look(i, bone, 0.0, 300.0, 90.0)
        set i = i + 1
    endloop
endfunction

function LA_Row takes integer a, integer b, integer c, integer d, integer e, integer f, integer g returns nothing
    local integer i = 0
    set la_id[0] = a
    set la_id[1] = b
    set la_id[2] = c
    set la_id[3] = d
    set la_id[4] = e
    set la_id[5] = f
    set la_id[6] = g
    call IP_Clean()
    loop
        exitwhen i > 6
        set la_u[i] = IP_Make(Player(0), la_id[i], -420.0 + 140.0 * i, 0.0, "u" + I2S(i))
        set i = i + 1
    endloop
    set la_t = IP_Make(Player(0), 'hpea', 0.0, 1400.0, "target")
endfunction

function LA_Footmen takes nothing returns nothing
    call LA_Row('hfoo', 'hfoo', 'hfoo', 'hfoo', 'hfoo', 'hfoo', 'hfoo')
endfunction

function LA_Camera takes nothing returns nothing
    call SetCameraPosition(0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 900.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 60.0, 0.0)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    set ip_keep = true
    call LA_Camera()
    if ip_stage == 1 then
        call LA_Footmen()
        call LA_All("bone_head")
    elseif ip_stage == 2 then
        call LA_Footmen()
        call LA_All("bone_chest")
    elseif ip_stage == 3 then
        call LA_Footmen()
        call LA_All("bone_head")
        loop
            exitwhen i > 6
            call IssuePointOrder(la_u[i], "move", GetUnitX(la_u[i]), -260.0)
            set i = i + 1
        endloop
    elseif ip_stage == 4 then
        call RemoveUnit(la_t)
        set la_t = null
    elseif ip_stage == 5 then
        loop
            exitwhen i > 6
            call ResetUnitLookAt(la_u[i])
            set i = i + 1
        endloop
    elseif ip_stage == 6 then
        call LA_Row('Hpal', 'ogru', 'hkni', 'Edem', 'Hpal', 'ogru', 'hkni')
        call LA_All("bone_head")
    elseif ip_stage == 7 then
        call LA_All("bone_head")
    elseif ip_stage == 8 then
        call LA_All("bone_chest")
    elseif ip_stage == 9 then
        call LA_Row('hpea', 'ogru', 'Hamg', 'Emoo', 'edry', 'hkni', 'Hpal')
    elseif ip_stage == 10 then
        call LA_Behind("bone_head")
    elseif ip_stage == 11 then
        call LA_Behind("bone_chest")
    elseif ip_stage == 12 then
        call LA_Footmen()
        call LA_Look(0, "", 0.0, 300.0, 90.0)
        call LA_Look(1, "chest", 0.0, 300.0, 90.0)
        call LA_Look(2, "nonsense", 0.0, 300.0, 90.0)
        call LA_Look(3, "bone_foot", 0.0, 300.0, 90.0)
        call LA_Look(4, "bone_chest", 0.0, 300.0, 90.0)
        call LA_Look(4, "bone_head", 0.0, 300.0, 90.0)
        call LA_Look(5, "bone_head alternate", 0.0, 300.0, 90.0)
        call LA_Look(6, "BONE_CHEST", 0.0, 300.0, 90.0)
    elseif ip_stage == 13 then
        loop
            exitwhen i > 6
            call KillUnit(la_u[i])
            set i = i + 1
        endloop
    endif
    call IP_Row("stage " + I2S(ip_stage))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call FogMaskEnable(false)
    call FogEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call LA_Camera()
    call IP_Begin(90.0)
endfunction
