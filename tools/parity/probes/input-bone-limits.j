// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3144): models with more bones than ours could hold.
//   s1, s2  Tranquility's effect, one mesh on 144 bones, 1.5 and 4 seconds old, from the usual camera
//   s3, s4  Knight, Centaur Outrunner, Mammoth and Ancient Protector, whose joints hang on five to eight bones, close by
// globals
//     effect bl_rain = null
//     unit array bl_unit
// endglobals

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    if ip_stage == 1 then
        set bl_rain = AddSpecialEffect("Abilities\\Spells\\NightElf\\Tranquility\\Tranquility.mdl", 0.0, 150.0)
    elseif ip_stage == 3 then
        call DestroyEffect(bl_rain)
        loop
            exitwhen i == 4
            call ShowUnit(bl_unit[i], true)
            call SetUnitAnimation(bl_unit[i], "stand")
            set i = i + 1
        endloop
    endif
    call SetCameraField(CAMERA_FIELD_ZOFFSET, 0.0, 0.0)
    if ip_stage >= 3 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 330.0, 0.0)
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 700.0, 0.0)
        call SetCameraPosition(0.0, 60.0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    set bl_unit[0] = CreateUnit(Player(0), 'hkni', -260.0, 40.0, 270.0)
    set bl_unit[1] = CreateUnit(Player(0), 'ncen', -90.0, 40.0, 270.0)
    set bl_unit[2] = CreateUnit(Player(0), 'nmam', 90.0, 40.0, 270.0)
    set bl_unit[3] = CreateUnit(Player(0), 'etrp', 280.0, 40.0, 270.0)
    loop
        exitwhen i == 4
        call SetUnitState(bl_unit[i], UNIT_STATE_LIFE, 1000.0)
        call ShowUnit(bl_unit[i], false)
        set i = i + 1
    endloop
    call IP_Begin(14.0)
endfunction
