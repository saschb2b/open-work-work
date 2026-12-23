// SCENE for input-probe.py on a flat map (#3209): the ground texture under an Ancient of War that uproots, by its age. From
// straight above; the buildings have vertex alpha 0, which leaves their ground textures whole. The figures are the stage and
// the seconds since it began, as the picture was taken. Columns from the left: A made in s1, B made in s2, a Town Hall that
// goes while its ground still comes, and C as old as the map.
//   s1  A is made       s2  B is made
//   s3  A, B and C uproot; a Town Hall is made and removed half a second later
//   s4  A, B and C root where they were
//   s5  all three uproot again, long after their roots took hold
// globals
//     unit array gf_unit
//     texttag gf_tag = null
//     timer gf_clock = null
// endglobals

function GF_Tick takes nothing returns nothing
    call SetTextTagText(gf_tag, I2S(ip_stage) + "  " + R2SW(TimerGetElapsed(gf_clock), 1, 2), 0.06)
endfunction

function GF_One takes integer i, integer id returns nothing
    set gf_unit[i] = CreateUnit(Player(0), id, -704.0 + 448.0 * I2R(i), 128.0, 270.0)
    call SetUnitVertexColor(gf_unit[i], 255, 255, 255, 0)
endfunction

function GF_Gone takes nothing returns nothing
    call RemoveUnit(gf_unit[2])
endfunction

function GF_Order takes string what, boolean place returns nothing
    local integer i = 0
    loop
        exitwhen i > 3
        if i != 2 then
            if place then
                call IssuePointOrder(gf_unit[i], what, -704.0 + 448.0 * I2R(i), 128.0)
            else
                call IssueImmediateOrder(gf_unit[i], what)
            endif
        endif
        set i = i + 1
    endloop
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    call ClearSelection()
    if n == 1 then
        call GF_One(0, 'eaom')
    elseif n == 2 then
        call GF_One(1, 'eaom')
    elseif n == 3 then
        call GF_One(2, 'htow')
        call TimerStart(CreateTimer(), 0.5, false, function GF_Gone)
        call GF_Order("unroot", false)
    elseif n == 4 then
        call GF_Order("root", true)
    elseif n == 5 then
        call GF_Order("unroot", false)
    endif
    call TimerStart(gf_clock, 1000.0, false, null)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    set gf_tag = CreateTextTag()
    call SetTextTagVisibility(gf_tag, true)
    set gf_clock = CreateTimer()
    call TimerStart(gf_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function GF_Tick)
    call GF_One(3, 'eaom')
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
    call SetTextTagPos(gf_tag, -200.0, -420.0, 0.0)
    call IP_Begin(140.0)
endfunction
