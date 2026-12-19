// PROBE (sweep of #3073): when 1.29.2 runs the triggers of a changed alliance setting. Player 2's settings toward others
// change one by one. "set" names the change (from, to, setting number, value) and "back" its return, between them every
// trigger that ran:
//   passive1, passive2   TriggerRegisterPlayerAllianceChange of ALLIANCE_PASSIVE, registered in that order
//   vision               the same of ALLIANCE_SHARED_VISION
//   plain                TriggerRegisterPlayerEvent(EVENT_PLAYER_ALLIANCE_CHANGED), registered last
// Each with the event's number and the trigger player.
// Run: tools/oww.py parity alliance-change --ensure --timeout 60
//
// globals
//     integer alc_at = 0
// endglobals

function Alc_Ran takes string who returns nothing
    local string s = "none"
    if GetTriggerPlayer() != null then
        set s = "p" + I2S(GetPlayerId(GetTriggerPlayer()))
    endif
    call Preload("PROBE ran " + who + " event=" + I2S(GetHandleId(GetTriggerEventId())) + " player=" + s)
endfunction

function Alc_PassiveA takes nothing returns nothing
    call Alc_Ran("passive1")
endfunction

function Alc_PassiveB takes nothing returns nothing
    call Alc_Ran("passive2")
endfunction

function Alc_Vision takes nothing returns nothing
    call Alc_Ran("vision")
endfunction

function Alc_Plain takes nothing returns nothing
    call Alc_Ran("plain")
endfunction

function Alc_Set takes integer from, integer to, integer kind, boolean on returns nothing
    local string s = " off"
    if on then
        set s = " on"
    endif
    call Preload("PROBE set " + I2S(from) + " " + I2S(to) + " " + I2S(kind) + s)
    call SetPlayerAlliance(Player(from), Player(to), ConvertAllianceType(kind), on)
    call Preload("PROBE back")
endfunction

function Alc_On takes integer kind, code c returns nothing
    local trigger t = CreateTrigger()
    if kind < 0 then
        call TriggerRegisterPlayerEvent(t, Player(1), EVENT_PLAYER_ALLIANCE_CHANGED)
    else
        call TriggerRegisterPlayerAllianceChange(t, Player(1), ConvertAllianceType(kind))
    endif
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Alc_Run takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 9
        call SetPlayerAlliance(Player(1), Player(2), ConvertAllianceType(i), false)
        call SetPlayerAlliance(Player(2), Player(1), ConvertAllianceType(i), false)
        set i = i + 1
    endloop
    call Alc_On(0, function Alc_PassiveA)
    call Alc_On(0, function Alc_PassiveB)
    call Alc_On(5, function Alc_Vision)
    call Alc_On(-1, function Alc_Plain)
    call Alc_Set(1, 2, 0, true)
    call Alc_Set(1, 2, 0, true)
    call Alc_Set(1, 2, 5, true)
    call Alc_Set(1, 2, 1, true)
    call Alc_Set(2, 1, 0, true)
    call Alc_Set(1, 2, 0, false)
    call Alc_Set(1, 1, 5, true)
    call Alc_Set(1, PLAYER_NEUTRAL_AGGRESSIVE, 0, true)
    call Preload("PROBE done S end")
    call PreloadGenEnd("alliancechange.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function Alc_Run)
endfunction
