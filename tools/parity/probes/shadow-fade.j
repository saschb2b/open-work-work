//===========================================================================
// PROBE (#2278): which states fade a unit's ground shadow in 1.29.2. Every unit is Player 0's, frozen (time
// scale 0), so each shadow is shot before and after over the same ground.
//   2  all plain; ready file shadow-ready.txt
//   5  row y=-100 from the left: control, Permanent Invisibility (Apiv), SetUnitVertexColor alpha 128, alpha 0,
//      Banished by a Blood Mage; row y=200: Gryphon Riders, whose shadows lie apart from their bodies: control at
//      x=-240, Permanent Invisibility at x=240
//  14  end; the log says which units are invisible and banished
// Shots: STEP_SHOTS=DIR STEP_READY=shadow-ready.txt STEP_SECONDS=3 STEP_COUNT=4 tools/oww.py retail shadow-fade.w3x
// --size 1024x768 --result shadow-fade.txt --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    unit array probe
    integer count = 0
    unit mage = null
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
    call SetUnitTimeScale(u, 0.0)
    set probe[count] = u
    set count = count + 1
    return u
endfunction

function Log takes string at returns nothing
    local integer i = 0
    loop
        exitwhen i >= count
        call Preload("PR " + at + " " + I2S(i) + " invisible " + B(IsUnitInvisible(probe[i], Player(2))) + " BHbn " + I2S(GetUnitAbilityLevel(probe[i], 'BHbn')))
        set i = i + 1
    endloop
endfunction

function Setup takes nothing returns nothing
    call SetCameraPosition(0.0, 0.0)
    call U('hfoo', -480.0, -100.0)
    call U('hfoo', -240.0, -100.0)
    call U('hfoo', 0.0, -100.0)
    call U('hfoo', 240.0, -100.0)
    call U('hfoo', 480.0, -100.0)
    call U('hgry', -240.0, 200.0)
    call U('hgry', 240.0, 200.0)
    set mage = CreateUnit(Player(0), 'Hblm', 480.0, -520.0, 90.0)
    call SelectHeroSkill(mage, 'AHbn')
    call SetUnitState(mage, UNIT_STATE_MANA, 500.0)
    call Log("setup")
    call PreloadGenEnd("shadow-ready.txt")
endfunction

function Change takes nothing returns nothing
    call UnitAddAbility(probe[1], 'Apiv')
    call SetUnitVertexColor(probe[2], 255, 255, 255, 128)
    call SetUnitVertexColor(probe[3], 255, 255, 255, 0)
    call Preload("PR banish " + B(IssueTargetOrder(mage, "banish", probe[4])))
    call UnitAddAbility(probe[6], 'Apiv')
endfunction

function Late takes nothing returns nothing
    call Log("late")
endfunction

function Done takes nothing returns nothing
    call Log("done")
    call Preload("PR done")
    call PreloadGenEnd("shadow-fade.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2.0, false, function Setup)
    call TimerStart(CreateTimer(), 5.0, false, function Change)
    call TimerStart(CreateTimer(), 8.0, false, function Late)
    call TimerStart(CreateTimer(), 14.0, false, function Done)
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
