// PROBE (#3349): the places of Mirror Image's illusions round the Blademaster by rank, facing and where he stands in his
// pathing cell, on flat open ground.
// Rows: the rank, the facing at the cast, where he stood from a corner of the 128 grid; then the hero's place 2.5 s later
// and each illusion's in the order in which they entered the map, all from where he stood. The one on his own place is the
// illusion that is gone once he lands.
// Run: tools/oww.py parity image-circle --ensure --timeout 200 --stock <flat map>
//
// globals
//     unit array imc_hero
//     integer array imc_rank
//     integer array imc_face
//     integer array imc_offx
//     integer array imc_offy
//     real array imc_x
//     real array imc_y
//     string array imc_log
//     integer imc_n = 0
// endglobals

function IMC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function IMC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function IMC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("image-circle.txt")
endfunction

function IMC_Off takes real v returns string
    return I2S(R2I(v + 10000.5) - 10000)
endfunction

function IMC_Enter takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = 1
    if not IsUnitIllusion(u) then
        return
    endif
    loop
        exitwhen i > imc_n
        if RAbsBJ(GetUnitX(u) - imc_x[i]) < 300.0 and RAbsBJ(GetUnitY(u) - imc_y[i]) < 300.0 then
            set imc_log[i] = imc_log[i] + " (" + IMC_Off(GetUnitX(u) - imc_x[i]) + "," + IMC_Off(GetUnitY(u) - imc_y[i]) + ")"
            return
        endif
        set i = i + 1
    endloop
endfunction

function IMC_Hero takes integer rank, integer facing, integer offx, integer offy returns nothing
    set imc_n = imc_n + 1
    set imc_x[imc_n] = -2560.0 + 640.0 * ModuloInteger(imc_n - 1, 9) + offx
    set imc_y[imc_n] = 2560.0 - 640.0 * ((imc_n - 1) / 9) + offy
    set imc_hero[imc_n] = CreateUnit(Player(0), 'Obla', imc_x[imc_n], imc_y[imc_n], facing)
    call SetHeroLevel(imc_hero[imc_n], 6, false)
    call SelectHeroSkill(imc_hero[imc_n], 'AOmi')
    if rank > 1 then
        call SelectHeroSkill(imc_hero[imc_n], 'AOmi')
    endif
    if rank > 2 then
        call SelectHeroSkill(imc_hero[imc_n], 'AOmi')
    endif
    call SetUnitPosition(imc_hero[imc_n], imc_x[imc_n], imc_y[imc_n])
    call SetUnitState(imc_hero[imc_n], UNIT_STATE_MANA, 500.0)
    call UnitRemoveAbility(imc_hero[imc_n], 'Aatk')
    set imc_rank[imc_n] = rank
    set imc_face[imc_n] = facing
    set imc_offx[imc_n] = offx
    set imc_offy[imc_n] = offy
    set imc_log[imc_n] = ""
endfunction

function IMC_Rows takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > imc_n
        call Preload("PROBE rank " + I2S(imc_rank[i]) + " facing " + I2S(imc_face[i]) + " at " + I2S(imc_offx[i]) + "," + I2S(imc_offy[i]) + " | (" + IMC_Off(GetUnitX(imc_hero[i]) - imc_x[i]) + "," + IMC_Off(GetUnitY(imc_hero[i]) - imc_y[i]) + ") |" + imc_log[i])
        set i = i + 1
    endloop
    call IMC_End()
endfunction

function IMC_Go takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > imc_n
        set imc_x[i] = GetUnitX(imc_hero[i])
        set imc_y[i] = GetUnitY(imc_hero[i])
        call SetUnitFacingTimed(imc_hero[i], imc_face[i], 0.0)
        call IssueImmediateOrder(imc_hero[i], "mirrorimage")
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 2.5, false, function IMC_Rows)
endfunction

function IMC_Rank takes integer rank returns nothing
    call IMC_Hero(rank, 0, 0, 0)
    call IMC_Hero(rank, 45, 0, 0)
    call IMC_Hero(rank, 90, 0, 0)
    call IMC_Hero(rank, 180, 0, 0)
    call IMC_Hero(rank, 270, 0, 0)
    call IMC_Hero(rank, 300, 0, 0)
    call IMC_Hero(rank, 0, 16, 16)
    call IMC_Hero(rank, 90, 16, 16)
    call IMC_Hero(rank, 180, 16, 16)
    call IMC_Hero(rank, 270, 16, 16)
    call IMC_Hero(rank, 0, 5, 9)
    call IMC_Hero(rank, 90, 5, 9)
    call IMC_Hero(rank, 20, 5, 9)
    call IMC_Hero(rank, 200, 27, 30)
    call IMC_Hero(rank, 110, 40, 70)
endfunction

function IMC_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    local region r = CreateRegion()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 300)
    call SetPlayerMaxHeroesAllowed(100, Player(0))
    call IMC_Rank(1)
    call IMC_Rank(2)
    call IMC_Rank(3)
    call RegionAddRect(r, GetWorldBounds())
    call TriggerRegisterEnterRegion(t, r, null)
    call TriggerAddAction(t, function IMC_Enter)
    call TimerStart(CreateTimer(), 1.0, false, function IMC_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function IMC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function IMC_Run)
endfunction
