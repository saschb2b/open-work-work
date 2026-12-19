// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3206): units whose form carries required animation
// names, and the clip SetUnitAnimation gives them. Stage 1 gives the orders below; the row of a unit is its place.
//   back row    Ancient Protectors, rooted: untouched, "stand", "stand alternate", "walk"
//   middle row  Guard Towers: untouched, "stand", "stand upgrade first", and an Ancient Protector hidden, shown, untouched
//   front row   Peasants with the lumber tag and Footmen with the defend tag: untouched and "stand" each
//   first row   burrowed Crypt Fiend untouched and "stand", Demon Hunters with the alternate tag untouched and "stand"
// globals
//     unit array sc_unit
//     integer sc_count = 0
// endglobals

function SC_Unit takes integer id, real x, real y returns unit
    set sc_unit[sc_count] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitX(sc_unit[sc_count], x)
    call SetUnitY(sc_unit[sc_count], y)
    set sc_count = sc_count + 1
    return sc_unit[sc_count - 1]
endfunction

function Scene_Stage takes nothing returns nothing
    if ip_stage == 1 then
        call SetUnitAnimation(sc_unit[1], "stand")
        call SetUnitAnimation(sc_unit[2], "stand alternate")
        call SetUnitAnimation(sc_unit[3], "walk")
        call SetUnitAnimation(sc_unit[5], "stand")
        call SetUnitAnimation(sc_unit[6], "stand upgrade first")
        call ShowUnit(sc_unit[7], true)
        call SetUnitAnimation(sc_unit[9], "stand")
        call SetUnitAnimation(sc_unit[11], "stand")
        call SetUnitAnimation(sc_unit[13], "stand")
        call SetUnitAnimation(sc_unit[15], "stand")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    loop
        exitwhen i == 4
        call SC_Unit('etrp', -450.0 + 300.0 * I2R(i), 500.0)
        set i = i + 1
    endloop
    call SC_Unit('hgtw', -450.0, 200.0)
    call SC_Unit('hgtw', -150.0, 200.0)
    call SC_Unit('hgtw', 150.0, 200.0)
    call ShowUnit(SC_Unit('etrp', 450.0, 200.0), false)
    call AddUnitAnimationProperties(SC_Unit('hpea', -450.0, -50.0), "lumber", true)
    call AddUnitAnimationProperties(SC_Unit('hpea', -150.0, -50.0), "lumber", true)
    call AddUnitAnimationProperties(SC_Unit('hfoo', 150.0, -50.0), "defend", true)
    call AddUnitAnimationProperties(SC_Unit('hfoo', 450.0, -50.0), "defend", true)
    call SC_Unit('ucrm', -450.0, -250.0)
    call SC_Unit('ucrm', -150.0, -250.0)
    call AddUnitAnimationProperties(SC_Unit('Edem', 150.0, -250.0), "alternate", true)
    call AddUnitAnimationProperties(SC_Unit('Edem', 450.0, -250.0), "alternate", true)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1500.0, 0.0)
    call SetCameraPosition(0.0, 100.0)
    call IP_Begin(14.0)
endfunction
