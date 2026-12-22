// SCENE for input-probe.py (#3215): what the Meat Wagon's two buttons order. Chat line sN, the wagon selected.
// Rows: ev names an order or a spell event of the wagon, the corpse it names, the point and the wagon's current order;
// aboard counts the corpses it holds, whenever that changes.
//   s1  corpses 150 and 400 away; the script presses C, Get Corpse, then clicks the farther one if a cursor is up
//   s2  three corpses aboard; it presses D, Drop All Corpses
//   s3  a corpse 400 away; it right-clicks the Get Corpse button, which switches the autocast
//   s4  a corpse 200 away; it right-clicks the corpse
//   s5  a corpse 700 away, past Get Corpse's Area1 of 600; it presses C. s8 the same with the corpse s7 let out
//   s6  Get Corpse on autocast, the wagon ordered to attack a Farm in reach, a corpse 200 away
//   s7  nine corpses in reach; the script loads eight and then orders the ninth
//   s9  Get Corpse on autocast, a corpse 700 away; s10 one 1000 away, within the wagon's acquisition range of 1150
// globals
//     unit cb_a = null
//     unit array cb_c
//     integer cb_n = 0
//     integer cb_held = 0
//     real cb_x = 0.0
//     real cb_y = 0.0
// endglobals

function CB_Which takes unit u returns string
    if u == null then
        return "none"
    endif
    return IP_Name(u)
endfunction

function CB_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "end"
    local boolean spell = true
    if GetTriggerUnit() != cb_a or ip_keep then
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "channel"
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "cast"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "effect"
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "finish"
    elseif e != EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set spell = false
        set s = "order"
        if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
            set s = "point order"
        elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
            set s = "target order"
        endif
    endif
    if spell then
        call IP_Row("ev " + s + " at " + CB_Which(GetSpellTargetUnit()) + " " + I2S(R2I(GetSpellTargetX() - cb_x)) + "," + I2S(R2I(GetSpellTargetY() - cb_y)) + " now " + I2S(GetUnitCurrentOrder(cb_a)))
    else
        call IP_Row("ev " + s + " " + I2S(GetIssuedOrderId()) + " at " + CB_Which(GetOrderTargetUnit()))
    endif
    set e = null
endfunction

function CB_Look takes nothing returns nothing
    local integer i = 0
    local integer n = 0
    if cb_a == null or ip_keep then
        return
    endif
    loop
        exitwhen i == cb_n
        if IsUnitInTransport(cb_c[i], cb_a) then
            set n = n + 1
        endif
        set i = i + 1
    endloop
    if n != cb_held then
        set cb_held = n
        call IP_Row("aboard " + I2S(n))
    endif
endfunction

function CB_On takes playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, function CB_Event)
    set t = null
endfunction

function CB_Corpse takes real dx, real dy returns nothing
    set cb_c[cb_n] = IP_Tag(CreateCorpse(Player(0), 'hfoo', cb_x + dx, cb_y + dy, 0.0), "corpse" + I2S(cb_n))
    set cb_n = cb_n + 1
endfunction

// The first `n` corpses go aboard unheard.
function CB_Load takes integer n returns nothing
    local integer i = 0
    set ip_keep = true
    loop
        exitwhen i == n
        call IssueTargetOrder(cb_a, "loadcorpse", cb_c[i])
        call TriggerSleepAction(1.4)
        set i = i + 1
    endloop
    set ip_keep = false
    call IP_Row("loaded")
endfunction

function CB_Say takes string s, boolean ok returns nothing
    if ok then
        call IP_Row(s + " true")
    else
        call IP_Row(s + " false")
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    loop
        exitwhen cb_n == 0
        set cb_n = cb_n - 1
        call RemoveUnit(cb_c[cb_n])
    endloop
    set cb_held = 0
    call IP_Clean()
    set cb_a = CreateUnit(Player(0), 'umtw', cb_x, cb_y, 0.0)
    set ip_made[ip_mades] = IP_Tag(cb_a, "wagon")
    set ip_mades = ip_mades + 1
    call SelectUnit(cb_a, true)
    if n == 1 then
        call CB_Corpse(150.0, 0.0)
        call CB_Corpse(400.0, 0.0)
    elseif n == 2 then
        call CB_Corpse(100.0, 0.0)
        call CB_Corpse(100.0, 40.0)
        call CB_Corpse(100.0, -40.0)
        call CB_Load(3)
    elseif n == 3 then
        call CB_Corpse(400.0, 0.0)
    elseif n == 4 then
        call CB_Corpse(200.0, 0.0)
    elseif n == 5 or n == 9 then
        call CB_Corpse(700.0, 0.0)
    elseif n == 10 then
        call CB_Corpse(1000.0, 0.0)
    elseif n == 6 then
        call CB_Corpse(200.0, 200.0)
        call IP_Make(Player(1), 'hhou', cb_x + 640.0, cb_y, "farm")
        call CB_Say("autocast", IssueImmediateOrderById(cb_a, 852051))
        call CB_Say("attack", IssueTargetOrder(cb_a, "attack", ip_made[ip_mades - 1]))
    elseif n == 7 then
        loop
            exitwhen i == 9
            call CB_Corpse(100.0, 10.0 * i - 40.0)
            set i = i + 1
        endloop
        call CB_Load(8)
        call CB_Say("ninth", IssueTargetOrder(cb_a, "loadcorpse", cb_c[8]))
    endif
    if n == 9 or n == 10 then
        call CB_Say("autocast", IssueImmediateOrderById(cb_a, 852051))
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set cb_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set cb_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call CB_On(EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call CB_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call CB_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call CB_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL)
    call CB_On(EVENT_PLAYER_UNIT_SPELL_CAST)
    call CB_On(EVENT_PLAYER_UNIT_SPELL_EFFECT)
    call CB_On(EVENT_PLAYER_UNIT_SPELL_FINISH)
    call CB_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(cb_x, cb_y)
    call TimerStart(CreateTimer(), 0.05, true, function CB_Look)
    call IP_Begin(100.0)
endfunction
