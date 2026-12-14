//===========================================================================
// PROBE (issue #623): does whoisjohngalt lift what a map disabled? Player 0 gets a Blacksmith, a Barracks and a
// Peasant, 5000 gold and lumber; the map disables Iron Forged Swords (SetPlayerTechMaxAllowed 'Rhme' 0), Footmen
// ('hfoo' 0) and Repair (SetPlayerAbilityAvailable 'Ahrp' false). Three rounds 14 s apart select each building in
// turn (one a second, for a frame of its command card), then order the swords and a Footman and log whether the
// orders were taken. johngalt-ready.txt is written at 2 s; cheat-johngalt-driver.py types the cheat between the
// rounds, so round 0 is off, round 1 on, round 2 off again. johngalt.txt ends at 70 s with the levels and counts.
//===========================================================================
globals
    integer tick = 0
    unit bla = null
    unit bar = null
    unit pea = null
endglobals

function Count takes nothing returns integer
    local group g = CreateGroup()
    local integer n
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    set n = 0
    loop
        exitwhen FirstOfGroup(g) == null
        if GetUnitTypeId(FirstOfGroup(g)) == 'hfoo' then
            set n = n + 1
        endif
        call GroupRemoveUnit(g, FirstOfGroup(g))
    endloop
    call DestroyGroup(g)
    return n
endfunction

function State takes string what returns nothing
    call Preload("PR " + what + " t=" + I2S(tick) + " swords=" + I2S(GetPlayerTechCount(Player(0), 'Rhme', true)) + " max=" + I2S(GetPlayerTechMaxAllowed(Player(0), 'Rhme')) + " footmen=" + I2S(Count()) + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " repair=" + I2S(GetUnitAbilityLevel(pea, 'Ahrp')))
endfunction

function Round takes integer r returns nothing
    local boolean swords = IssueImmediateOrderById(bla, 'Rhme')
    local boolean foot = IssueImmediateOrderById(bar, 'hfoo')
    local boolean fix = IssueTargetOrder(pea, "repair", bar)
    call Preload("PR round=" + I2S(r) + " swords_order=" + I2S(IntegerTertiaryOp(swords, 1, 0)) + " footman_order=" + I2S(IntegerTertiaryOp(foot, 1, 0)) + " repair_order=" + I2S(IntegerTertiaryOp(fix, 1, 0)))
    call State("after-round" + I2S(r))
endfunction

function Pick takes unit u returns nothing
    call ClearSelection()
    call SelectUnit(u, true)
endfunction

function Step takes nothing returns nothing
    local integer k
    set tick = tick + 1
    if tick == 1 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        call SetPlayerTechMaxAllowed(Player(0), 'Rhme', 0)
        call SetPlayerTechMaxAllowed(Player(0), 'hfoo', 0)
        call SetPlayerAbilityAvailable(Player(0), 'Ahrp', false)
        set bla = CreateUnit(Player(0), 'hbla', -400.0, 0.0, 270.0)
        set bar = CreateUnit(Player(0), 'hbar', 0.0, 0.0, 270.0)
        set pea = CreateUnit(Player(0), 'hpea', 400.0, -300.0, 270.0)
        call SetWidgetLife(bar, 900.0)
        call SetCameraPosition(0.0, -300.0)
        call State("setup")
    elseif tick == 2 then
        call PreloadGenEnd("johngalt-ready.txt")
    endif
    // Rounds start at 3, 17 and 31: select Blacksmith, Barracks, Peasant one a second, then order.
    set k = ModuloInteger(tick - 3, 14)
    if tick >= 3 and tick < 45 then
        if k == 0 then
            call Pick(bla)
        elseif k == 1 then
            call Pick(bar)
        elseif k == 2 then
            call Pick(pea)
        elseif k == 3 then
            call Round((tick - 3) / 14)
        endif
    endif
    if tick == 70 then
        call State("end")
        call PreloadGenEnd("johngalt.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 1.0, true, function Step)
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
