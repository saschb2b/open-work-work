// globals
//     unit oc_a = null
//     unit oc_b = null
//     unit oc_c = null
//     integer oc_count = 0
// endglobals
function OC_Change takes nothing returns nothing
    set oc_count = oc_count + 1
endfunction
function OC_Read takes string phase returns nothing
    local group g = CreateGroup()
    local integer n = 0
    call GroupEnumUnitsOfPlayer(g,Player(0),null)
    if IsUnitInGroup(oc_a,g) then
        set n = n + 1
    endif
    if IsUnitInGroup(oc_b,g) then
        set n = n + 1
    endif
    if IsUnitInGroup(oc_c,g) then
        set n = n + 1
    endif
    call Preload("PROBE " + phase + " a=" + I2S(GetPlayerId(GetOwningPlayer(oc_a))) + " b=" + I2S(GetPlayerId(GetOwningPlayer(oc_b))) + " c=" + I2S(GetPlayerId(GetOwningPlayer(oc_c))) + " group=" + I2S(n) + " events=" + I2S(oc_count))
    call DestroyGroup(g)
endfunction
function OC_End takes nothing returns nothing
    call OC_Read("later")
    call SetUnitOwner(oc_a,Player(0),true)
    call OC_Read("direct")
    call Preload("PROBE done S end")
    call PreloadGenEnd("owner-control.txt")
endfunction
function OC_Run takes nothing returns nothing
    call OC_Read("before")
    call SetPlayerUnitsOwner(Player(1),0)
    call OC_Read("playing")
    call SetPlayerUnitsOwner(Player(PLAYER_NEUTRAL_PASSIVE),0)
    call OC_Read("neutral")
    call RemovePlayer(Player(1),PLAYER_GAME_RESULT_DEFEAT)
    call OC_Read("defeat")
    call SetPlayerUnitsOwner(Player(1),0)
    call OC_Read("after")
    call TimerStart(CreateTimer(),0.5,false,function OC_End)
endfunction
function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_PASSIVE),null)
    set oc_c = FirstOfGroup(g)
    set oc_a = CreateUnit(Player(1),'hfoo',0.,0.,0.)
    set oc_b = CreateUnit(Player(1),'hbar',500.,0.,0.)
    call TriggerRegisterUnitEvent(t,oc_a,EVENT_UNIT_CHANGE_OWNER)
    call TriggerRegisterUnitEvent(t,oc_b,EVENT_UNIT_CHANGE_OWNER)
    call TriggerRegisterUnitEvent(t,oc_c,EVENT_UNIT_CHANGE_OWNER)
    call TriggerAddAction(t,function OC_Change)
    call TimerStart(CreateTimer(),0.5,false,function OC_Run)
endfunction
