// SCENE for input-probe.py on the map of shadow-strength.py (#3188): how much a shadow darkens the ground, from straight
// above. Every unit has vertex alpha 0, which leaves its shadow whole.
//   s1  the ground and the baked patches alone
//   s2  Footman (Shadow.blp), Siege Engine's and Red Dragon's shadows, whose middle holds the texture's full alpha
//   s3  buildings, whose shadow textures hold 0 or 255
//   s4  two Paladins on one another: do shadows add up
//   s5  s3 at midnight   s6  s3 at dusk (18:00)   s7  s3 where a Paladin stands in the Barracks' and in a baked shadow
// globals
//     unit array ss_unit
// endglobals

function SS_Unit takes integer i, integer id, real x, real y returns nothing
    if ss_unit[i] != null then
        call RemoveUnit(ss_unit[i])
    endif
    set ss_unit[i] = null
    if id != 0 then
        set ss_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
        call SetUnitPathing(ss_unit[i], false)
        call SetUnitX(ss_unit[i], x)
        call SetUnitY(ss_unit[i], y)
        call PauseUnit(ss_unit[i], true)
        call SetUnitVertexColor(ss_unit[i], 255, 255, 255, 0)
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    call ClearSelection()
    loop
        exitwhen i > 4
        call SS_Unit(i, 0, 0.0, 0.0)
        set i = i + 1
    endloop
    call SetTimeOfDay(12.0)
    if n == 5 then
        call SetTimeOfDay(0.0)
    elseif n == 6 then
        call SetTimeOfDay(18.0)
    endif
    if n == 2 then
        call SS_Unit(0, 'hfoo', -450.0, 0.0)
        call SS_Unit(1, 'Hpal', -150.0, 0.0)
        call SS_Unit(2, 'hbot', 150.0, 0.0)
        call SS_Unit(3, 'nrwm', 500.0, 0.0)
    elseif n == 3 or n >= 5 then
        call SS_Unit(0, 'hbar', -384.0, 0.0)
        call SS_Unit(1, 'hhou', 64.0, 0.0)
        call SS_Unit(2, 'hgtw', 448.0, 0.0)
        if n == 7 then
            call SS_Unit(3, 'Hpal', -190.0, 60.0)
            call SS_Unit(4, 'Hpal', -450.0, 480.0)
        endif
    elseif n == 4 then
        call SS_Unit(0, 'Hpal', -150.0, 0.0)
        call SS_Unit(1, 'Hpal', -150.0, 0.0)
        call SS_Unit(2, 'hbot', 150.0, 0.0)
        call SS_Unit(3, 'hbot', 190.0, 0.0)
    endif
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    call SetCameraPosition(0.0, 150.0)
    call IP_Row("ROW " + I2S(n))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(28.0)
endfunction
