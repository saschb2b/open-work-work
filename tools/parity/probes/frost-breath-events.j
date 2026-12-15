// #1788. Read Bfro inside each callback, including refreshes.
// globals
//     unit fb_wyrm
//     unit fb_target
//     integer fb_hits = 0
// endglobals
function FB_Record takes nothing returns nothing
    local string kind = "hit"
    if GetEventDamage() == 0.0 then
        set kind = "zero"
    else
        set fb_hits = fb_hits + 1
    endif
    call Preload("PROBE " + I2S(fb_hits) + " " + kind + " " + I2S(GetUnitAbilityLevel(fb_target, 'Bfro')) + " " + I2S(IntegerTertiaryOp(GetEventDamageSource() == fb_wyrm, 1, 0)))
endfunction

function FB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("frost-breath-events.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set fb_wyrm = CreateUnit(Player(0), 'ufro', -2400.0, -400.0, 0.0)
    set fb_target = CreateUnit(Player(1), 'hfoo', -2100.0, -400.0, 180.0)
    call PauseUnit(fb_target, true)
    call BlzSetUnitMaxHP(fb_target, 10000)
    call SetUnitState(fb_target, UNIT_STATE_LIFE, 10000.0)
    call BlzSetUnitArmor(fb_target, 0.0)
    call TriggerRegisterUnitEvent(t, fb_target, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function FB_Record)
    call IssueTargetOrder(fb_wyrm, "attack", fb_target)
    call TimerStart(CreateTimer(), 8.0, false, function FB_End)
endfunction
