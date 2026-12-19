// PROBE (found with #3074): the corpses a Graveyard and a Meat Wagon's Exhume Corpses make in 1.29.2. Play it with the
// decay constants of create-corpse-misc.txt (flesh 4, bones 10 s).
//   new    a dead unit on the map that was not there before (polled every 0.25 s): its type, owner, place relative to
//          the maker and facing
//   gone   when such a corpse's handle was removed
//   decay  the decay event, for every player
// The Graveyard stands from 0 s and is killed at 80. The Meat Wagon is ordered to unload its corpses at 40.
// Run: tools/oww.py parity grave-corpses --ensure --timeout 160 --import war3mapMisc.txt=tools/parity/probes/create-corpse-misc.txt
// globals
//     unit array gvc_unit
//     integer gvc_n = 0
//     timer gvc_clock = null
//     unit gvc_grave = null
//     unit gvc_wagon = null
//     group gvc_seen = null
// endglobals

function GVC_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(gvc_clock), 1, 1) + " " + s)
endfunction

function GVC_Decay takes nothing returns nothing
    call GVC_Log("decay " + UnitId2String(GetUnitTypeId(GetTriggerUnit())) + " p" + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit()))))
endfunction

function GVC_Look takes nothing returns nothing
    local unit u = GetEnumUnit()
    local unit m = gvc_grave
    if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 and GetUnitTypeId(u) == 'ugho' and not IsUnitInGroup(u, gvc_seen) then
        call GroupAddUnit(gvc_seen, u)
        if GetUnitX(u) > -3000.0 then
            set m = gvc_wagon
        endif
        set gvc_unit[gvc_n] = u
        call GVC_Log("new " + I2S(gvc_n) + " p" + I2S(GetPlayerId(GetOwningPlayer(u))) + " at " + R2SW(GetUnitX(u) - GetUnitX(m), 1, 0) + "," + R2SW(GetUnitY(u) - GetUnitY(m), 1, 0) + " face=" + R2SW(GetUnitFacing(u), 1, 0))
        set gvc_n = gvc_n + 1
    endif
    set u = null
    set m = null
endfunction

function GVC_Poll takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function GVC_Look)
    call DestroyGroup(g)
    set g = null
    loop
        exitwhen i >= gvc_n
        if gvc_unit[i] != null and GetUnitTypeId(gvc_unit[i]) == 0 then
            call GVC_Log("gone " + I2S(i))
            set gvc_unit[i] = null
        endif
        set i = i + 1
    endloop
endfunction

function GVC_At40 takes nothing returns nothing
    if IssueImmediateOrder(gvc_wagon, "unloadallcorpses") then
        call GVC_Log("unload true")
    else
        call GVC_Log("unload false")
    endif
endfunction

function GVC_At80 takes nothing returns nothing
    call GVC_Log("kill")
    call KillUnit(gvc_grave)
endfunction

function GVC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("grave-corpses.txt")
endfunction

function GVC_Begin takes nothing returns nothing
    call TimerStart(gvc_clock, 1000.0, false, null)
    set gvc_grave = CreateUnit(Player(0), 'ugrv', -4200.0, -2600.0, 270.0)
    call SetPlayerTechResearched(Player(0), 'Ruex', 1)
    set gvc_wagon = CreateUnit(Player(0), 'umtw', 5000.0, -1000.0, 270.0)
    call TimerStart(CreateTimer(), 0.25, true, function GVC_Poll)
    call TimerStart(CreateTimer(), 40.0, false, function GVC_At40)
    call TimerStart(CreateTimer(), 80.0, false, function GVC_At80)
    call TimerStart(CreateTimer(), 110.0, false, function GVC_End)
endfunction

function GVC_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set gvc_clock = CreateTimer()
    set gvc_seen = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function GVC_RemoveOne)
    call DestroyGroup(g)
    loop
        exitwhen i > PLAYER_NEUTRAL_PASSIVE
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_DECAY, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function GVC_Decay)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
    call TimerStart(CreateTimer(), 1.0, false, function GVC_Begin)
endfunction
