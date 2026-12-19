//===========================================================================
// PROBE (#2989): what a change of form leaves of a script's colour, in 1.29.2 and here. tint-order.py builds it with
// --probe tint-morph and gives both forms of every unit the same white square on black ground.
// Upper row SetUnitVertexColor 200, 100, 50, 255, lower row the same with alpha 64, from the left:
//    0  Druid of the Claw   1  Druid of the Talon   2  Gargoyle   3  Crypt Fiend   4  ethereal Spirit Walker
//    5  Demon Hunter (Metamorphosis)   6  Alchemist (Chemical Rage)
// Below them two Town Halls, coloured likewise, that become a Keep in phase 1 and a Castle in phase 2 (3 s each).
// By phase (6 s each): 0 before, 1 changed, 2 changed back (5 and 6 wait for their time), 3 coloured anew, 4 changed,
// 5 coloured anew, 6 changed back.
// tint-morph-ready.txt is written as phase 0 begins, tint-morph.txt after phase 6. The result:
// docs/games/warcraft-3/unit-vertex-color.md#script-colours-and-states
//===========================================================================
globals
    constant integer KINDS = 7
    unit array units
    unit array halls
    integer array kind
    string array there
    string array back
    integer phase = 0
endglobals

function B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function Kind takes integer i, integer id, string order, string undo returns nothing
    set kind[i] = id
    set there[i] = order
    set back[i] = undo
endfunction

function Colour takes integer i returns nothing
    if i < KINDS then
        call SetUnitVertexColor(units[i], 200, 100, 50, 255)
    else
        call SetUnitVertexColor(units[i], 200, 100, 50, 64)
    endif
endfunction

function Upgrade takes integer id returns nothing
    call Preload("PR upgrade " + B(IssueImmediateOrderById(halls[0], id)) + " " + B(IssueImmediateOrderById(halls[1], id)))
endfunction

function Each takes nothing returns nothing
    local integer i = 0
    local integer k
    if phase == 1 then
        call Upgrade('hkee')
    elseif phase == 2 then
        call Upgrade('hcas')
    endif
    loop
        exitwhen i == KINDS * 2
        set k = ModuloInteger(i, KINDS)
        if phase == 1 or phase == 4 then
            call Preload("PR change " + I2S(i) + " " + B(IssueImmediateOrder(units[i], there[k])))
        elseif back[k] != "" and (phase == 2 or phase == 6) then
            call Preload("PR back " + I2S(i) + " " + B(IssueImmediateOrder(units[i], back[k])))
        elseif phase == 3 or phase == 5 then
            call Colour(i)
        endif
        set i = i + 1
    endloop
endfunction

function Log takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == KINDS * 2
        call Preload("PR phase " + I2S(phase) + " unit " + I2S(i) + " type " + GetObjectName(GetUnitTypeId(units[i])) + " " + I2S(GetUnitTypeId(units[i])) + " at " + R2SW(GetUnitX(units[i]), 1, 0) + " " + R2SW(GetUnitY(units[i]), 1, 0))
        set i = i + 1
    endloop
    call Preload("PR phase " + I2S(phase) + " hall " + GetObjectName(GetUnitTypeId(halls[0])) + " " + GetObjectName(GetUnitTypeId(halls[1])))
    set phase = phase + 1
endfunction

function Next takes nothing returns nothing
    if phase == 7 then
        call PreloadGenEnd("tint-morph.txt")
        return
    endif
    call Each()
    call TimerStart(CreateTimer(), 5.5, false, function Log)
endfunction

function Start takes nothing returns nothing
    call PreloadGenEnd("tint-morph-ready.txt")
    call TimerStart(CreateTimer(), 6.0, true, function Next)
    call Next()
endfunction

function Setup takes nothing returns nothing
    local integer i = 0
    local integer k
    call Kind(0, 'edoc', "bearform", "unbearform")
    call Kind(1, 'edot', "ravenform", "unravenform")
    call Kind(2, 'ugar', "stoneform", "unstoneform")
    call Kind(3, 'ucry', "burrow", "unburrow")
    call Kind(4, 'ospm', "corporealform", "uncorporealform")
    call Kind(5, 'Edem', "metamorphosis", "")
    call Kind(6, 'Nalc', "chemicalrage", "")
    loop
        exitwhen i == KINDS * 2
        set k = ModuloInteger(i, KINDS)
        set units[i] = CreateUnit(Player(0), kind[k], k * 200.0 - 600.0, I2R(i / KINDS) * -300.0 + 350.0, 270.0)
        call SetUnitAcquireRange(units[i], 0.0)
        call SetUnitState(units[i], UNIT_STATE_MANA, 500.0)
        if k >= 5 then
            call SetHeroLevel(units[i], 10, false)
            call SelectHeroSkill(units[i], 'AEme')
            call SelectHeroSkill(units[i], 'ANcr')
            call SetUnitState(units[i], UNIT_STATE_MANA, 500.0)
        endif
        call Colour(i)
        set i = i + 1
    endloop
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call CreateUnit(Player(0), 'halt', 2000.0, 2000.0, 270.0)
    set halls[0] = CreateUnit(Player(0), 'htow', -320.0, -320.0, 270.0)
    set halls[1] = CreateUnit(Player(0), 'htow', 320.0, -320.0, 270.0)
    call SetUnitVertexColor(halls[0], 200, 100, 50, 255)
    call SetUnitVertexColor(halls[1], 200, 100, 50, 64)
    call SetCameraPosition(0.0, 100.0)
    call TimerStart(CreateTimer(), 2.0, false, function Start)
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-3328.0, -3584.0, 3328.0, 3072.0, -3328.0, 3072.0, 3328.0, -3584.0)
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call TimerStart(CreateTimer(), 2.0, false, function Setup)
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
