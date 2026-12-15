// Four separate Altars. Wait for the dead Heroes to become available before ordering.
// globals
//     timer probe_clock = null
//     unit array probe_hero
//     unit array probe_altar
// endglobals

function Probe_Log takes unit h, string what returns nothing
    local player p = Player(0)
    call Preload("PROBE " + I2S(GetHeroLevel(h)) + " " + what + " t=" + R2S(TimerGetElapsed(probe_clock)) + " gold=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)) + " wood=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)) + " food=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED)))
endfunction

function Probe_Finish takes nothing returns nothing
    call Probe_Log(GetRevivingUnit(), "finish")
endfunction

function Probe_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("revivelevels.txt")
endfunction

function Probe_Order takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        call Probe_Log(probe_hero[i], "before")
        if IssueTargetOrderById(probe_altar[i], 852039, probe_hero[i]) then
            call Probe_Log(probe_hero[i], "queued")
        else
            call Probe_Log(probe_hero[i], "refused")
        endif
        set i = i + 1
    endloop
endfunction

function Probe_Kill takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        call KillUnit(probe_hero[i])
        set i = i + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    local player p = Player(0)
    local integer i = 0
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call CreateUnit(p, 'htow', -3200, -1600, 270)
    call CreateUnit(p, 'htow', -3200, -2200, 270)
    loop
        exitwhen i == 4
        set probe_altar[i] = CreateUnit(p, 'halt', -2600 + 400*i, -1600, 270)
        set probe_hero[i] = CreateUnit(p, 'Hpal', -2600 + 400*i, -2000, 270)
        set i = i + 1
    endloop
    call SetHeroLevel(probe_hero[1], 2, false)
    call SetHeroLevel(probe_hero[2], 5, false)
    call SetHeroLevel(probe_hero[3], 10, false)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_HERO_REVIVE_FINISH, null)
    call TriggerAddAction(t, function Probe_Finish)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 165, false, function Probe_End)
    call TimerStart(CreateTimer(), 1, false, function Probe_Kill)
    call TimerStart(CreateTimer(), 10, false, function Probe_Order)
endfunction
