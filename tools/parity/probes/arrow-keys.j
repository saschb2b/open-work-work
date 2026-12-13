//===========================================================================
// PROBE (issue #865): which EVENT_PLAYER_ARROW_* events 1.29.2 fires for the keys a player presses, and when: a tap,
// a held key (the X server's autorepeat), a key pressed again while down (repeat key-downs) and keys pressed in an
// open chat box. At 1 s of game time it writes arrow-ready.txt; tools/parity/probes/arrow-keys-driver.py waits for it
// and presses the keys through XTest. Each event is a row "PR <game seconds> <event>", with a "tick" row every 5 s;
// every row rewrites arrow-live.txt, and at 40 s the probe writes arrow-keys.txt. Pack it into
// Maps\(4)LostTemple.w3m; the commands are in docs/games/warcraft-3/arrow-key-events.md.
//===========================================================================
globals
    timer clock = null
    string array rows
    integer count = 0
endglobals

function Write takes string name returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= count
        call Preload(rows[i])
        set i = i + 1
    endloop
    call PreloadGenEnd(name)
endfunction

function Log takes string what returns nothing
    set rows[count] = "PR " + R2SW(TimerGetElapsed(clock), 1, 2) + " " + what
    set count = count + 1
    call Write("arrow-live.txt")
endfunction

function Tick takes nothing returns nothing
    call Log("tick")
endfunction

function LeftDown takes nothing returns nothing
    call Log("LEFT_DOWN")
endfunction
function LeftUp takes nothing returns nothing
    call Log("LEFT_UP")
endfunction
function RightDown takes nothing returns nothing
    call Log("RIGHT_DOWN")
endfunction
function RightUp takes nothing returns nothing
    call Log("RIGHT_UP")
endfunction
function DownDown takes nothing returns nothing
    call Log("DOWN_DOWN")
endfunction
function DownUp takes nothing returns nothing
    call Log("DOWN_UP")
endfunction
function UpDown takes nothing returns nothing
    call Log("UP_DOWN")
endfunction
function UpUp takes nothing returns nothing
    call Log("UP_UP")
endfunction

function On takes playerevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerEvent(t, Player(0), e)
    call TriggerAddAction(t, c)
endfunction

function Ready takes nothing returns nothing
    call Log("ready")
    call Write("arrow-ready.txt")
endfunction

function Done takes nothing returns nothing
    call Log("end")
    call Write("arrow-keys.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 1000.0, false, null)
    call CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)
    call On(EVENT_PLAYER_ARROW_LEFT_DOWN, function LeftDown)
    call On(EVENT_PLAYER_ARROW_LEFT_UP, function LeftUp)
    call On(EVENT_PLAYER_ARROW_RIGHT_DOWN, function RightDown)
    call On(EVENT_PLAYER_ARROW_RIGHT_UP, function RightUp)
    call On(EVENT_PLAYER_ARROW_DOWN_DOWN, function DownDown)
    call On(EVENT_PLAYER_ARROW_DOWN_UP, function DownUp)
    call On(EVENT_PLAYER_ARROW_UP_DOWN, function UpDown)
    call On(EVENT_PLAYER_ARROW_UP_UP, function UpUp)
    call TimerStart(CreateTimer(), 1.0, false, function Ready)
    call TimerStart(CreateTimer(), 5.0, true, function Tick)
    call TimerStart(CreateTimer(), 40.0, false, function Done)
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
