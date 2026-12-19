// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3206): paused units, walking and fighting units,
// and several clips queued.
//   row 1  Footmen, paused at stage 1: untouched; "stand victory"; "attack"; "death"; paused while walking east
//   row 2  Footmen that walk east slowly: "stand"; "attack"; "attack" queued; index 2; untouched
//   row 3  idle Footmen: "attack" with "attack" and "stand victory" queued; "attack"; "death"; "stand victory" with
//          "attack" queued; "attack" with ResetUnitAnimation's "stand" a second later
//   row 4  Footmen that fight an own Farm: untouched, "stand victory", "death"; a Footman with the defend tag: "attack", and
//          one that gets it 0.3 seconds after "attack"
// globals
//     unit array sc_unit
//     integer sc_count = 0
// endglobals

function SC_Unit takes real x, real y returns nothing
    set sc_unit[sc_count] = CreateUnit(Player(0), 'hfoo', x, y, 270.0)
    call SetUnitX(sc_unit[sc_count], x)
    call SetUnitY(sc_unit[sc_count], y)
    set sc_count = sc_count + 1
endfunction

function SC_Walk takes integer i returns nothing
    call SetUnitMoveSpeed(sc_unit[i], 100.0)
    call IssuePointOrder(sc_unit[i], "move", GetUnitX(sc_unit[i]) + 2000.0, GetUnitY(sc_unit[i]))
endfunction

function SC_Later takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call AddUnitAnimationProperties(sc_unit[19], "defend", true)
endfunction

function SC_Reset takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call ResetUnitAnimation(sc_unit[14])
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    if ip_stage == 1 then
        call SC_Walk(4)
        loop
            exitwhen i == 5
            call SC_Walk(5 + i)
            if i < 3 then
                call IssueTargetOrder(sc_unit[15 + i], "attack", CreateUnit(Player(0), 'hhou', GetUnitX(sc_unit[15 + i]) + 90.0, GetUnitY(sc_unit[15 + i]) - 90.0, 270.0))
            endif
            set i = i + 1
        endloop
    elseif ip_stage == 2 then
        loop
            exitwhen i == 5
            call PauseUnit(sc_unit[i], true)
            set i = i + 1
        endloop
        call SetUnitAnimation(sc_unit[1], "stand victory")
        call SetUnitAnimation(sc_unit[2], "attack")
        call SetUnitAnimation(sc_unit[3], "death")
        call SetUnitAnimation(sc_unit[5], "stand")
        call SetUnitAnimation(sc_unit[6], "attack")
        call QueueUnitAnimation(sc_unit[7], "attack")
        call SetUnitAnimationByIndex(sc_unit[8], 2)
        call SetUnitAnimation(sc_unit[10], "attack")
        call QueueUnitAnimation(sc_unit[10], "attack")
        call QueueUnitAnimation(sc_unit[10], "stand victory")
        call SetUnitAnimation(sc_unit[11], "attack")
        call SetUnitAnimation(sc_unit[12], "death")
        call SetUnitAnimation(sc_unit[13], "stand victory")
        call QueueUnitAnimation(sc_unit[13], "attack")
        call SetUnitAnimation(sc_unit[14], "attack")
        call SetUnitAnimation(sc_unit[16], "stand victory")
        call SetUnitAnimation(sc_unit[17], "death")
        call AddUnitAnimationProperties(sc_unit[18], "defend", true)
        call SetUnitAnimation(sc_unit[18], "attack")
        call SetUnitAnimation(sc_unit[19], "attack")
        call TimerStart(CreateTimer(), 0.3, false, function SC_Later)
        call TimerStart(CreateTimer(), 1.0, false, function SC_Reset)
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
        call SC_Unit(-520.0 + 260.0 * I2R(i), 400.0)
        set i = i + 1
    endloop
    call SC_Unit(450.0, 400.0)
    set i = 0
    loop
        exitwhen i == 15
        call SC_Unit(-560.0 + 260.0 * I2R(ModuloInteger(i, 5)), 190.0 - 180.0 * I2R(i / 5))
        set i = i + 1
    endloop
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1350.0, 0.0)
    call SetCameraPosition(60.0, 120.0)
    call IP_Begin(16.0)
endfunction
