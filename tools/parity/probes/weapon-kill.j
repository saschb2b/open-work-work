//===========================================================================
// PROBE (issue #2764): what each kind of weapon leaves of the creep it kills. Eight killers of player 1 each shoot a
// Grunt of player 2 with 1 life, the Grunts all ordered at 1.0 s of the game time the text shows. "gone" is when the
// handle reads type 0; a Grunt that leaves a corpse "stays".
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

function Add takes integer i, integer id, real x, string name returns nothing
    set gun[i] = CreateUnit(Player(0), id, x, -350.0, 90.0)
    set foe[i] = CreateUnit(Player(1), 'ogru', x, 100.0, 270.0)
    set what[i] = name
    call SetUnitX(gun[i], x)
    call SetUnitY(gun[i], -350.0)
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
        call PreloadGenEnd("weapon-kill.txt")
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
    call Add(0, 'hctw', -700.0, "Cannon Tower")
    call Add(1, 'hgtw', -500.0, "Guard Tower")
    call Add(2, 'hatw', -300.0, "Arcane Tower")
    call Add(3, 'hmtm', -100.0, "Mortar Team")
    call Add(4, 'ocat', 100.0, "Demolisher")
    call Add(5, 'ebal', 300.0, "Glaive Thrower")
    call Add(6, 'umtw', 500.0, "Meat Wagon")
    call Add(7, 'hrif', 700.0, "Rifleman")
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
