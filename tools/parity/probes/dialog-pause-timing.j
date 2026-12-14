//===========================================================================
// PROBE: when a single-player game's first TriggerSleepAction ends and when a dialog shown to the player stops the
// game clock. BattleShips PRO 1.187 sleeps 0.1 s twice in its map-start trigger, then shows its Vote Menu; its 1 s
// periodic income paid player 0 once (205 gold) in 1.29.2 and never (200) in Open Work Work.
// A thread from main sleeps 0.1 s twice and prints the game time (a one-shot timer started in main) after each;
// a 0.1 s periodic timer adds 1 gold per tick, from 0. The dialog goes up after the second sleep, so the gold on the
// top bar counts the ticks the game ran before the dialog stopped it. Once that is answered, a second dialog goes up
// from a one-shot timer at 5 s game time: the gold then tells whether a later dialog stops the game at once.
//===========================================================================
globals
    timer clock = CreateTimer()
    dialog vote = DialogCreate()
    dialog later = DialogCreate()
endglobals

function Tick takes nothing returns nothing
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + 1)
endfunction

function Note takes string what returns nothing
    local string line = what + " " + R2S(TimerGetElapsed(clock)) + " gold " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD))
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, line)
    call Preload("PR " + line)
endfunction

function Later takes nothing returns nothing
    call DialogSetMessage(later, "Later")
    call DialogAddButton(later, "Go on", 0)
    call DialogDisplay(Player(0), later, true)
    call Note("later shown")
endfunction

function Start takes nothing returns nothing
    call Note("start")
    call TriggerSleepAction(0.10)
    call Note("sleep1")
    call TriggerSleepAction(0.10)
    call Note("sleep2")
    call DialogSetMessage(vote, "Vote")
    call DialogAddButton(vote, "Normal", 0)
    call DialogDisplay(Player(0), vote, true)
    call Note("shown")
    call TriggerSleepAction(0.10)
    call Note("after")
    call TriggerSleepAction(6.00)
    call Note("end")
    call PreloadGenEnd("dialog-pause-timing.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 0)
    call TimerStart(clock, 3600.0, false, null)
    call TimerStart(CreateTimer(), 0.10, true, function Tick)
    call TimerStart(CreateTimer(), 5.00, false, function Later)
    call ExecuteFunc("Start")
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
