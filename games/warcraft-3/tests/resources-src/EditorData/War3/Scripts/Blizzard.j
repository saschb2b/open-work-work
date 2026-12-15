// Test fixture for the map editor's script check (docs/editor/script.md): Scripts\Blizzard.j as Reign of Chaos's
// War3.mpq holds it, cut to the functions the fixture maps' scripts and the
// script the editor writes for a new map call. Retail's War3x.mpq holds the same file,
// so The Frozen Throne reads this one too.
// The game's camera, which Snap to Game Camera reads (docs/editor/game-camera.md): no value is retail's
// (1650, 5000, 304, 70, 0, 90).
globals
    integer bj_forLoopAIndex = 0
    integer bj_forLoopAIndexEnd = 0
    constant integer   bj_CAMERA_DEFAULT_DISTANCE       = 1500
    constant integer   bj_CAMERA_DEFAULT_FARZ           = 4000
    constant integer   bj_CAMERA_DEFAULT_AOA            = 310
    constant integer   bj_CAMERA_DEFAULT_FOV            = 60
    constant integer   bj_CAMERA_DEFAULT_ROLL           = 5
    constant integer   bj_CAMERA_DEFAULT_ROTATION       = 80
endglobals
function MeleeStartingAI takes nothing returns nothing
endfunction
function MeleeInitVictoryDefeat takes nothing returns nothing
endfunction
function DoNothing takes nothing returns nothing
endfunction
function GetPlayersAll takes nothing returns force
    return null
endfunction
function DisplayTextToForce takes force audience, string message returns nothing
endfunction
function InitBlizzard takes nothing returns nothing
endfunction
function SetAmbientDaySound takes string inLabel returns nothing
endfunction
function SetAmbientNightSound takes string inLabel returns nothing
endfunction
function SetPlayerSlotAvailable takes player whichPlayer, mapcontrol control returns nothing
endfunction
function InitGenericPlayerSlots takes nothing returns nothing
endfunction
function ConditionalTriggerExecute takes trigger trig returns nothing
    if TriggerEvaluate(trig) then
        call TriggerExecute(trig)
    endif
endfunction
function TriggerRegisterTimerEventSingle takes trigger trig, real timeout returns event
    return TriggerRegisterTimerEvent(trig, timeout, false)
endfunction
function TriggerRegisterTimerEventPeriodic takes trigger trig, real timeout returns event
    return TriggerRegisterTimerEvent(trig, timeout, true)
endfunction
function AdjustPlayerStateBJ takes integer delta, player target, playerstate state returns nothing
    call SetPlayerState(target, state, GetPlayerState(target, state) + delta)
endfunction
