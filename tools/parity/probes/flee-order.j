// #1580: the order a fleeing unit carries and the events it raises. Lost Temple's centre creeps are removed first. f: a
// Player 0 Footman without Aatk; r: an armed Player 0 Footman; each with an unarmed Player 1 Footman 300 south that
// hits it once for 10 at 0.5 s (UnitDamageTarget, attack true), so f runs and r answers. "PROBE ev" rows log every
// issued-order event of a Player 0 unit: "<ms> <unit> <i|p|t> <order id> <1 when the target is the hitter>"; rows every 0.25 s
// until 3 s give "PROBE t=<ms> f=<order>/<y> r=<order>/<y>".
// globals
//     unit probe_f = null
//     unit probe_r = null
//     unit probe_fa = null
//     unit probe_ra = null
//     integer probe_ms = 0
// endglobals

function Probe_Name takes unit u returns string
    if u == probe_f then
        return "f"
    elseif u == probe_r then
        return "r"
    endif
    return "?"
endfunction

function Probe_Event takes string kind returns nothing
    local unit u = GetTriggerUnit()
    local unit t = GetOrderTargetUnit()
    local string hitter = "0"
    if t != null and (t == probe_fa or t == probe_ra) then
        set hitter = "1"
    endif
    call Preload("PROBE ev " + I2S(probe_ms) + " " + Probe_Name(u) + " " + kind + " " + I2S(GetIssuedOrderId()) + " " + hitter)
endfunction

function Probe_Immediate takes nothing returns nothing
    call Probe_Event("i")
endfunction

function Probe_Point takes nothing returns nothing
    call Probe_Event("p")
endfunction

function Probe_Target takes nothing returns nothing
    call Probe_Event("t")
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_ms = probe_ms + 250
    if probe_ms == 500 then
        call UnitDamageTarget(probe_fa, probe_f, 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call UnitDamageTarget(probe_ra, probe_r, 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " f=" + I2S(GetUnitCurrentOrder(probe_f)) + "/" + I2S(R2I(GetUnitY(probe_f))) + " r=" + I2S(GetUnitCurrentOrder(probe_r)) + "/" + I2S(R2I(GetUnitY(probe_r))))
    if probe_ms >= 3000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("flee-order.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger ti = CreateTrigger()
    local trigger tp = CreateTrigger()
    local trigger tt = CreateTrigger()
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
    set probe_f = CreateUnit(Player(0), 'hfoo', -800.0, 0.0, 270.0)
    call UnitRemoveAbility(probe_f, 'Aatk')
    set probe_fa = CreateUnit(Player(1), 'hfoo', -800.0, -300.0, 90.0)
    call UnitRemoveAbility(probe_fa, 'Aatk')
    set probe_r = CreateUnit(Player(0), 'hfoo', 800.0, 0.0, 270.0)
    set probe_ra = CreateUnit(Player(1), 'hfoo', 800.0, -300.0, 90.0)
    call UnitRemoveAbility(probe_ra, 'Aatk')
    call TriggerRegisterPlayerUnitEvent(ti, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(ti, function Probe_Immediate)
    call TriggerRegisterPlayerUnitEvent(tp, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(tp, function Probe_Point)
    call TriggerRegisterPlayerUnitEvent(tt, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(tt, function Probe_Target)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction
