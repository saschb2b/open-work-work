//===========================================================================
// PROBE (issue #1474): point orders given during a morph. Four Demon Hunters (level 6, Metamorphosis, Dur 1.5) and four
// Druids of the Claw (Bear Form, Dur 1.45) morph by script at once; 0.2 s later each gets one point order 400 south of
// it: "move", "smart", "attack" (attack-move) or "patrol". Two more Demon Hunters that do not morph get "smart" and
// "move" at the same moment, the controls. Logged with the seconds since the morph's order: the second
// order's result and the current order then, every issued order event, each ENDCAST and FINISH with the current order,
// and the current order and how far each unit went 1.0 s and 2.0 s after the second order.
// Run: tools/oww.py parity tools/parity/probes/morph-order-wait.j --record
//
// globals
//         unit array mow_u
//         string array mow_ord
//         real array mow_y
//         integer mow_n = 10
//         timer mow_clock = null
// endglobals
//===========================================================================
function Mow_Now takes nothing returns string
    return R2SW(TimerGetElapsed(mow_clock), 1, 2)
endfunction

function Mow_Idx takes unit x returns integer
    local integer i = 0
    loop
        exitwhen i >= mow_n
        if mow_u[i] == x then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Mow_Spell takes nothing returns nothing
    local integer i = Mow_Idx(GetTriggerUnit())
    local string s = "finish"
    if i < 0 then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set s = "endcast"
    endif
    call Preload("PROBE " + I2S(i) + " " + s + " t=" + Mow_Now() + " cur=" + OrderId2String(GetUnitCurrentOrder(mow_u[i])))
endfunction

function Mow_Issued takes nothing returns nothing
    local integer i = Mow_Idx(GetTriggerUnit())
    if i >= 0 then
        call Preload("PROBE " + I2S(i) + " issued " + OrderId2String(GetIssuedOrderId()) + " t=" + Mow_Now())
    endif
endfunction

function Mow_Look takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= mow_n
        call Preload("PROBE " + I2S(i) + " look t=" + Mow_Now() + " cur=" + OrderId2String(GetUnitCurrentOrder(mow_u[i])) + " went=" + I2S(R2I(mow_y[i] - GetUnitY(mow_u[i]) + 0.5)))
        set i = i + 1
    endloop
endfunction

function Mow_Done takes nothing returns nothing
    call Mow_Look()
    call Preload("PROBE done S end")
    call PreloadGenEnd("morphorder1474.txt")
endfunction

function Mow_Second takes nothing returns nothing
    local integer i = 0
    local boolean ok
    loop
        exitwhen i >= mow_n
        set ok = IssuePointOrder(mow_u[i], mow_ord[i], GetUnitX(mow_u[i]), mow_y[i] - 400.0)
        call Preload("PROBE " + I2S(i) + " " + mow_ord[i] + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " t=" + Mow_Now() + " cur=" + OrderId2String(GetUnitCurrentOrder(mow_u[i])))
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 1.0, false, function Mow_Look)
    call TimerStart(CreateTimer(), 2.0, false, function Mow_Done)
endfunction

function Mow_Morph takes nothing returns nothing
    local integer i = 0
    call TimerStart(mow_clock, 1000.0, false, null)
    loop
        exitwhen i >= mow_n
        if i < 4 then
            call IssueImmediateOrder(mow_u[i], "metamorphosis")
        elseif i < 8 then
            call IssueImmediateOrder(mow_u[i], "bearform")
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.2, false, function Mow_Second)
endfunction

function Mow_Put takes integer i, integer id, integer abil, string order returns nothing
    set mow_u[i] = CreateUnit(Player(0), id, -2700.0 + 600.0 * i, 0.0, 270.0)
    set mow_ord[i] = order
    set mow_y[i] = GetUnitY(mow_u[i])
    if IsUnitType(mow_u[i], UNIT_TYPE_HERO) then
        call SetHeroLevel(mow_u[i], 6, false)
        call SelectHeroSkill(mow_u[i], abil)
    endif
    call SetUnitState(mow_u[i], UNIT_STATE_MANA, 1000.0)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger o = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set mow_clock = CreateTimer()
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call Mow_Put(0, 'Edem', 'AEme', "move")
    call Mow_Put(1, 'Edem', 'AEme', "smart")
    call Mow_Put(2, 'Edem', 'AEme', "attack")
    call Mow_Put(3, 'Edem', 'AEme', "patrol")
    call Mow_Put(4, 'edoc', 'Abrf', "move")
    call Mow_Put(5, 'edoc', 'Abrf', "smart")
    call Mow_Put(6, 'edoc', 'Abrf', "attack")
    call Mow_Put(7, 'edoc', 'Abrf', "patrol")
    call Mow_Put(8, 'Edem', 'AEme', "smart")
    call Mow_Put(9, 'Edem', 'AEme', "move")
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerAddAction(t, function Mow_Spell)
    call TriggerRegisterPlayerUnitEvent(o, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(o, function Mow_Issued)
    call TimerStart(CreateTimer(), 2.0, false, function Mow_Morph)
endfunction
