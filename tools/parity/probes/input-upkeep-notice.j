// SCENE for input-probe.py: where the notice of a new upkeep tier stands under the clock, on noon grass. Each Escape sets
// the next Food Used: 51 (Low Upkeep), 81 (High), 50 (none again). The script takes a picture of each and one after the
// last has faded. Ours has the game timer there too, which 1.29.2 has not: it must be readable below every notice and
// stand right under the clock without one.
// globals
//     integer un_step = 0
// endglobals

function UN_Next takes nothing returns nothing
    set un_step = un_step + 1
    if un_step == 1 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 51)
    elseif un_step == 2 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 81)
    else
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 50)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call TriggerRegisterPlayerEvent(t, Player(0), EVENT_PLAYER_END_CINEMATIC)
    call TriggerAddAction(t, function UN_Next)
    call IP_Begin(60.0)
endfunction
