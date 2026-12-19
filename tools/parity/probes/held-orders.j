//===========================================================================
// PROBE: what a unit under PauseUnit and a stunned one make of a script's orders. Each gets one order while it is held:
// the answer, the order events (o none, p point, t target, with the id) in the call and later, the current order and the
// unit's place at 0.5 s, when a paused unit is let go, and at 1.0, 2.0 and 4.0 s. The stun is a Mountain King's Storm Bolt
// on a Paladin, 3 s from the hit, and the order comes 0.2 s after it.
// Run: tools/oww.py parity held-orders --ensure --timeout 200
//
// globals
//     integer hor_case = -1
//     integer hor_look = 3
//     unit hor_unit = null
//     unit hor_king = null
//     unit hor_foe = null
//     timer hor_wait = null
//     string hor_log = ""
//     boolean hor_back = false
//     boolean hor_stun = false
// endglobals
//===========================================================================
function Hor_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Hor_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = " o"
    if GetTriggerUnit() != hor_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " t"
    endif
    set s = s + I2S(GetIssuedOrderId())
    if hor_back then
        call Hor_Log("later" + s)
    else
        set hor_log = hor_log + s
    endif
endfunction

function Hor_Where takes string s returns nothing
    call Hor_Log(s + " x " + I2S(R2I(GetUnitX(hor_unit) + 5000.5) / 10 * 10 - 5000) + " y " + I2S(R2I(GetUnitY(hor_unit) + 5000.5) / 10 * 10 - 5000) + " now " + I2S(GetUnitCurrentOrder(hor_unit)))
endfunction

// The order of case i: 0 to 7 to a paused Footman, 8 to 15 to a stunned Paladin.
function Hor_Order takes integer i returns nothing
    local integer k = i
    local boolean b = false
    local string s = ""
    if i >= 8 then
        set k = i - 8
    endif
    set hor_log = ""
    if k == 0 then
        set s = "stop"
        set b = IssueImmediateOrder(hor_unit, "stop")
    elseif k == 1 then
        set s = "holdposition"
        set b = IssueImmediateOrder(hor_unit, "holdposition")
    elseif k == 2 then
        set s = "move at a point"
        set b = IssuePointOrder(hor_unit, "move", -1000.0, 600.0)
    elseif k == 3 then
        set s = "attack at a point"
        set b = IssuePointOrder(hor_unit, "attack", -1000.0, 600.0)
    elseif k == 4 then
        set s = "attack at a foe"
        set b = IssueTargetOrder(hor_unit, "attack", hor_foe)
    elseif k == 5 then
        set s = "smart at a point"
        set b = IssuePointOrder(hor_unit, "smart", -1000.0, 600.0)
    elseif k == 6 then
        set s = "move without a target"
        set b = IssueImmediateOrder(hor_unit, "move")
    else
        set s = "defend or divineshield"
        if i >= 8 then
            set b = IssueImmediateOrder(hor_unit, "divineshield")
        else
            set b = IssueImmediateOrder(hor_unit, "defend")
        endif
    endif
    if b then
        set hor_log = "true" + hor_log
    else
        set hor_log = "false" + hor_log
    endif
    set hor_back = true
    call Hor_Where(s + " " + hor_log)
endfunction

function Hor_Remove takes unit u returns nothing
    if u != null then
        call RemoveUnit(u)
    endif
endfunction

function Hor_Step takes nothing returns nothing
    if hor_look == -1 then
        set hor_look = 0
        call Hor_Order(hor_case)
        call TimerStart(hor_wait, 0.5, false, function Hor_Step)
        return
    elseif hor_look == 0 then
        set hor_look = 1
        call Hor_Where("at 0.5")
        if hor_case < 8 then
            call PauseUnit(hor_unit, false)
            call Hor_Where("let go")
        endif
        call TimerStart(hor_wait, 0.5, false, function Hor_Step)
        return
    elseif hor_look == 1 then
        set hor_look = 2
        call Hor_Where("at 1.0")
        call TimerStart(hor_wait, 1.0, false, function Hor_Step)
        return
    elseif hor_look == 2 then
        set hor_look = 3
        call Hor_Where("at 2.0")
        call TimerStart(hor_wait, 2.0, false, function Hor_Step)
        return
    elseif hor_case >= 0 then
        call Hor_Where("at 4.0")
    endif
    call Hor_Remove(hor_unit)
    call Hor_Remove(hor_king)
    call Hor_Remove(hor_foe)
    set hor_king = null
    set hor_case = hor_case + 1
    if hor_case == 16 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("heldorders.txt")
        return
    endif
    set hor_back = false
    set hor_stun = false
    set hor_look = -1
    call Hor_Log("case " + I2S(hor_case))
    set hor_foe = CreateUnit(Player(1), 'hfoo', -700.0, 0.0, 180.0)
    call PauseUnit(hor_foe, true)
    call SetUnitInvulnerable(hor_foe, false)
    if hor_case < 8 then
        set hor_unit = CreateUnit(Player(0), 'hfoo', -1000.0, 0.0, 90.0)
        call IssuePointOrder(hor_unit, "move", -1400.0, 0.0)
        call PauseUnit(hor_unit, true)
        call Hor_Order(hor_case)
        set hor_look = 0
        call TimerStart(hor_wait, 0.5, false, function Hor_Step)
        return
    endif
    call PauseUnit(hor_foe, false)
    call PauseUnit(hor_foe, true)
    set hor_unit = CreateUnit(Player(0), 'Hpal', -1000.0, 0.0, 90.0)
    call SelectHeroSkill(hor_unit, 'AHds')
    set hor_king = CreateUnit(Player(1), 'Hmkg', -1300.0, 0.0, 0.0)
    call SelectHeroSkill(hor_king, 'AHtb')
    call IssueTargetOrder(hor_king, "thunderbolt", hor_unit)
endfunction

// The bolt landed.
function Hor_Hit takes nothing returns nothing
    if GetTriggerUnit() == hor_unit and hor_case >= 8 and not hor_stun then
        set hor_stun = true
        call PauseUnit(hor_king, true)
        call TimerStart(hor_wait, 0.2, false, function Hor_Step)
    endif
endfunction

function Hor_Cast takes nothing returns nothing
    local trigger t
    if GetTriggerUnit() == hor_king then
        set t = CreateTrigger()
        call TriggerRegisterUnitEvent(t, hor_unit, EVENT_UNIT_DAMAGED)
        call TriggerAddAction(t, function Hor_Hit)
        set t = null
    endif
endfunction

// Lost Temple's creeps would join in.
function Hor_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call Hor_Clear()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Hor_Event)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function Hor_Cast)
    set hor_wait = CreateTimer()
    call TimerStart(hor_wait, 0.5, false, function Hor_Step)
    set t = null
endfunction
