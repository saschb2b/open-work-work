//===========================================================================
// PROBE: whether ForceEnumAllies and ForceEnumEnemies (GetPlayersAllies, GetPlayersEnemies) take a player whose slot
// is empty. BattleShips PRO 1.187 counts its human players with ForForce(GetPlayersAllies(Player(0))) and
// GetPlayerController == MAP_CONTROL_USER, and pays 5 gold a second to a lone player: 1.29.2 counted 1 and paid 5,
// Open Work Work counted the empty user slots too and paid 2.
// Four user slots, Player(0) and Player(1) allied both ways, Player(2) and Player(3) enemies. Only Player(0) plays.
// Each line: the force's members by id, then how often its filter ran.
//===========================================================================
globals
    integer calls = 0
endglobals

function Count takes nothing returns boolean
    set calls = calls + 1
    return true
endfunction

function Members takes force f returns string
    local string s = ""
    local integer i = 0
    loop
        exitwhen i > 15
        if IsPlayerInForce(Player(i), f) then
            set s = s + I2S(i) + " "
        endif
        set i = i + 1
    endloop
    return s
endfunction

function Report takes string what, force f returns nothing
    local string line = what + ": " + Members(f) + "| filter " + I2S(calls)
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, line)
    call Preload("PR " + line)
endfunction

function Run takes nothing returns nothing
    local force f
    local integer i = 0
    loop
        exitwhen i > 3
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, "P" + I2S(i) + " slot " + I2S(GetHandleId(GetPlayerSlotState(Player(i)))) + " controller " + I2S(GetHandleId(GetPlayerController(Player(i)))) + " ally of 0 " + I2S(IntegerTertiaryOp(IsPlayerAlly(Player(i), Player(0)), 1, 0)))
        set i = i + 1
    endloop
    call Report("GetPlayersAllies(0)", GetPlayersAllies(Player(0)))
    call Report("GetPlayersEnemies(0)", GetPlayersEnemies(Player(0)))
    set f = CreateForce()
    set calls = 0
    call ForceEnumAllies(f, Player(0), Condition(function Count))
    call Report("ForceEnumAllies(0, filter)", f)
    set f = CreateForce()
    set calls = 0
    call ForceEnumEnemies(f, Player(0), Condition(function Count))
    call Report("ForceEnumEnemies(0, filter)", f)
    set f = CreateForce()
    set calls = 0
    call ForceEnumPlayers(f, Condition(function Count))
    call Report("ForceEnumPlayers(filter)", f)
    call PreloadGenEnd("force-enum-empty-slots.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerAllianceStateAllyBJ(Player(0), Player(1), true)
    call SetPlayerAllianceStateAllyBJ(Player(1), Player(0), true)
    call TimerStart(CreateTimer(), 1.0, false, function Run)
endfunction

function config takes nothing returns nothing
    call SetPlayers(4)
    call SetTeams(4)
    call SetGamePlacement(MAP_PLACEMENT_USE_MAP_SETTINGS)
    call DefineStartLocation(0, -1000.0, -1000.0)
    call DefineStartLocation(1, 1000.0, -1000.0)
    call DefineStartLocation(2, -1000.0, 1000.0)
    call DefineStartLocation(3, 1000.0, 1000.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerStartLocation(Player(2), 2)
    call SetPlayerStartLocation(Player(3), 3)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_USER)
    call SetPlayerController(Player(2), MAP_CONTROL_USER)
    call SetPlayerController(Player(3), MAP_CONTROL_USER)
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerTeam(Player(2), 2)
    call SetPlayerTeam(Player(3), 3)
endfunction
