// SCENE for input-probe.py (#3082, #3083): a player's clicks on a unit that stands too near for artillery or that no
// weapon can hit. The script (input-misfit.txt) plays each stage on units at the start location:
//   s1 Mortar Team, right click on a hostile Footman 160 away       s2 Attack on it
//   s3 Mortar Team and Footman, Attack on it                         s4 Mortar Team, Attack on an own Footman 160 away
//   s5 Footman, right click on a hostile Gryphon Rider               s6 Attack on it
//   s7 Footman and Rifleman, Attack on the Gryphon Rider             s8 Mortar Team, right click on a hostile Farm 320 away
//   s9 Mortar Team, Attack Ground 160 away                           s10 the same with a second Mortar Team 460 away
//   s11 as s1, s12 as s3 with the Mortar Team 460 away, the target put 700 away 2.5 s after it
//   Attack 160 away: s13 a Siege Engine on a Footman, s14 a Sorceress on a Spell Breaker, s15 a Footman on an
//   invulnerable Footman, s16 a Flying Machine without bombs on a Footman, s17 to s19 a Siege Engine
//   on a Gryphon Rider and the Flying Machine on a Farm and on a Healing Ward
//   s20 Footman, right click on an invulnerable Footman 160 away
// Rows as input-order-owners.j. "END <stage>" says 2.2 s after the click (s11 and s12: 8.7 s) whether the first unit has
// hurt the target, its order and how far it went east.
// globals
//     unit array mf_unit
//     unit mf_aim = null
//     boolean mf_hit = false
// endglobals

function Mf_Order takes integer id returns string
    local string s = OrderId2String(id)
    if id == 0 then
        return "none"
    elseif s == null or s == "" then
        return I2S(id)
    endif
    return s
endfunction

function Mf_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "order"
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "point " + I2S(R2I(GetOrderPointX() - GetStartLocationX(0)))
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target"
    endif
    call IP_Row("EV " + IP_Name(GetTriggerUnit()) + " " + Mf_Order(GetIssuedOrderId()) + " " + s)
endfunction

function Mf_Hurt takes nothing returns nothing
    if GetEventDamageSource() == mf_unit[0] then
        set mf_hit = true
    endif
endfunction

function Mf_End takes nothing returns nothing
    local string s = "no hit, "
    call DestroyTimer(GetExpiredTimer())
    if mf_hit then
        set s = "hit, "
    endif
    call IP_Row("END " + I2S(ip_stage) + " " + s + Mf_Order(GetUnitCurrentOrder(mf_unit[0])) + ", " + I2S(R2I((GetUnitX(mf_unit[0]) - GetStartLocationX(0)) / 10.0)))
endfunction

function Mf_Away takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call IP_Row("AWAY " + I2S(ip_stage) + " " + Mf_Order(GetUnitCurrentOrder(mf_unit[0])))
    call SetUnitX(mf_aim, GetStartLocationX(0) + 700.0)
endfunction

function Mf_Aim takes integer p, integer id, real dx returns nothing
    local trigger t = CreateTrigger()
    set mf_aim = IP_Make(Player(p), id, GetStartLocationX(0) + dx, GetStartLocationY(0), "aim")
    call TriggerRegisterUnitEvent(t, mf_aim, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Mf_Hurt)
    call PauseUnit(mf_aim, true)
endfunction

function Mf_Own takes integer i, integer id, real dx, string name returns nothing
    set mf_unit[i] = IP_Make(Player(0), id, GetStartLocationX(0) + dx, GetStartLocationY(0), name)
    call SetUnitAcquireRange(mf_unit[i], 0.0)
    call SelectUnit(mf_unit[i], true)
endfunction

function Mf_Attackers takes nothing returns nothing
    if ip_stage == 13 then
        call Mf_Own(0, 'hmtt', 0.0, "engine")
        call Mf_Aim(1, 'hfoo', 160.0)
    elseif ip_stage == 14 then
        call Mf_Own(0, 'hsor', 0.0, "sorceress")
        call Mf_Aim(1, 'hspt', 160.0)
    elseif ip_stage == 15 then
        call Mf_Own(0, 'hfoo', 0.0, "foot")
        call Mf_Aim(1, 'hfoo', 160.0)
        call SetUnitInvulnerable(mf_aim, true)
    elseif ip_stage == 16 then
        call Mf_Own(0, 'hgyr', 0.0, "flyer")
        call Mf_Aim(1, 'hfoo', 160.0)
    elseif ip_stage == 17 then
        call Mf_Own(0, 'hmtt', 0.0, "engine")
        call Mf_Aim(1, 'hgry', 160.0)
    elseif ip_stage == 18 then
        call Mf_Own(0, 'hgyr', 0.0, "flyer")
        call Mf_Aim(1, 'hhou', 320.0)
    elseif ip_stage == 19 then
        call Mf_Own(0, 'hgyr', 0.0, "flyer")
        call Mf_Aim(1, 'ohwd', 160.0)
    else
        call Mf_Own(0, 'hfoo', 0.0, "foot")
        call Mf_Aim(1, 'hfoo', 160.0)
        call SetUnitInvulnerable(mf_aim, true)
    endif
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call TimerStart(CreateTimer(), 3.5, false, function Mf_End)
endfunction

function Scene_Stage takes nothing returns nothing
    set mf_hit = false
    if ip_stage > 12 then
        call Mf_Attackers()
        return
    endif
    if ip_stage < 5 or ip_stage >= 8 then
        call Mf_Own(0, 'hmtm', 0.0, "mortar")
    else
        call Mf_Own(0, 'hfoo', 0.0, "foot")
    endif
    if ip_stage == 3 then
        call Mf_Own(1, 'hfoo', -160.0, "foot")
    elseif ip_stage == 7 then
        call Mf_Own(1, 'hrif', -160.0, "rifle")
    elseif ip_stage == 10 or ip_stage == 12 then
        call Mf_Own(1, 'hmtm', -300.0, "mortar2")
    endif
    if ip_stage <= 3 or ip_stage > 10 then
        call Mf_Aim(1, 'hfoo', 160.0)
    elseif ip_stage == 4 then
        call Mf_Aim(0, 'hfoo', 160.0)
    elseif ip_stage == 8 then
        call Mf_Aim(1, 'hhou', 320.0)
    elseif ip_stage > 8 then
        call Mf_Aim(1, 'hfoo', 3000.0)
    else
        call Mf_Aim(1, 'hgry', 160.0)
    endif
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    if ip_stage > 10 then
        call TimerStart(CreateTimer(), 3.8, false, function Mf_Away)
        call TimerStart(CreateTimer(), 10.0, false, function Mf_End)
    else
        call TimerStart(CreateTimer(), 3.5, false, function Mf_End)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Mf_Event)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(136.0)
endfunction
