// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3206): other clips than "stand", towers and halls,
// and what comes after SetUnitAnimation. Stage 1 gives the clips, stage 2 the later calls, stage 3 a move.
//   row 1  Keeps: untouched, "stand"; Guard Towers: "stand upgrade second", "stand ready attack", "stand upgrade third"
//   row 2  Ancient Protectors: "walk", "attack", "death", "morph", "spell"
//   row 3  Peasants with the lumber tag: "walk", "attack", "death", "stand work"; a Peasant without it: "stand lumber"
//   row 4  Peasants with the tag and "stand", then at stage 2: nothing, ResetUnitAnimation, the tag taken off and given
//          again, QueueUnitAnimation "stand"; a Peasant without it: "stand", then the tag
//   row 5  burrowed Crypt Fiends: "attack", "walk"; Demon Hunters with the alternate tag: "walk", "attack", "stand ready"
// globals
//     unit array sc_unit
//     integer sc_count = 0
// endglobals

function SC_Unit takes integer id, string tag returns nothing
    local real x = -520.0 + 260.0 * I2R(ModuloInteger(sc_count, 5))
    local real y = 560.0 - 250.0 * I2R(sc_count / 5)
    set sc_unit[sc_count] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitX(sc_unit[sc_count], x)
    call SetUnitY(sc_unit[sc_count], y)
    if tag != "" then
        call AddUnitAnimationProperties(sc_unit[sc_count], tag, true)
    endif
    set sc_count = sc_count + 1
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 15
    if ip_stage == 1 then
        call SetUnitAnimation(sc_unit[1], "stand")
        call SetUnitAnimation(sc_unit[2], "stand upgrade second")
        call SetUnitAnimation(sc_unit[3], "stand ready attack")
        call SetUnitAnimation(sc_unit[4], "stand upgrade third")
        call SetUnitAnimation(sc_unit[5], "walk")
        call SetUnitAnimation(sc_unit[6], "attack")
        call SetUnitAnimation(sc_unit[7], "death")
        call SetUnitAnimation(sc_unit[8], "morph")
        call SetUnitAnimation(sc_unit[9], "spell")
        call SetUnitAnimation(sc_unit[10], "walk")
        call SetUnitAnimation(sc_unit[11], "attack")
        call SetUnitAnimation(sc_unit[12], "death")
        call SetUnitAnimation(sc_unit[13], "stand work")
        call SetUnitAnimation(sc_unit[14], "stand lumber")
        loop
            exitwhen i > 19
            call SetUnitAnimation(sc_unit[i], "stand")
            set i = i + 1
        endloop
        call SetUnitAnimation(sc_unit[20], "attack")
        call SetUnitAnimation(sc_unit[21], "walk")
        call SetUnitAnimation(sc_unit[22], "walk")
        call SetUnitAnimation(sc_unit[23], "attack")
        call SetUnitAnimation(sc_unit[24], "stand ready")
    elseif ip_stage == 2 then
        call ResetUnitAnimation(sc_unit[16])
        call AddUnitAnimationProperties(sc_unit[17], "lumber", false)
        call AddUnitAnimationProperties(sc_unit[17], "lumber", true)
        call QueueUnitAnimation(sc_unit[18], "stand")
        call AddUnitAnimationProperties(sc_unit[19], "lumber", true)
    elseif ip_stage == 3 then
        call IssuePointOrder(sc_unit[15], "move", GetUnitX(sc_unit[15]) + 60.0, GetUnitY(sc_unit[15]))
        call IssuePointOrder(sc_unit[21], "move", GetUnitX(sc_unit[21]) + 60.0, GetUnitY(sc_unit[21]))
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
        exitwhen i == 25
        if i < 2 then
            call SC_Unit('hkee', "")
        elseif i < 5 then
            call SC_Unit('hgtw', "")
        elseif i < 10 then
            call SC_Unit('etrp', "")
        elseif i == 14 or i == 19 then
            call SC_Unit('hpea', "")
        elseif i < 20 then
            call SC_Unit('hpea', "lumber")
        elseif i < 22 then
            call SC_Unit('ucrm', "")
        else
            call SC_Unit('Edem', "alternate")
        endif
        set i = i + 1
    endloop
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1800.0, 0.0)
    call SetCameraPosition(0.0, 60.0)
    call IP_Begin(20.0)
endfunction
