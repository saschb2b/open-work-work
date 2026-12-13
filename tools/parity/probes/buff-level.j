//===========================================================================
// PROBE (issue #886): what GetUnitAbilityLevel answers for a buff of a hero ability at rank 1, 2 and 3: auras on the
// hero and on a Footman beside it, and Frost Armor cast on a Footman. 1.29.2 answered 1 for Wind Walk's BOwk at
// rank 3. Result buff-level.txt, one line "PR <hero>-<buff> rank=<n> self=<level> foot=<level>" per row.
// The result is in docs/games/warcraft-3/custom-map-script-contracts.md#jass; pack the probe onto a one-player map
// with maptool -script and run it with tools/oww.py retail MAP --result buff-level.txt.
//===========================================================================
globals
    unit array hero
    unit array foot
    integer array bid
    integer array rank
    string array name
    integer rows = 0
endglobals

function AddRow takes string id, integer h, integer a, integer b, integer r, real x returns nothing
    local integer i = rows
    set hero[i] = CreateUnit(Player(0), h, x, 0.0, 270.0)
    set foot[i] = CreateUnit(Player(0), 'hfoo', x, -150.0, 90.0)
    call SetHeroLevel(hero[i], 10, false)
    loop
        exitwhen r <= 0
        call SelectHeroSkill(hero[i], a)
        set r = r - 1
    endloop
    set bid[i] = b
    set rank[i] = GetUnitAbilityLevel(hero[i], a)
    set name[i] = id
    set rows = rows + 1
endfunction

function Report takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= rows
        call Preload("PR " + name[i] + " rank=" + I2S(rank[i]) + " self=" + I2S(GetUnitAbilityLevel(hero[i], bid[i])) + " foot=" + I2S(GetUnitAbilityLevel(foot[i], bid[i])))
        set i = i + 1
    endloop
    call PreloadGenEnd("buff-level.txt")
endfunction

function Cast takes nothing returns nothing
    call IssueTargetOrder(hero[rows - 1], "frostarmor", foot[rows - 1])
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call AddRow("Hpal-BHad", 'Hpal', 'AHad', 'BHad', 3, -1200.0)
    call AddRow("Hpal-BHad", 'Hpal', 'AHad', 'BHad', 1, -900.0)
    call AddRow("Hamg-BHab", 'Hamg', 'AHab', 'BHab', 2, -600.0)
    call AddRow("Otch-BOae", 'Otch', 'AOae', 'BOae', 3, -300.0)
    call AddRow("Udea-BUau", 'Udea', 'AUau', 'BUau', 3, 0.0)
    call AddRow("Ekee-BEah", 'Ekee', 'AEah', 'BEah', 3, 300.0)
    call AddRow("Ulic-BUfa", 'Ulic', 'AUfu', 'BUfa', 3, 900.0)
    call TimerStart(CreateTimer(), 0.5, false, function Cast)
    call TimerStart(CreateTimer(), 4.0, false, function Report)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -2048.0, 2048.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
