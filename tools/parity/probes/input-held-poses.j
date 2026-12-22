// SCENE for input-probe.py (#2139): what a unit shows while a hold keeps it from its work.
//   columns  untouched; Storm Bolt; Cyclone; Sleep; PauseUnit; Ensnare; Purge
//   row 1  Footmen that hit a Farm
//   row 2  Peasants that cut a tree
//   row 3  Footmen that walk east, slowly
// Stage 1 gives the orders, stage 2 casts the holds, stage 3 takes the pause away.
// globals
//     unit array hp_unit
//     unit array hp_cast
//     string array hp_order
//     integer hp_n = 7
// endglobals

function HP_X takes integer column returns real
    return -660.0 + 220.0 * I2R(column)
endfunction

function HP_Unit takes integer id, integer row, integer column returns unit
    local integer i = row * hp_n + column
    set hp_unit[i] = CreateUnit(Player(0), id, HP_X(column), 520.0 - 330.0 * I2R(row), 270.0)
    call SetUnitX(hp_unit[i], HP_X(column))
    call SetUnitY(hp_unit[i], 520.0 - 330.0 * I2R(row))
    return hp_unit[i]
endfunction

function HP_Caster takes integer row, integer column, integer id, integer skill, string order returns nothing
    local integer i = row * hp_n + column
    set hp_cast[i] = CreateUnit(Player(1), id, HP_X(column) - 40.0, 520.0 - 330.0 * I2R(row) + 130.0, 270.0)
    call SetUnitInvulnerable(hp_cast[i], true)
    call SelectHeroSkill(hp_cast[i], skill)
    call SetUnitState(hp_cast[i], UNIT_STATE_MANA, 500.0)
    call SetUnitVertexColor(hp_cast[i], 255, 255, 255, 60)
    call PauseUnit(hp_cast[i], true)
    set hp_order[i] = order
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    if ip_stage == 1 then
        loop
            exitwhen i == hp_n
            call SetUnitMoveSpeed(hp_unit[2 * hp_n + i], 100.0)
            call IssuePointOrder(hp_unit[2 * hp_n + i], "move", 4000.0, GetUnitY(hp_unit[2 * hp_n + i]))
            set i = i + 1
        endloop
    elseif ip_stage == 2 then
        loop
            exitwhen i == 3 * hp_n
            if hp_cast[i] != null then
                call PauseUnit(hp_cast[i], false)
                if not IssueTargetOrder(hp_cast[i], hp_order[i], hp_unit[i]) then
                    call IP_Row("refused " + hp_order[i])
                endif
            elseif ModuloInteger(i, hp_n) == 4 then
                call PauseUnit(hp_unit[i], true)
            endif
            set i = i + 1
        endloop
    elseif ip_stage == 3 then
        loop
            exitwhen i == 3
            call PauseUnit(hp_unit[i * hp_n + 4], false)
            set i = i + 1
        endloop
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local integer row
    local unit u
    local destructable tree
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerTechResearched(Player(1), 'Roen', 1)
    call SetPlayerTechResearched(Player(1), 'Redt', 2)
    call SetPlayerTechResearched(Player(1), 'Rost', 2)
    loop
        exitwhen i == hp_n
        set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hhou', HP_X(i), 400.0, 270.0)
        call SetUnitX(u, HP_X(i))
        call SetUnitY(u, 400.0)
        call IssueTargetOrder(HP_Unit('hfoo', 0, i), "attack", u)
        set tree = CreateDestructable('LTlt', HP_X(i), 80.0, 270.0, 1.0, 0)
        call IssueTargetDestructableOrder(HP_Unit('hpea', 1, i), "harvest", tree)
        call HP_Unit('hfoo', 2, i)
        set i = i + 1
    endloop
    set row = 0
    loop
        exitwhen row == 3
        call HP_Caster(row, 1, 'Hmkg', 'AHtb', "thunderbolt")
        call HP_Caster(row, 2, 'edot', 'Acyc', "cyclone")
        call HP_Caster(row, 3, 'Udre', 'AUsl', "sleep")
        call HP_Caster(row, 5, 'orai', 'Aens', "ensnare")
        call HP_Caster(row, 6, 'oshm', 'Apg2', "purge")
        set row = row + 1
    endloop
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1700.0, 0.0)
    call SetCameraPosition(0.0, 130.0)
    call IP_Begin(30.0)
    set u = null
    set tree = null
endfunction
