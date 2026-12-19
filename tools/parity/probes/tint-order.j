//===========================================================================
// PROBE (#2989): what is left of a script's colour under a state's tint, in 1.29.2 and here. tint-order.py makes every
// unit a white square on black ground, so a colour on screen is the tint times its alpha. C is SetUnitVertexColor 200,
// 100, 50, 255, c the same with alpha 64, T a type whose UnitUI colour is 50, 100, 200. Nine units a row, from the top
// left. By phase (6 s each):
//        phase 0      phase 1 (6 s)     phase 2 (12 s)   phase 3 (18 s)
//    0   plain        -                 -                -
//    1   c            -                 -                -
//    2   c            Apiv              -                Apiv removed
//    3   C            Apiv              c                Apiv removed
//    4   plain        Banish            c                Banish removed
//    5   c            Banish            -                Banish removed
//    6   C            Invisibility      c                Invisibility removed
//    7   c            Wind Walk         -                BOwk removed
//    8   c            Shadow Meld       -                Ashm removed
//    9   T            -                 -                -
//   10   T            Apiv              -                Apiv removed
//   11   T            Banish            -                Banish removed
//   12   c            Agho              -                Agho removed
//   13   enemy's c    Apiv, detected by an own Shade      Apiv removed
//   14   plain        Apiv and Banish   C                Apiv removed, Banish stays
//   15   c, a Faerie Dragon             Phase Shift      -
//   16   c, a Spirit Walker in ethereal form (ospm)      corporeal form
//   17   C, alpha 0   Apiv              -                Apiv removed
//   18   illusion of a c unit           -                -
//   19   illusion of a T unit           -                -
//   20   illusion of a plain unit       c                -
//   21   c, a Blademaster               dies             revived
//   22   C            Apiv              white            Apiv removed
//   23   c, a Druid of the Claw         bear form        -
//   24   own illusion of a plain unit   Banish           Banish removed
//   25   the enemy's illusion of a c unit                -
// tint-order-ready.txt is written as phase 0 begins, tint-order.txt after phase 3. The result:
// docs/games/warcraft-3/unit-vertex-color.md#script-colours-and-states
//===========================================================================
globals
    constant integer COUNT = 26
    constant integer TYPED = 'h000'
    unit array units
    unit array mages
    unit sorceress
    integer phase = 0
    integer illusions = 0
endglobals

function B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function X takes integer i returns real
    return ModuloInteger(i, 9) * 170.0 - 660.0
endfunction

function Y takes integer i returns real
    return I2R(i / 9) * -200.0 + 420.0
endfunction

function C takes unit u, integer alpha returns nothing
    call SetUnitVertexColor(u, 200, 100, 50, alpha)
endfunction

function Quiet takes unit u returns nothing
    call SetUnitAcquireRange(u, 0.0)
    call UnitAddAbility(u, 'Abun')
endfunction

function Illusion takes nothing returns nothing
    local unit u = GetEnteringUnit()
    local integer i = 18 + illusions
    if IsUnitIllusion(u) and GetOwningPlayer(u) == Player(3) then
        set i = 25
    elseif IsUnitIllusion(u) and illusions < 4 then
        set illusions = illusions + 1
        if i == 21 then
            set i = 24
        endif
    else
        return
    endif
    set units[i] = u
    call SetUnitPosition(u, X(i), Y(i))
    call SetUnitFacing(u, 270.0)
    call Quiet(u)
endfunction

function Make takes integer i, integer player_number, integer id returns nothing
    set units[i] = CreateUnit(Player(player_number), id, X(i), Y(i), 270.0)
    call Quiet(units[i])
endfunction

function Mage takes integer m, integer i returns nothing
    set mages[m] = CreateUnit(Player(0), 'Hblm', X(i), 1000.0, 270.0)
    call SetHeroLevel(mages[m], 10, false)
    call SelectHeroSkill(mages[m], 'AHbn')
    call SelectHeroSkill(mages[m], 'AHbn')
    call SelectHeroSkill(mages[m], 'AHbn')
    call SetUnitState(mages[m], UNIT_STATE_MANA, 500.0)
endfunction

function Wand takes integer p, integer id, real x, boolean colour returns nothing
    local unit carrier = CreateUnit(Player(p), 'Hpal', x, -750.0, 90.0)
    local unit source = CreateUnit(Player(p), id, x, -600.0, 270.0)
    if colour then
        call C(source, 64)
    endif
    call Quiet(source)
    call Preload("PR wand " + B(UnitUseItemTarget(carrier, UnitAddItemById(carrier, 'will'), source)))
endfunction

function Banish takes integer m, integer i returns nothing
    call Preload("PR banish " + I2S(i) + " " + B(IssueTargetOrder(mages[m], "banish", units[i])))
endfunction

function Log takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == COUNT
        call Preload("PR phase " + I2S(phase) + " unit " + I2S(i) + " invisible " + B(IsUnitInvisible(units[i], Player(4))) + " BHbn " + I2S(GetUnitAbilityLevel(units[i], 'BHbn')) + " illusion " + B(IsUnitIllusion(units[i])) + " visible " + B(IsUnitVisible(units[i], Player(0))) + " type " + GetObjectName(GetUnitTypeId(units[i])) + " at " + R2SW(GetUnitX(units[i]), 1, 0) + " " + R2SW(GetUnitY(units[i]), 1, 0))
        set i = i + 1
    endloop
    set phase = phase + 1
endfunction

function Invisible takes boolean add returns nothing
    local integer i = 0
    loop
        exitwhen i == COUNT
        if i == 2 or i == 3 or i == 10 or i == 13 or i == 14 or i == 17 or i == 22 then
            if add then
                call UnitAddAbility(units[i], 'Apiv')
            else
                call UnitRemoveAbility(units[i], 'Apiv')
            endif
        endif
        set i = i + 1
    endloop
endfunction

function Next takes nothing returns nothing
    if phase == 1 then
        call Invisible(true)
        call UnitAddAbility(units[12], 'Agho')
        call UnitAddAbility(units[8], 'Ashm')
        call Preload("PR meld " + B(IssueImmediateOrder(units[8], "ambush")))
        call Preload("PR wind walk " + B(IssueImmediateOrder(units[7], "windwalk")))
        call Preload("PR invisibility " + B(IssueTargetOrder(sorceress, "invisibility", units[6])))
        call Banish(0, 4)
        call Banish(1, 5)
        call Banish(2, 11)
        call Banish(3, 14)
        call KillUnit(units[21])
    elseif phase == 2 then
        call C(units[3], 64)
        call C(units[4], 64)
        call C(units[6], 64)
        call C(units[14], 255)
        call C(units[20], 64)
        call Banish(4, 24)
        call Preload("PR bear " + B(IssueImmediateOrder(units[23], "bearform")))
        call SetUnitVertexColor(units[22], 255, 255, 255, 255)
        call Preload("PR phase shift " + B(IssueImmediateOrder(units[15], "phaseshift")))
    elseif phase == 3 then
        call Invisible(false)
        call UnitRemoveAbility(units[12], 'Agho')
        call UnitRemoveAbility(units[8], 'Ashm')
        call UnitRemoveAbility(units[7], 'BOwk')
        call UnitRemoveAbility(units[6], 'Binv')
        call UnitRemoveAbility(units[4], 'BHbn')
        call UnitRemoveAbility(units[5], 'BHbn')
        call UnitRemoveAbility(units[11], 'BHbn')
        call UnitRemoveAbility(units[24], 'BHbn')
        call Preload("PR corporeal " + B(IssueImmediateOrder(units[16], "uncorporealform")) + " " + B(IssueImmediateOrder(units[16], "corporealform")))
        call Preload("PR revive " + B(ReviveHero(units[21], X(21), Y(21), false)))
    elseif phase == 4 then
        call PreloadGenEnd("tint-order.txt")
        return
    endif
    call TimerStart(CreateTimer(), 5.5, false, function Log)
endfunction

function Start takes nothing returns nothing
    call PreloadGenEnd("tint-order-ready.txt")
    call TimerStart(CreateTimer(), 6.0, true, function Next)
    call Next()
endfunction

function Setup takes nothing returns nothing
    local trigger entered = CreateTrigger()
    local region everywhere = CreateRegion()
    local integer i = 0
    call RegionAddRect(everywhere, bj_mapInitialPlayableArea)
    call TriggerRegisterEnterRegion(entered, everywhere, null)
    call TriggerAddAction(entered, function Illusion)
    loop
        exitwhen i == COUNT
        if i == 7 or i == 21 then
            call Make(i, 0, 'Obla')
            call SelectHeroSkill(units[i], 'AOwk')
        elseif i == 13 then
            call Make(i, 3, 'hfoo')
        elseif i == 15 then
            call Make(i, 0, 'efdr')
        elseif i == 16 then
            call Make(i, 0, 'ospm')
        elseif i == 23 then
            call Make(i, 0, 'edoc')
        elseif i >= 9 and i <= 11 then
            call Make(i, 0, TYPED)
        elseif i < 18 or i == 22 then
            call Make(i, 0, 'hfoo')
        endif
        set i = i + 1
    endloop
    call CreateUnit(Player(0), 'ushd', X(13), -450.0, 0.0)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call Mage(0, 4)
    call Mage(1, 5)
    call Mage(2, 11)
    call Mage(3, 14)
    call Mage(4, 24)
    set sorceress = CreateUnit(Player(0), 'hsor', X(6), 1000.0, 270.0)
    call SetUnitState(sorceress, UNIT_STATE_MANA, 500.0)
    call C(units[1], 64)
    call C(units[2], 64)
    call C(units[3], 255)
    call C(units[5], 64)
    call C(units[6], 255)
    call C(units[7], 64)
    call C(units[8], 64)
    call C(units[12], 64)
    call C(units[13], 64)
    call C(units[15], 64)
    call C(units[16], 64)
    call C(units[17], 0)
    call C(units[21], 64)
    call C(units[22], 255)
    call C(units[23], 64)
    call Wand(0, 'hfoo', -300.0, true)
    call Wand(0, TYPED, -100.0, false)
    call Wand(0, 'hfoo', 100.0, false)
    call Wand(0, 'hfoo', 300.0, false)
    call Wand(3, 'hfoo', 500.0, true)
    call SetCameraPosition(0.0, 100.0)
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
    call SetTimeOfDay(0.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call TimerStart(CreateTimer(), 2.0, false, function Setup)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(3), 0)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(3), MAP_CONTROL_NONE)
    call SetPlayerTeam(Player(3), 1)
endfunction
