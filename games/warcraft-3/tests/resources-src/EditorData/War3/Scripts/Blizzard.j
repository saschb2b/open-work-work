// Test fixture for the map editor's script check (docs/editor/script.md): Scripts\Blizzard.j as Reign of Chaos's
// War3.mpq holds it, cut to the functions the fixture maps' scripts and the
// script the editor writes for a new map call. Retail's War3x.mpq holds the same file,
// so The Frozen Throne reads this one too.
function MeleeStartingAI takes nothing returns nothing
endfunction
function MeleeInitVictoryDefeat takes nothing returns nothing
endfunction
function DoNothing takes nothing returns nothing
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
