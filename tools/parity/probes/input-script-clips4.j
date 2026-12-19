// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3206): "walk", tags written with a space, clips by
// index and tags added while a script's clip plays.
//   row 1  Footmen: "walk"; paused and "walk"; holding position and "walk"; walking east and "stand"; the same and "attack"
//   row 2  Scout Towers: "upgrade first" added; that and "stand"; "stand upgrade first". Guard Towers: "upgrade first"
//          taken off; that and "stand"
//   row 3  Peasants with the lumber tag: index 8, index 99, index -1; "attack" queued, "walk" queued
//   row 4  Peasants with the lumber tag: "stand" and "gold" added; "attack" and the tag taken off; "stand lumber"; "death"
//          and "stand" queued; a Peasant with the gold tag: "stand lumber"
// globals
//     unit array sc_unit
//     integer sc_count = 0
// endglobals

function SC_Unit takes integer id, string tag, boolean add returns nothing
    local real x = -520.0 + 260.0 * I2R(ModuloInteger(sc_count, 5))
    local real y = 500.0 - 230.0 * I2R(sc_count / 5)
    set sc_unit[sc_count] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitX(sc_unit[sc_count], x)
    call SetUnitY(sc_unit[sc_count], y)
    if tag != "" then
        call AddUnitAnimationProperties(sc_unit[sc_count], tag, add)
    endif
    set sc_count = sc_count + 1
endfunction

function Scene_Stage takes nothing returns nothing
    if ip_stage == 1 then
        call IssuePointOrder(sc_unit[3], "move", 1200.0, GetUnitY(sc_unit[3]))
        call IssuePointOrder(sc_unit[4], "move", 1500.0, GetUnitY(sc_unit[4]))
        call IssueImmediateOrder(sc_unit[2], "holdposition")
        call PauseUnit(sc_unit[1], true)
    elseif ip_stage == 2 then
        call SetUnitAnimation(sc_unit[0], "walk")
        call SetUnitAnimation(sc_unit[1], "walk")
        call SetUnitAnimation(sc_unit[2], "walk")
        call SetUnitAnimation(sc_unit[3], "stand")
        call SetUnitAnimation(sc_unit[4], "attack")
        call SetUnitAnimation(sc_unit[6], "stand")
        call SetUnitAnimation(sc_unit[7], "stand upgrade first")
        call SetUnitAnimation(sc_unit[9], "stand")
        call SetUnitAnimationByIndex(sc_unit[10], 8)
        call SetUnitAnimationByIndex(sc_unit[11], 99)
        call SetUnitAnimationByIndex(sc_unit[12], -1)
        call QueueUnitAnimation(sc_unit[13], "attack")
        call QueueUnitAnimation(sc_unit[14], "walk")
        call SetUnitAnimation(sc_unit[15], "stand")
        call AddUnitAnimationProperties(sc_unit[15], "gold", true)
        call SetUnitAnimation(sc_unit[16], "attack")
        call AddUnitAnimationProperties(sc_unit[16], "lumber", false)
        call SetUnitAnimation(sc_unit[17], "stand lumber")
        call SetUnitAnimation(sc_unit[18], "death")
        call QueueUnitAnimation(sc_unit[18], "stand")
        call SetUnitAnimation(sc_unit[19], "stand lumber")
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
        exitwhen i == 5
        call SC_Unit('hfoo', "", true)
        set i = i + 1
    endloop
    call SC_Unit('hwtw', "upgrade first", true)
    call SC_Unit('hwtw', "upgrade first", true)
    call SC_Unit('hwtw', "", true)
    call SC_Unit('hgtw', "upgrade first", false)
    call SC_Unit('hgtw', "upgrade first", false)
    set i = 10
    loop
        exitwhen i == 19
        call SC_Unit('hpea', "lumber", true)
        set i = i + 1
    endloop
    call SC_Unit('hpea', "gold", true)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1600.0, 0.0)
    call SetCameraPosition(100.0, 120.0)
    call IP_Begin(16.0)
endfunction
