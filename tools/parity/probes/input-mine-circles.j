// SCENE for input-probe.py (#3087): when the five circles round a Haunted Gold Mine go, for mines a script made on
// open ground. Two units of Player 0 stand before the camera, left and right; chat line sN. What happens to them
// happens a second into the stage.
//   s1  two Haunted Gold Mines
//   s2  the same two: the left is removed, the right killed
//   s3  two new ones: the left is hidden (ShowUnit), the right loses Abgm
//   s4  a new one, moved 250 down / a Farm that gets Abgm
//   s5  the same two: the mine gets SetUnitScale 1.5, the Farm loses Abgm
//   s6  two Entangled Gold Mines
//   s7  the same two: the left is removed, the right killed
//   s8  a mine of CreateBlightedGoldmine on a Gold Mine / one on open ground; both are killed
// globals
//     real mc_x = 0.0
//     real mc_y = 0.0
//     unit array mc_u
// endglobals

function MC_Put takes integer slot, integer id returns unit
    set mc_u[slot] = IP_Make(Player(0), id, mc_x - 448.0 + 896.0 * slot, mc_y + 64.0, "u" + I2S(slot))
    return mc_u[slot]
endfunction

function MC_Later takes nothing returns nothing
    if ip_stage == 2 or ip_stage == 7 then
        call RemoveUnit(mc_u[0])
        call KillUnit(mc_u[1])
    elseif ip_stage == 8 then
        call KillUnit(mc_u[0])
        call KillUnit(mc_u[1])
    elseif ip_stage == 3 then
        call ShowUnit(mc_u[0], false)
        call UnitRemoveAbility(mc_u[1], 'Abgm')
    elseif ip_stage == 4 then
        call SetUnitPosition(mc_u[0], GetUnitX(mc_u[0]), GetUnitY(mc_u[0]) - 250.0)
        call UnitAddAbility(mc_u[1], 'Abgm')
    elseif ip_stage == 5 then
        call SetUnitScale(mc_u[0], 1.5, 1.5, 1.5)
        call UnitRemoveAbility(mc_u[1], 'Abgm')
    endif
    call IP_Row("AT " + I2S(R2I(GetUnitX(mc_u[0]))) + " " + I2S(R2I(GetUnitY(mc_u[0]))) + " " + I2S(GetUnitAbilityLevel(mc_u[1], 'Abgm')))
    call DestroyTimer(GetExpiredTimer())
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    set ip_keep = n == 1 or n == 4 or n == 6
    if n == 1 or n == 3 then
        call MC_Put(0, 'ugol')
        call MC_Put(1, 'ugol')
    elseif n == 4 then
        call MC_Put(0, 'ugol')
        call MC_Put(1, 'hhou')
    elseif n == 6 then
        call MC_Put(0, 'egol')
        call MC_Put(1, 'egol')
    elseif n == 8 then
        call IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', mc_x - 448.0, mc_y + 64.0, "gold")
        set mc_u[0] = CreateBlightedGoldmine(Player(0), mc_x - 448.0, mc_y + 64.0, 270.0)
        call MC_Put(1, 'ugol')
    endif
    call TimerStart(CreateTimer(), 1.0, false, function MC_Later)
    call SetCameraPosition(mc_x, mc_y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set mc_x = GetStartLocationX(0)
    set mc_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(mc_x, mc_y)
    call IP_Begin(68.0)
endfunction
