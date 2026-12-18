//===========================================================================
// PROBE (issue #2764): which units an artillery kill blows up. Eight Demolishers of player 1 each shoot a unit of
// player 2 with 1 life, all ordered at 1.0 s of the game time the text shows. The Death Types 0 to 3, a unit without
// Special Art and a mechanical one were read with custom Footmen (maptool -objects -new hfoo -obj h000.udea=N) in the
// same places. Results: docs/games/warcraft-3/corpse-mechanics.md.
//===========================================================================
globals
    unit array gun
    unit array foe
    string array what
    real array died
    boolean array gone
    real clock = 0.0
    boolean shot = false
    texttag tag = null
endglobals

function Add takes integer i, integer gunid, integer id, real x, string name returns nothing
    set gun[i] = CreateUnit(Player(0), gunid, x, -400.0, 90.0)
    set foe[i] = CreateUnit(Player(1), id, x, 100.0, 270.0)
    set what[i] = name
    call SetUnitX(gun[i], x)
    call SetUnitY(gun[i], -400.0)
    call SetUnitX(foe[i], x)
    call SetUnitY(foe[i], 100.0)
    call PauseUnit(gun[i], true)
    call PauseUnit(foe[i], true)
    call SetUnitState(foe[i], UNIT_STATE_LIFE, 1.0)
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    set clock = clock + 0.05
    call SetTextTagText(tag, R2S(clock), 0.03)
    loop
        exitwhen i > 7
        if clock >= 1.0 and not shot then
            call PauseUnit(gun[i], false)
            call IssueTargetOrder(gun[i], "attack", foe[i])
        endif
        if died[i] == 0.0 and GetWidgetLife(foe[i]) <= 0.0 then
            set died[i] = clock
            call PauseUnit(gun[i], true)
        endif
        if not gone[i] and GetUnitTypeId(foe[i]) == 0 then
            set gone[i] = true
            call Preload("PR " + what[i] + " gone after " + R2S(clock - died[i]))
        endif
        set i = i + 1
    endloop
    if clock >= 1.0 then
        set shot = true
    endif
    if clock >= 16.0 then
        call PauseTimer(GetExpiredTimer())
        set i = 0
        loop
            exitwhen i > 7
            if not gone[i] then
                call Preload("PR " + what[i] + " stays, died " + R2S(died[i]))
            endif
            set i = i + 1
        endloop
        call PreloadGenEnd("artillery-blast.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call Add(0, 'ocat', 'Hpal', -750.0, "Paladin")
    call Add(1, 'ocat', 'hhou', -540.0, "Farm")
    call Add(2, 'ocat', 'hmtt', -330.0, "Siege Engine")
    call Add(3, 'ocat', 'hwat', -120.0, "Water Elemental")
    call Add(4, 'ocat', 'uske', 90.0, "Skeleton")
    call Add(5, 'ocat', 'efon', 300.0, "Treant")
    call Add(6, 'ocat', 'ocat', 510.0, "Demolisher victim")
    call Add(7, 'ocat', 'hpea', 720.0, "Peasant")
    set tag = CreateTextTag()
    call SetTextTagPos(tag, -850.0, 450.0, 0.0)
    call SetTextTagVisibility(tag, true)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 0.05, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(1), RACE_PREF_ORC)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(1), 1)
    call InitGenericPlayerSlots()
endfunction
