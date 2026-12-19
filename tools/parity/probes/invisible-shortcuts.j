//===========================================================================
// PROBE (#2990): does a unit's button at the left edge stay while the unit is invisible?
// From the top: a Blademaster, a second one, a Paladin, and three idle Peasants on the idle-worker button.
//    3 s   the first Blademaster casts Wind Walk
//    6 s   Sorceresses make one Peasant and the Paladin invisible
//    9 s   ShowUnit(false) on the second Blademaster
//   12 s   ShowUnit(false) on another Peasant
// Film it. The result: docs/games/warcraft-3/unit-shortcuts.md
//===========================================================================
globals
    unit array heroes
    unit array peasants
    unit array mages
    integer step = 0
endglobals

function B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function Step takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call Preload("PR wind walk " + B(IssueImmediateOrder(heroes[0], "windwalk")))
    elseif step == 2 then
        call Preload("PR hero invisible " + B(IsUnitInvisible(heroes[0], Player(3))))
        call Preload("PR invisibility " + B(IssueTargetOrder(mages[0], "invisibility", peasants[0])))
        call Preload("PR invisibility " + B(IssueTargetOrder(mages[1], "invisibility", heroes[2])))
    elseif step == 3 then
        call Preload("PR peasant invisible " + B(IsUnitInvisible(peasants[0], Player(3))))
        call Preload("PR paladin invisible " + B(IsUnitInvisible(heroes[2], Player(3))))
        call ShowUnit(heroes[1], false)
    elseif step == 4 then
        call ShowUnit(peasants[1], false)
    elseif step == 6 then
        call PreloadGenEnd("invisible-shortcuts.txt")
    endif
endfunction

function Setup takes nothing returns nothing
    local integer i = 0
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    set heroes[0] = CreateUnit(Player(0), 'Obla', -300.0, 0.0, 270.0)
    call SelectHeroSkill(heroes[0], 'AOwk')
    set heroes[1] = CreateUnit(Player(0), 'Obla', -100.0, 0.0, 270.0)
    set heroes[2] = CreateUnit(Player(0), 'Hpal', 100.0, 0.0, 270.0)
    loop
        exitwhen i == 3
        set peasants[i] = CreateUnit(Player(0), 'hpea', i * 150.0 - 300.0, -300.0, 270.0)
        set mages[i] = CreateUnit(Player(0), 'hsor', i * 150.0 - 300.0, 300.0, 270.0)
        call SetUnitState(mages[i], UNIT_STATE_MANA, 200.0)
        set i = i + 1
    endloop
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 3.0, true, function Step)
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-3328.0, -3584.0, 3328.0, 3072.0, -3328.0, 3072.0, 3328.0, -3584.0)
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 1.0, false, function Setup)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
endfunction
