// #3001: what an idle worker does when an enemy hits it. Lost Temple's centre creeps are removed first. Rounds of three
// units 1000 apart at y -100. At 1 s a paused attacker appears south of each and hits it once for 5 at 1.2 s
// (UnitDamageTarget, an attack), in kinds 16 to 18 again 0.5, 1.0 and 3.0 s later.
// "PROBE ev <kind> <ms after the hit> <order> <point|target|none> <y> <x>" for each order event, the point measured
// from where the unit was hit, and every 0.25 s until 5 s after it
// "PROBE at <kind> <ms> <order> <y> <x> <attacker's lost life>". "PROBE foe <kind> <y> <x>" is the attacker's place.
// The kinds are in Iw_Set.
// globals
//     unit array iw_unit
//     unit array iw_foe
//     real array iw_x
//     real array iw_y
//     integer array iw_id
//     integer array iw_by
//     integer array iw_owner
//     real array iw_far
//     integer iw_ms = 0
//     integer iw_first = 1
//     integer iw_n = 0
//     constant integer IW_KINDS = 33
// endglobals

function Iw_Add takes integer owner, integer id, integer by, real far returns nothing
    set iw_n = iw_n + 1
    set iw_owner[iw_n] = owner
    set iw_id[iw_n] = id
    set iw_by[iw_n] = by
    set iw_far[iw_n] = far
endfunction

function Iw_Set takes nothing returns nothing
    call Iw_Add(0, 'hpea', 'hfoo', 100.0) // 1 to 3: how far off the Footman stands
    call Iw_Add(0, 'hpea', 'hfoo', 150.0)
    call Iw_Add(0, 'hpea', 'hfoo', 400.0)
    call Iw_Add(0, 'hpea', 'hrif', 150.0) // 4 to 6: the attacker's range
    call Iw_Add(0, 'hpea', 'hrif', 400.0)
    call Iw_Add(0, 'hpea', 'hgry', 150.0)
    call Iw_Add(0, 'opeo', 'hfoo', 150.0) // 7 to 11: the other workers
    call Iw_Add(0, 'uaco', 'hfoo', 150.0)
    call Iw_Add(0, 'ewsp', 'hfoo', 150.0)
    call Iw_Add(0, 'ugho', 'hfoo', 150.0)
    call Iw_Add(0, 'hmil', 'hfoo', 150.0)
    call Iw_Add(0, 'hfoo', 'hfoo', 150.0) // 12: a Footman made a worker by UnitAddType
    call Iw_Add(1, 'hpea', 'hfoo', 150.0) // 13 to 15: the computer's
    call Iw_Add(1, 'opeo', 'hrif', 400.0)
    call Iw_Add(1, 'uaco', 'hfoo', 150.0)
    call Iw_Add(0, 'hpea', 'hfoo', 150.0) // 16 to 18: hit again 0.5, 1.0 and 3.0 s later
    call Iw_Add(0, 'hpea', 'hfoo', 150.0)
    call Iw_Add(0, 'hpea', 'hfoo', 150.0)
    call Iw_Add(0, 'hpea', 'hfoo', 150.0) // 19: on Hold Position
    call Iw_Add(0, 'hpea', 'hpea', 150.0) // 20: by a Peasant
    call Iw_Add(0, 'hpea', 'ewsp', 150.0) // 21: by a unit without a weapon
    call Iw_Add(0, 'hpea', 'hkni', 150.0) // 22: by a Knight
    call Iw_Add(0, 'hpea', 'hmtm', 400.0) // 23: by a Mortar Team
    call Iw_Add(0, 'hpea', 'hfoo', 150.0) // 24: no longer a worker by UnitRemoveType
    call Iw_Add(0, 'hpea', 'hfoo', 150.0) // 25: by a Footman that UnitAddType made a worker
    call Iw_Add(0, 'hpea', 'hpea', 150.0) // 26: by a Peasant that UnitRemoveType made none
    call Iw_Add(0, 'hpea', 'hfoo', 150.0) // 27: by a Footman without Aatk
    call Iw_Add(0, 'hpea', 'hfoo', 90.0) // 28: on Hold Position, the attacker in its reach
    call Iw_Add(0, 'hpea', 'hgtw', 400.0) // 29: by a Guard Tower
    call Iw_Add(1, 'hpea', 'hpea', 150.0) // 30: the computer's, by a Peasant
    call Iw_Add(0, 'ewsp', 'hpea', 150.0) // 31: a Wisp by a Peasant
    call Iw_Add(0, 'hpea', 'hfoo', 1300.0) // 32: from out of sight
    call Iw_Add(0, 'uaco', 'uaco', 150.0) // 33: an Acolyte by an Acolyte
endfunction

function Iw_Slot takes unit u returns integer
    local integer n = 1
    loop
        exitwhen n > 3
        if iw_unit[n] == u then
            return n
        endif
        set n = n + 1
    endloop
    return 0
endfunction

function Iw_Where takes integer n, real x, real y returns string
    return " " + I2S(R2I(y - iw_y[n])) + " " + I2S(R2I(x - iw_x[n]))
endfunction

function Iw_Order takes nothing returns nothing
    local integer n = Iw_Slot(GetTriggerUnit())
    local string s
    if n == 0 or iw_ms < 1100 then
        return
    endif
    set s = "PROBE ev " + I2S(iw_first + n - 1) + " " + I2S(iw_ms - 1200) + " " + I2S(GetIssuedOrderId())
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " point" + Iw_Where(n, GetOrderPointX(), GetOrderPointY())
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = s + " target"
    else
        set s = s + " none"
    endif
    call Preload(s)
endfunction

function Iw_Make takes nothing returns nothing
    local integer n = 1
    local integer k
    loop
        exitwhen n > 3
        set k = iw_first + n - 1
        if iw_unit[n] != null then
            call RemoveUnit(iw_unit[n])
            call RemoveUnit(iw_foe[n])
        endif
        set iw_foe[n] = null
        set iw_unit[n] = CreateUnit(Player(iw_owner[k]), iw_id[k], -2250.0 + 1000.0 * I2R(n), -100.0, 270.0)
        if k == 12 then
            call UnitAddType(iw_unit[n], UNIT_TYPE_PEON)
        elseif k == 19 or k == 28 then
            call IssueImmediateOrder(iw_unit[n], "holdposition")
        elseif k == 24 then
            call UnitRemoveType(iw_unit[n], UNIT_TYPE_PEON)
        endif
        set n = n + 1
    endloop
    set iw_ms = 0
endfunction

function Iw_Step takes integer n returns nothing
    local integer k = iw_first + n - 1
    local integer after = iw_ms - 1200
    if iw_ms == 1000 then
        set iw_x[n] = GetUnitX(iw_unit[n])
        set iw_y[n] = GetUnitY(iw_unit[n])
        set iw_foe[n] = CreateUnit(Player(1 - iw_owner[k]), iw_by[k], iw_x[n], iw_y[n] - iw_far[k], 90.0)
        call PauseUnit(iw_foe[n], true)
        if k == 25 then
            call UnitAddType(iw_foe[n], UNIT_TYPE_PEON)
        elseif k == 26 then
            call UnitRemoveType(iw_foe[n], UNIT_TYPE_PEON)
        elseif k == 27 then
            call UnitRemoveAbility(iw_foe[n], 'Aatk')
        endif
        call Preload("PROBE foe " + I2S(k) + Iw_Where(n, GetUnitX(iw_foe[n]), GetUnitY(iw_foe[n])))
    endif
    if after == 0 or (k == 16 and after == 500) or (k == 17 and after == 1000) or (k == 18 and after == 3000) then
        call UnitDamageTarget(iw_foe[n], iw_unit[n], 5.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
    if after >= 0 and after <= 5000 and ModuloInteger(after, 250) == 0 then
        call Preload("PROBE at " + I2S(k) + " " + I2S(after) + " " + I2S(GetUnitCurrentOrder(iw_unit[n])) + Iw_Where(n, GetUnitX(iw_unit[n]), GetUnitY(iw_unit[n])) + " " + I2S(R2I(GetUnitState(iw_foe[n], UNIT_STATE_MAX_LIFE) - GetUnitState(iw_foe[n], UNIT_STATE_LIFE) + 0.5)))
    endif
endfunction

function Iw_Tick takes nothing returns nothing
    set iw_ms = iw_ms + 50
    call Iw_Step(1)
    call Iw_Step(2)
    call Iw_Step(3)
    if iw_ms == 6300 then
        set iw_first = iw_first + 3
        if iw_first > IW_KINDS then
            call Preload("PROBE done S end")
            call PreloadGenEnd("idle-worker-hit.txt")
            call PauseTimer(GetExpiredTimer())
        else
            call Iw_Make()
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local unit u
    local integer p = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    loop
        exitwhen p > 1
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set p = p + 1
    endloop
    call TriggerAddAction(t, function Iw_Order)
    call Iw_Set()
    call Iw_Make()
    call TimerStart(CreateTimer(), 0.05, true, function Iw_Tick)
endfunction
