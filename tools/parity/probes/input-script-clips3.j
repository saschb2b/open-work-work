// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3206, #3221): authored and added tags apart, the
// other animation natives, and what ends a clip a script gave.
//   row 1  made in their second form (animProps "alternateex"), untouched: edcm, edtm, Edmm, nmdm, Eilm
//   row 2  edcm "stand"; edcm with "alternate" added; that and "stand"; Scout Tower with "upgrade,first" added; that and "stand"
//   row 3  Peasants with the lumber tag: SetUnitAnimationWithRarity "stand" and "walk", SetUnitAnimationByIndex 0 and 10,
//          QueueUnitAnimation "stand"
//   row 4  the same: "walk lumber", "walk stand", "", "victory" (no such clip), "attack" with "stand" queued
//   row 5  the same after "stand": at stage 2 stop, hold position, pause, hide and show, SetUnitFacing
// globals
//     unit array sc_unit
//     integer sc_count = 0
// endglobals

function SC_Unit takes integer id, string tag returns nothing
    local real x = -520.0 + 260.0 * I2R(ModuloInteger(sc_count, 5))
    local real y = 560.0 - 230.0 * I2R(sc_count / 5)
    set sc_unit[sc_count] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitX(sc_unit[sc_count], x)
    call SetUnitY(sc_unit[sc_count], y)
    if tag != "" then
        call AddUnitAnimationProperties(sc_unit[sc_count], tag, true)
    endif
    set sc_count = sc_count + 1
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 20
    if ip_stage == 1 then
        call SetUnitAnimation(sc_unit[5], "stand")
        call SetUnitAnimation(sc_unit[7], "stand")
        call SetUnitAnimation(sc_unit[9], "stand")
        call SetUnitAnimationWithRarity(sc_unit[10], "stand", RARITY_FREQUENT)
        call SetUnitAnimationWithRarity(sc_unit[11], "walk", RARITY_FREQUENT)
        call SetUnitAnimationByIndex(sc_unit[12], 0)
        call SetUnitAnimationByIndex(sc_unit[13], 10)
        call QueueUnitAnimation(sc_unit[14], "stand")
        call SetUnitAnimation(sc_unit[15], "walk lumber")
        call SetUnitAnimation(sc_unit[16], "walk stand")
        call SetUnitAnimation(sc_unit[17], "")
        call SetUnitAnimation(sc_unit[18], "victory")
        call SetUnitAnimation(sc_unit[19], "attack")
        call QueueUnitAnimation(sc_unit[19], "stand")
        loop
            exitwhen i > 24
            call SetUnitAnimation(sc_unit[i], "stand")
            set i = i + 1
        endloop
    elseif ip_stage == 2 then
        call IssueImmediateOrder(sc_unit[20], "stop")
        call IssueImmediateOrder(sc_unit[21], "holdposition")
        call PauseUnit(sc_unit[22], true)
        call ShowUnit(sc_unit[23], false)
        call ShowUnit(sc_unit[23], true)
        call SetUnitFacing(sc_unit[24], 90.0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 10
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SC_Unit('edcm', "")
    call SC_Unit('edtm', "")
    call SC_Unit('Edmm', "")
    call SC_Unit('nmdm', "")
    call SC_Unit('Eilm', "")
    call SC_Unit('edcm', "")
    call SC_Unit('edcm', "alternate")
    call SC_Unit('edcm', "alternate")
    call SC_Unit('hwtw', "upgrade,first")
    call SC_Unit('hwtw', "upgrade,first")
    loop
        exitwhen i == 25
        call SC_Unit('hpea', "lumber")
        set i = i + 1
    endloop
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1700.0, 0.0)
    call SetCameraPosition(0.0, 80.0)
    call IP_Begin(16.0)
endfunction
