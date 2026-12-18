//===========================================================================
// PROBE (issue #2903): the gold effect and the "+N" text of a kill that pays gold, at noon with the fog off. A
// Rifleman of player 1 kills one creep of Neutral Hostile every 5 s, at x -300, 0 and 300, then a Grunt of player 2
// whose PLAYER_STATE_GIVES_BOUNTY the map turns on. A text tag shows the game time, so frames of both engines line up.
// Record it with tools/oww.py retail MAP --video; the result is in docs/games/warcraft-3/resource-gain-text.md.
//===========================================================================
globals
    unit array foe
    unit gun = null
    real clock = 0.0
    integer next = 0
    texttag tag = null
endglobals

function Tick takes nothing returns nothing
    set clock = clock + 0.05
    call SetTextTagText(tag, R2S(clock), 0.03)
    if next < 4 and clock >= 2.0 + 4.0 * I2R(next) then
        call SetUnitX(gun, GetUnitX(foe[next]))
        call UnitDamageTarget(gun, foe[next], 5000.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call Preload("PR kill " + I2S(next) + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)))
        set next = next + 1
    endif
    if clock >= 19.0 then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("bounty-effect.txt")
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
    call SetPlayerState(Player(1), PLAYER_STATE_GIVES_BOUNTY, 1)
    set gun = CreateUnit(Player(0), 'hrif', -300.0, -300.0, 90.0)
    set foe[0] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogr', -300.0, 0.0, 270.0)
    set foe[1] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngrk', 0.0, 0.0, 270.0)
    set foe[2] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nkob', 300.0, 0.0, 270.0)
    set foe[3] = CreateUnit(Player(1), 'ogru', 0.0, 200.0, 270.0)
    call PauseUnit(gun, true)
    call PauseUnit(foe[0], true)
    call PauseUnit(foe[1], true)
    call PauseUnit(foe[2], true)
    call PauseUnit(foe[3], true)
    set tag = CreateTextTag()
    call SetTextTagPos(tag, -700.0, 400.0, 0.0)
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
