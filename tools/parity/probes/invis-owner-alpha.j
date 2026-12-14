//===========================================================================
// PROBE (#2216): how translucent 1.29.2 draws a player's own invisible units, per source of invisibility. Every
// unit is Player 0's and frozen (time scale 0), so one pose is shot visible and then invisible over the same ground:
// alpha = (invisible - ground) / (visible - ground), pixel by pixel.
//   2  all visible (the Shade without its Ghost ability, Agho); ready file invis-ready.txt
//   5  invisible: Footman + Apiv, Footman + Agho, Shade + Agho again, Blademaster Wind Walk, Footman under the
//      Sorceress's Invisibility; a plain Footman stays the control
//  17  midnight: an Archer without Shadow Meld (Ashm), visible; not frozen, since a frozen unit never melds
//  20  the Archer gets Shadow Meld back and melds
//  35  end; the log says which units are invisible at each step
// Shots: STEP_SHOTS=DIR STEP_READY=invis-ready.txt STEP_SECONDS=3 STEP_COUNT=11 tools/oww.py retail
// invis-owner-alpha.w3x --result invis-owner-alpha.txt --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    real clock = 0.0
    unit array probe
    integer count = 0
    unit sorc = null
endglobals

function B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function U takes integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitAcquireRange(u, 0.0)
    set probe[count] = u
    set count = count + 1
    return u
endfunction

function Freeze takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= count
        call SetUnitTimeScale(probe[i], 0.0)
        set i = i + 1
    endloop
endfunction

function Log takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= count
        call Preload("PR T " + R2SW(clock, 1, 1) + " " + GetUnitName(probe[i]) + " invisible " + B(IsUnitInvisible(probe[i], Player(2))) + " BOwk " + I2S(GetUnitAbilityLevel(probe[i], 'BOwk')) + " Binv " + I2S(GetUnitAbilityLevel(probe[i], 'Binv')))
        set i = i + 1
    endloop
endfunction

function Setup takes nothing returns nothing
    local unit u
    call SetCameraPosition(0.0, 0.0)
    call U('hfoo', -480.0, -100.0)
    call U('hfoo', -240.0, -100.0)
    set u = U('ushd', 0.0, -100.0)
    call UnitRemoveAbility(u, 'Agho')
    set u = U('Obla', 240.0, -100.0)
    call SelectHeroSkill(u, 'AOwk')
    call U('hfoo', 480.0, -100.0)
    call U('hfoo', 240.0, 150.0)
    set sorc = CreateUnit(Player(0), 'hsor', 480.0, -520.0, 90.0)
    call SetUnitState(sorc, UNIT_STATE_MANA, 500.0)
    call Freeze()
    call Log()
    call PreloadGenEnd("invis-ready.txt")
endfunction

function Hide takes nothing returns nothing
    call UnitAddAbility(probe[0], 'Apiv')
    call UnitAddAbility(probe[1], 'Agho')
    call UnitAddAbility(probe[2], 'Agho')
    call Preload("PR windwalk " + B(IssueImmediateOrder(probe[3], "windwalk")))
    call Preload("PR invisibility " + B(IssueTargetOrder(sorc, "invisibility", probe[4])))
    call Log()
endfunction

function Night takes nothing returns nothing
    local unit u
    call SetTimeOfDay(0.0)
    set u = U('earc', -240.0, 150.0)
    call UnitRemoveAbility(u, 'Ashm')
    call Log()
endfunction

function Meld takes nothing returns nothing
    call UnitAddAbility(probe[count - 1], 'Ashm')
    call Log()
endfunction

function Done takes nothing returns nothing
    call Log()
    call Preload("PR done")
    call PreloadGenEnd("invis-owner-alpha.txt")
endfunction

function Tick takes nothing returns nothing
    set clock = clock + 0.5
    if ModuloInteger(R2I(clock * 2.0), 6) == 0 then
        call Log()
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call TimerStart(CreateTimer(), 0.5, true, function Tick)
    call TimerStart(CreateTimer(), 2.0, false, function Setup)
    call TimerStart(CreateTimer(), 5.0, false, function Hide)
    call TimerStart(CreateTimer(), 17.0, false, function Night)
    call TimerStart(CreateTimer(), 20.0, false, function Meld)
    call TimerStart(CreateTimer(), 35.0, false, function Done)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
