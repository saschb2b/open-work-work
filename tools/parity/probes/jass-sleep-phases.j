// Measure TriggerSleepAction at fixed timer phases. Pack as war3map.j and wait for oww-jass-sleep-phases.txt.
globals
    timer clock = null
    trigger array sample
    real array duration
endglobals

function Measure takes nothing returns nothing
    local integer i = 0
    local real before = TimerGetElapsed(clock)
    loop
        exitwhen i == 72 or sample[i] == GetTriggeringTrigger()
        set i = i + 1
    endloop
    call TriggerSleepAction(duration[ModuloInteger(i, 24)])
    call Preload("PROBE phase=" + I2S(i / 24) + " d=" + R2SW(duration[ModuloInteger(i, 24)], 1, 4) + " start=" + R2SW(before, 1, 4) + " elapsed=" + R2SW(TimerGetElapsed(clock) - before, 1, 4))
endfunction

function Finish takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("oww-jass-sleep-phases.txt")
endfunction

function main takes nothing returns nothing
    local integer groupIndex = 0
    local integer i = 0
    local real start
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    set duration[0] = 0.0
    set duration[1] = -1.0
    set duration[2] = 0.020
    set duration[3] = 0.033
    set duration[4] = 0.034
    set duration[5] = 0.035
    set duration[6] = 0.036
    set duration[7] = 0.037
    set duration[8] = 0.038
    set duration[9] = 0.039
    set duration[10] = 0.050
    set duration[11] = 0.099
    set duration[12] = 0.100
    set duration[13] = 0.101
    set duration[14] = 0.119
    set duration[15] = 0.120
    set duration[16] = 0.121
    set duration[17] = 0.125
    set duration[18] = 0.133
    set duration[19] = 0.137
    set duration[20] = 0.150
    set duration[21] = 0.200
    set duration[22] = 0.250
    set duration[23] = 1.0
    loop
        exitwhen groupIndex == 3
        if groupIndex == 0 then
            set start = 0.3
        elseif groupIndex == 1 then
            set start = 0.337
        else
            set start = 0.375
        endif
        loop
            exitwhen i == (groupIndex + 1) * 24
            set sample[i] = CreateTrigger()
            call TriggerRegisterTimerEvent(sample[i], start, false)
            call TriggerAddAction(sample[i], function Measure)
            set i = i + 1
        endloop
        set groupIndex = groupIndex + 1
    endloop
    call TimerStart(CreateTimer(), 2.0, false, function Finish)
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
