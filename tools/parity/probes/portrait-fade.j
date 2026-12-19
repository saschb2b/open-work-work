//===========================================================================
// PROBE (#2943): the tints of faded units and of their portraits in 1.29.2. portrait-fade.py makes the units white
// squares, so a colour on screen is the tint. Every 4 s the next unit is selected alone and gets its effect:
//   0 plain                 1 SetUnitVertexColor alpha 128    2 Permanent Invisibility (Apiv)   3 Ghost (Agho)
//   4 Invisibility (Binv)   5 Wind Walk (BOwk)                6 Banish (BHbn)                   7 own illusion
//   8 ally's Apiv           9 alpha 64 and Apiv              10 Apiv and Banish
//  11 SetUnitVertexColor 128, 128, 255, 200 and Banish
//  12 plain, Apiv after 2 s while it stays selected          13 the same unit, Apiv removed after 2 s
//  14 Shadow Meld ordered as midnight comes                  15 the same unit walks and melds again after 2 s
//  16 Phase Shift         17 an ethereal Spirit Walker      18 a Shade
// They stand in rows of six, 0 at the top left. The log has the time of every change of IsUnitInvisible.
// portrait-fade-ready.txt is written as the first is selected, portrait-fade.txt after the last.
// The result: docs/games/warcraft-3/unit-vertex-color.md#faded-units-and-their-portraits
//===========================================================================
globals
    constant integer STEPS = 19
    unit array units
    boolean array hidden
    unit sorceress
    unit mage
    integer step = 0
    integer ticks = 0
endglobals

function B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function Illusion takes nothing returns nothing
    if IsUnitIllusion(GetEnteringUnit()) then
        set units[7] = GetEnteringUnit()
        call SetUnitPosition(units[7], -500.0, 150.0)
        call UnitAddAbility(units[7], 'Abun')
    endif
endfunction

function Watch takes nothing returns nothing
    local integer i = 0
    local boolean now
    set ticks = ticks + 1
    loop
        exitwhen i == STEPS
        set now = IsUnitInvisible(units[i], Player(3))
        if now != hidden[i] then
            set hidden[i] = now
            call Preload("PR " + R2SW(ticks * 0.05, 1, 2) + " step " + I2S(step) + " unit " + I2S(i) + " invisible " + B(now))
        endif
        set i = i + 1
    endloop
endfunction

function Middle takes nothing returns nothing
    call Preload("PR " + R2SW(ticks * 0.05, 1, 2) + " step " + I2S(step) + " middle, selected " + B(IsUnitSelected(units[step], Player(0))))
    if step == 12 then
        call UnitAddAbility(units[12], 'Apiv')
    elseif step == 13 then
        call UnitRemoveAbility(units[13], 'Apiv')
    elseif step == 15 then
        call Preload("PR meld " + B(IssueImmediateOrder(units[15], "ambush")))
    elseif step == 16 then
        call Preload("PR phase shift " + B(IssueImmediateOrder(units[16], "phaseshift")))
    endif
endfunction

function Last takes nothing returns nothing
    call Preload("PR " + R2SW(ticks * 0.05, 1, 2) + " step " + I2S(step) + " last, BHbn " + I2S(GetUnitAbilityLevel(units[step], 'BHbn')) + " BOwk " + I2S(GetUnitAbilityLevel(units[step], 'BOwk')) + " Bpsh " + I2S(GetUnitAbilityLevel(units[step], 'Bpsh')) + " illusion " + B(IsUnitIllusion(units[step])))
    set step = step + 1
endfunction

function Step takes nothing returns nothing
    if step == STEPS then
        call PreloadGenEnd("portrait-fade.txt")
        return
    endif
    if step == 4 then
        call Preload("PR invisibility " + B(IssueTargetOrder(sorceress, "invisibility", units[4])))
    elseif step == 5 then
        call Preload("PR wind walk " + B(IssueImmediateOrder(units[5], "windwalk")))
    elseif step == 6 or step == 10 or step == 11 then
        call UnitResetCooldown(mage)
        call Preload("PR banish " + B(IssueTargetOrder(mage, "banish", units[step])))
    elseif step == 14 then
        call SetTimeOfDay(0.0)
        call Preload("PR meld " + B(IssueImmediateOrder(units[14], "ambush")))
    elseif step == 15 then
        call IssuePointOrder(units[15], "move", -250.0, -60.0)
    elseif step == 16 then
        call SetTimeOfDay(12.0)
    endif
    if step != 13 and step != 15 then
        call ClearSelection()
        call SelectUnit(units[step], true)
    endif
    if step == 0 then
        call PreloadGenEnd("portrait-fade-ready.txt")
    endif
    call TimerStart(CreateTimer(), 2.0, false, function Middle)
    call TimerStart(CreateTimer(), 3.8, false, function Last)
endfunction

function Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 4.0, true, function Step)
    call Step()
endfunction

function Make takes integer i, integer player_number, integer id returns nothing
    set units[i] = CreateUnit(Player(player_number), id, I2R(ModuloInteger(i, 6)) * 250.0 - 750.0, I2R(i / 6) * -250.0 + 400.0, 270.0)
    call SetUnitAcquireRange(units[i], 0.0)
    call UnitAddAbility(units[i], 'Abun')
endfunction

function Setup takes nothing returns nothing
    local trigger entered = CreateTrigger()
    local region everywhere = CreateRegion()
    local unit carrier = CreateUnit(Player(0), 'Hpal', -1000.0, 400.0, 0.0)
    local item wand
    local integer i = 0
    call RegionAddRect(everywhere, bj_mapInitialPlayableArea)
    call TriggerRegisterEnterRegion(entered, everywhere, null)
    call TriggerAddAction(entered, function Illusion)
    loop
        exitwhen i == 15
        if i == 8 then
            call Make(i, 1, 'hfoo')
        elseif i == 5 then
            call Make(i, 0, 'Obla')
            call SelectHeroSkill(units[i], 'AOwk')
        elseif i != 13 and i != 7 then
            call Make(i, 0, 'hfoo')
        endif
        set i = i + 1
    endloop
    set units[13] = units[12]
    set units[15] = units[14]
    call Make(16, 0, 'efdr')
    call Make(17, 0, 'ospm')
    call Make(18, 0, 'ushd')
    call SetUnitVertexColor(units[1], 255, 255, 255, 128)
    call SetUnitVertexColor(units[9], 255, 255, 255, 64)
    call SetUnitVertexColor(units[11], 128, 128, 255, 200)
    call UnitAddAbility(units[2], 'Apiv')
    call UnitAddAbility(units[3], 'Agho')
    call UnitAddAbility(units[8], 'Apiv')
    call UnitAddAbility(units[9], 'Apiv')
    call UnitAddAbility(units[10], 'Apiv')
    call UnitAddAbility(units[14], 'Ashm')
    set sorceress = CreateUnit(Player(0), 'hsor', 900.0, 400.0, 180.0)
    call SetUnitState(sorceress, UNIT_STATE_MANA, 500.0)
    set mage = CreateUnit(Player(0), 'Hblm', 100.0, -400.0, 90.0)
    call SetHeroLevel(mage, 10, false)
    call SelectHeroSkill(mage, 'AHbn')
    call SetUnitState(mage, UNIT_STATE_MANA, 500.0)
    set wand = UnitAddItemById(carrier, 'will')
    call Preload("PR wand " + B(UnitUseItemTarget(carrier, wand, units[0])))
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 0.05, true, function Watch)
    call TimerStart(CreateTimer(), 3.0, false, function Start)
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-3328.0, -3584.0, 3328.0, 3072.0, -3328.0, 3072.0, 3328.0, -3584.0)
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_ALLIED_VISION)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED_VISION)
    call TimerStart(CreateTimer(), 2.0, false, function Setup)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 0)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_NONE)
    call SetPlayerTeam(Player(1), 1)
endfunction
