//===========================================================================
// PROBE (#2837): which buildings Unsummon Building (Auns) takes, and the line a click on any other target shows.
// 1. Player 0's casters (an Acolyte, and a Peasant, a Peon and an Ogre Warrior given Auns) order "unsummon" on one
//    building of each race, standing beside it. The log gives what IssueTargetOrder returns and the caster's order then.
// 2. The Acolyte stays selected in view for 45 s, with targets for U (Unsummon) and C (Sacrifice) and a click on each.
//    Points of --size 800x600: Player 0's Farm 195,240, a Ghoul 328,243, the Acolyte itself 166,345, a Necropolis that
//    another Acolyte unsummons 610,150, an unfinished Ziggurat 690,385, a Ziggurat of Player 1 22,240, bare ground
//    400,330. A Sacrificial Pit out of view enables Sacrifice.
// tools/oww.py retail MAP --result unsummon-race.txt --size 800x600 --do "wait 20; key u; wait 0.3; click 195 240;
//   wait 0.5; shot farm; wait 5; key escape; key u; ..."
//===========================================================================
globals
    unit array us_caster
    unit array us_bldg
endglobals

function US_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function US_Caster takes integer i, integer id returns nothing
    set us_caster[i] = CreateUnit(Player(0), id, 0.0, -400.0 - 100.0 * I2R(i), 90.0)
    call UnitAddAbility(us_caster[i], 'Auns')
endfunction

function US_End takes nothing returns nothing
    call PreloadGenEnd("unsummon-race.txt")
endfunction

function US_Orders takes nothing returns nothing
    local integer c = 0
    local integer b
    local boolean ok
    loop
        exitwhen c == 4
        set b = 0
        loop
            exitwhen b == 6
            set ok = IssueTargetOrder(us_caster[c], "unsummon", us_bldg[b])
            call Preload("US caster " + GetUnitName(us_caster[c]) + " on " + GetUnitName(us_bldg[b]) + " returned " + US_Bool(ok) + " order " + I2S(GetUnitCurrentOrder(us_caster[c])))
            call IssueImmediateOrder(us_caster[c], "stop")
            set b = b + 1
        endloop
        set c = c + 1
    endloop
    set b = 0
    loop
        exitwhen b == 6
        if b != 1 then
            call RemoveUnit(us_bldg[b])
        endif
        set b = b + 1
    endloop
    call SetUnitX(us_caster[0], GetUnitX(us_bldg[1]))
    call SetUnitY(us_caster[0], GetUnitY(us_bldg[1]) - 250.0)
    call PauseUnit(CreateUnit(Player(0), 'ugho', GetUnitX(us_bldg[1]) + 300.0, GetUnitY(us_bldg[1]), 270.0), true)
    call CreateUnit(Player(1), 'uzig', GetUnitX(us_bldg[1]) - 500.0, GetUnitY(us_bldg[1]), 270.0)
    call IssueTargetOrder(CreateUnit(Player(0), 'uaco', 500.0, -20.0, 90.0), "unsummon", CreateUnit(Player(0), 'unpl', 512.0, 320.0, 270.0))
    call CreateUnit(Player(0), 'usap', -1400.0, 1000.0, 270.0)
    call SetBlight(Player(0), 512.0, -320.0, 700.0, true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    call Preload("US builds " + US_Bool(IssueBuildOrderById(CreateUnit(Player(0), 'uaco', 500.0, -100.0, 270.0), 'uzig', 512.0, -320.0)))
    call TimerStart(CreateTimer(), 45.0, false, function US_End)
    call ClearSelection()
    call SelectUnit(us_caster[0], true)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call US_Caster(0, 'uaco')
    call US_Caster(1, 'hpea')
    call US_Caster(2, 'opeo')
    call US_Caster(3, 'nogr')
    set us_bldg[0] = CreateUnit(Player(0), 'uzig', -900.0, 0.0, 270.0)
    set us_bldg[1] = CreateUnit(Player(0), 'hhou', -500.0, 0.0, 270.0)
    set us_bldg[2] = CreateUnit(Player(0), 'otrb', 0.0, 0.0, 270.0)
    set us_bldg[3] = CreateUnit(Player(0), 'emow', 400.0, 0.0, 270.0)
    set us_bldg[4] = CreateUnit(Player(0), 'nmer', 800.0, 0.0, 270.0)
    set us_bldg[5] = CreateUnit(Player(0), 'nnsg', 1200.0, 0.0, 270.0)
    call TimerStart(CreateTimer(), 2.0, false, function US_Orders)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 512.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_COMPUTER)
    call InitGenericPlayerSlots()
endfunction
