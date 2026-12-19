// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3206): units that are busy, dead or unfinished when
// a script gives them a clip.
//   row 1  Footmen paused at stage 1 while they walk east: untouched; "stand"; "attack"; "attack" and then unpaused at
//          stage 3; "walk"
//   row 2  Footmen: "victory" (part of a clip's name); "stand victory" and "defend" taken off, which they do not have;
//          "defend" added and "stand victory", then "defend" added again; dead ones: "stand"; "attack"
//   row 3  Peasants cutting a tree: untouched; "stand"; "death"; idle, stunned: untouched; "attack"
//   row 4  Barracks made at once: "birth"; "death"; "stand work"; Farms that a Peasant builds: untouched; "stand"
// globals
//     unit array sc_unit
//     integer sc_count = 0
// endglobals

function SC_Unit takes integer id, real x, real y returns nothing
    set sc_unit[sc_count] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitX(sc_unit[sc_count], x)
    call SetUnitY(sc_unit[sc_count], y)
    set sc_count = sc_count + 1
endfunction

function SC_Stun takes unit target returns nothing
    local unit king = CreateUnit(Player(1), 'Hmkg', GetUnitX(target) + 60.0, GetUnitY(target) - 160.0, 90.0)
    call SetUnitInvulnerable(king, true)
    call SelectHeroSkill(king, 'AHtb')
    call IssueTargetOrder(king, "thunderbolt", target)
    set king = null
endfunction

function SC_Farm takes nothing returns nothing
    local group units = CreateGroup()
    local unit farm
    call GroupEnumUnitsOfPlayer(units, Player(0), null)
    loop
        set farm = FirstOfGroup(units)
        exitwhen farm == null
        call GroupRemoveUnit(units, farm)
        if GetUnitTypeId(farm) == 'hhou' then
            if GetUnitX(farm) > 350.0 then
                set sc_unit[19] = farm
            else
                set sc_unit[18] = farm
            endif
        endif
    endloop
    call DestroyGroup(units)
    set units = null
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    if ip_stage == 1 then
        loop
            exitwhen i == 5
            call SetUnitMoveSpeed(sc_unit[i], 100.0)
            call IssuePointOrder(sc_unit[i], "move", GetUnitX(sc_unit[i]) + 2000.0, GetUnitY(sc_unit[i]))
            set i = i + 1
        endloop
        call KillUnit(sc_unit[8])
        call KillUnit(sc_unit[9])
        call IssueBuildOrderById(sc_unit[20], 'hhou', GetUnitX(sc_unit[20]), GetUnitY(sc_unit[20]) - 100.0)
        call IssueBuildOrderById(sc_unit[21], 'hhou', GetUnitX(sc_unit[21]), GetUnitY(sc_unit[21]) - 100.0)
        call AddUnitAnimationProperties(sc_unit[7], "defend", true)
        call SC_Stun(sc_unit[13])
        call SC_Stun(sc_unit[14])
    elseif ip_stage == 2 then
        call SC_Farm()
        loop
            exitwhen i == 5
            call PauseUnit(sc_unit[i], true)
            set i = i + 1
        endloop
        call SetUnitAnimation(sc_unit[1], "stand")
        call SetUnitAnimation(sc_unit[2], "attack")
        call SetUnitAnimation(sc_unit[3], "attack")
        call SetUnitAnimation(sc_unit[4], "walk")
        call SetUnitAnimation(sc_unit[5], "victory")
        call SetUnitAnimation(sc_unit[6], "stand victory")
        call AddUnitAnimationProperties(sc_unit[6], "defend", false)
        call SetUnitAnimation(sc_unit[7], "stand victory")
        call AddUnitAnimationProperties(sc_unit[7], "defend", true)
        call SetUnitAnimation(sc_unit[8], "stand")
        call SetUnitAnimation(sc_unit[9], "attack")
        call SetUnitAnimation(sc_unit[11], "stand")
        call SetUnitAnimation(sc_unit[12], "death")
        call SetUnitAnimation(sc_unit[14], "attack")
        call SetUnitAnimation(sc_unit[15], "birth")
        call SetUnitAnimation(sc_unit[16], "death")
        call SetUnitAnimation(sc_unit[17], "stand work")
        call SetUnitAnimation(sc_unit[19], "stand")
    elseif ip_stage == 3 then
        call PauseUnit(sc_unit[3], false)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local destructable tree
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 2000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 2000)
    loop
        exitwhen i == 10
        call SC_Unit('hfoo', -560.0 + 260.0 * I2R(ModuloInteger(i, 5)), 600.0 - 200.0 * I2R(i / 5))
        set i = i + 1
    endloop
    loop
        exitwhen i == 15
        call SC_Unit('hpea', -560.0 + 260.0 * I2R(i - 10), 150.0)
        if i < 13 then
            set tree = CreateDestructable('LTlt', GetUnitX(sc_unit[i]) + 90.0, 60.0, 270.0, 1.0, 0)
            call IssueTargetDestructableOrder(sc_unit[i], "harvest", tree)
        endif
        set i = i + 1
    endloop
    call SC_Unit('hbar', -700.0, -230.0)
    call SC_Unit('hbar', -320.0, -230.0)
    call SC_Unit('hbar', 60.0, -230.0)
    set sc_count = 20
    call SC_Unit('hpea', 280.0, -100.0)
    call SC_Unit('hpea', 520.0, -100.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1700.0, 0.0)
    call SetCameraPosition(0.0, 130.0)
    call IP_Begin(22.0)
    set tree = null
endfunction
