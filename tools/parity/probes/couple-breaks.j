// PROBE (#3079): what becomes of a pair that is to become one when one of the two is stopped, sent away or dies, when the
// partner is far, when two want the same one, and whether a wait that was cut leaves a cooldown. Every case has a place of
// its own on the flat map (docs/retail-measurement.md#a-probe-map).
// Rows: the case, then in order of the events the seconds since the orders, the unit (p the Archer, q the Hippogryph, r a
// second Archer, n another) and what it told: o ID, t ID>UNIT or jnt_ ID for an issued order, H C E F N for a spell's channel,
// cast, effect, finish and end, d KILLER for a death, u for a unit that enters the map's region (its filter), "now ID" and
// "qnow ID" the unit's order when it changed (looked at every 0.02 s), h1 h0 hidden or not, [ and ] around the script's own
// call with its answer. "at" rows: each case's units at 0, 1, 3 and 12 s.
// Run: tools/oww.py parity couple-breaks --stock MAP --ensure --timeout 200
//
// globals
//     timer jnt_clock = null
//     unit array jnt_p
//     unit array jnt_q
//     unit array jnt_r
//     integer array jnt_qorder
//     item jnt_thing = null
//     string array jnt_name
//     string array jnt_log
//     integer array jnt_what
//     integer array jnt_order
//     boolean array jnt_hid
//     integer jnt_n = 0
//     boolean jnt_on = false
// endglobals

function JNT_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function JNT_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function JNT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("couple-breaks.txt")
endfunction

function JNT_Case takes unit u returns integer
    local integer i = 1
    local integer best = 0
    local real least = 420.0
    local real d
    loop
        exitwhen i > jnt_n
        if u == jnt_p[i] or u == jnt_q[i] or u == jnt_r[i] then
            return i
        endif
        set i = i + 1
    endloop
    set i = 1
    loop
        exitwhen i > jnt_n
        set d = SquareRoot(Pow(GetUnitX(u) - (-2700.0 + 1800.0 * ModuloInteger(i, 4)), 2.0) + Pow(GetUnitY(u) - (2300.0 - 800.0 * (i / 4)), 2.0))
        if d < least then
            set least = d
            set best = i
        endif
        set i = i + 1
    endloop
    return best
endfunction

function JNT_Who takes unit u returns string
    local integer i = JNT_Case(u)
    if u == null then
        return "null"
    elseif u == jnt_p[i] then
        return "p"
    elseif u == jnt_q[i] then
        return "q"
    elseif u == jnt_r[i] then
        return "r"
    endif
    return "n" + UnitId2String(GetUnitTypeId(u))
endfunction

function JNT_Say takes integer i, string what returns nothing
    if jnt_on then
        set jnt_log[i] = jnt_log[i] + " " + R2SW(TimerGetElapsed(jnt_clock), 1, 2) + what
    endif
endfunction

function JNT_Log takes unit u, string what returns nothing
    call JNT_Say(JNT_Case(u), JNT_Who(u) + ":" + what)
endfunction

function JNT_O takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "o" + I2S(GetIssuedOrderId()))
endfunction
function JNT_T takes nothing returns nothing
    if GetOrderTargetItem() != null then
        call JNT_Log(GetTriggerUnit(), "t" + I2S(GetIssuedOrderId()) + ">item now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    else
        call JNT_Log(GetTriggerUnit(), "t" + I2S(GetIssuedOrderId()) + ">" + JNT_Who(GetOrderTargetUnit()))
    endif
endfunction
function JNT_P takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "jnt_" + I2S(GetIssuedOrderId()))
endfunction
function JNT_H takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "H" + JNT_Who(GetSpellTargetUnit()))
endfunction
function JNT_C takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "C" + JNT_Who(GetSpellTargetUnit()))
endfunction
function JNT_E takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "E" + JNT_Who(GetSpellTargetUnit()))
endfunction
function JNT_F takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "F")
endfunction
function JNT_N takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "N")
endfunction
function JNT_S takes nothing returns nothing
    call JNT_Log(GetSummonedUnit(), "S")
endfunction
function JNT_D takes nothing returns nothing
    call JNT_Log(GetTriggerUnit(), "d" + JNT_Who(GetKillingUnit()))
endfunction
function JNT_U takes nothing returns boolean
    call JNT_Log(GetFilterUnit(), "u")
    return false
endfunction
function JNT_Begun takes nothing returns nothing
    local integer i = JNT_Case(GetConstructingStructure())
    if jnt_q[i] == null then
        set jnt_q[i] = GetConstructingStructure()
    endif
    call JNT_Say(i, "b now " + I2S(GetUnitCurrentOrder(jnt_p[i])))
endfunction
function JNT_Cancelled takes nothing returns nothing
    call JNT_Log(GetCancelledStructure(), "c")
endfunction
function JNT_Finished takes nothing returns nothing
    call JNT_Log(GetConstructedStructure(), "B")
endfunction

function JNT_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), what, null)
    call TriggerAddAction(t, run)
endfunction

function JNT_Look takes nothing returns nothing
    local integer i = 1
    local integer k
    loop
        exitwhen i > jnt_n
        set k = GetUnitCurrentOrder(jnt_p[i])
        if k != jnt_order[i] then
            set jnt_order[i] = k
            call JNT_Say(i, "now " + I2S(k))
        endif
        set k = GetUnitCurrentOrder(jnt_q[i])
        if k != jnt_qorder[i] then
            set jnt_qorder[i] = k
            call JNT_Say(i, "qnow " + I2S(k))
        endif
        if IsUnitHidden(jnt_p[i]) != jnt_hid[i] then
            set jnt_hid[i] = not jnt_hid[i]
            if jnt_hid[i] then
                call JNT_Say(i, "h1")
            else
                call JNT_Say(i, "h0")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function JNT_Put takes string name, integer a, integer b, real apart, integer what returns nothing
    local real x
    local real y
    set jnt_n = jnt_n + 1
    set x = -2700.0 + 1800.0 * ModuloInteger(jnt_n, 4)
    set y = 2300.0 - 800.0 * (jnt_n / 4)
    set jnt_p[jnt_n] = CreateUnit(Player(0), a, x, y, 0.0)
    if b != 0 then
        set jnt_q[jnt_n] = CreateUnit(Player(0), b, x + apart, y, 180.0)
    endif
    if a == 'uaco' then
        call SetBlight(Player(0), x + 200.0, y, 500.0, true)
    endif
    set jnt_name[jnt_n] = name
    set jnt_what[jnt_n] = what
    set jnt_log[jnt_n] = ""
endfunction

function JNT_One takes unit u returns string
    if u == null or GetUnitTypeId(u) == 0 then
        return "gone"
    endif
    return UnitId2String(GetUnitTypeId(u)) + ":" + R2SW(GetUnitX(u), 1, 0) + "," + R2SW(GetUnitY(u), 1, 0) + ":o" + I2S(GetUnitCurrentOrder(u)) + ":h" + JNT_B(IsUnitHidden(u)) + ":" + R2SW(GetWidgetLife(u), 1, 0)
endfunction

function JNT_At takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > jnt_n
        call Preload("PROBE at " + I2S(R2I(TimerGetElapsed(jnt_clock) + 0.5)) + " " + jnt_name[i] + " p=" + JNT_One(jnt_p[i]) + " q=" + JNT_One(jnt_q[i]) + " r=" + JNT_One(jnt_r[i]))
        set i = i + 1
    endloop
endfunction

function JNT_Rows takes nothing returns nothing
    local integer i = 1
    call JNT_At()
    set jnt_on = false
    loop
        exitwhen i > jnt_n
        call Preload("PROBE " + jnt_name[i] + " |" + jnt_log[i])
        set i = i + 1
    endloop
    call JNT_End()
endfunction

// what the unit is told: 1 to 3 its orders at u, 4 stop, 5 a walk away, 6 its death
function JNT_Tell takes integer i, unit u, unit v, integer k returns nothing
    local boolean b = true
    call JNT_Say(i, "[")
    if k == 1 then
        set b = IssueTargetOrder(u, "coupletarget", v)
    elseif k == 2 then
        set b = IssueTargetOrder(u, "smart", v)
    elseif k == 3 then
        set b = IssueImmediateOrder(u, "coupleinstant")
    elseif k == 4 then
        set b = IssueImmediateOrder(u, "stop")
    elseif k == 5 then
        set b = IssuePointOrder(u, "move", GetUnitX(u), GetUnitY(u) - 300.0)
    elseif k == 6 then
        call KillUnit(u)
    endif
    call JNT_Say(i, JNT_B(b) + "]")
endfunction

function JNT_T7 takes nothing returns nothing
    call JNT_Tell(4, jnt_p[4], null, 5)
    call JNT_Tell(5, jnt_p[5], null, 4)
    call JNT_Tell(6, jnt_q[6], null, 4)
    call JNT_Tell(10, jnt_p[10], null, 5)
endfunction
function JNT_T10 takes nothing returns nothing
    call JNT_Tell(1, jnt_p[1], null, 4)
    call JNT_Tell(2, jnt_q[2], null, 6)
    call JNT_Tell(3, jnt_q[3], null, 6)
    call JNT_Tell(12, jnt_p[12], null, 6)
endfunction
function JNT_T11 takes nothing returns nothing
    call JNT_Tell(1, jnt_p[1], jnt_q[1], 1)
endfunction
function JNT_T20 takes nothing returns nothing
    call JNT_Tell(1, jnt_p[1], null, 3)
endfunction

function JNT_Go takes nothing returns nothing
    call TimerStart(jnt_clock, 100.0, false, null)
    set jnt_on = true
    call JNT_Tell(11, jnt_p[11], jnt_q[11], 2)
    call SetPlayerTechResearched(Player(0), 'Reht', 1)
    call JNT_Tell(1, jnt_p[1], jnt_q[1], 1)
    call JNT_Tell(2, jnt_p[2], jnt_q[2], 1)
    call JNT_Tell(3, jnt_p[3], jnt_q[3], 2)
    call JNT_Tell(4, jnt_p[4], jnt_q[4], 2)
    call JNT_Tell(5, jnt_p[5], jnt_q[5], 2)
    call JNT_Tell(6, jnt_p[6], jnt_q[6], 2)
    call JNT_Tell(7, jnt_p[7], null, 3)
    call JNT_Tell(8, jnt_p[8], jnt_q[8], 2)
    call JNT_Tell(9, jnt_p[9], jnt_q[9], 2)
    call JNT_Tell(9, jnt_r[9], jnt_q[9], 2)
    call JNT_Tell(10, jnt_q[10], jnt_p[10], 2)
    call JNT_Tell(12, jnt_q[12], jnt_p[12], 2)
    call JNT_At()
    call TimerStart(CreateTimer(), 0.02, true, function JNT_Look)
    call TimerStart(CreateTimer(), 0.7, false, function JNT_T7)
    call TimerStart(CreateTimer(), 1.0, false, function JNT_At)
    call TimerStart(CreateTimer(), 1.05, false, function JNT_T10)
    call TimerStart(CreateTimer(), 1.15, false, function JNT_T11)
    call TimerStart(CreateTimer(), 2.0, false, function JNT_T20)
    call TimerStart(CreateTimer(), 3.0, false, function JNT_At)
    call TimerStart(CreateTimer(), 12.0, false, function JNT_Rows)
endfunction

function JNT_Run takes nothing returns nothing
    local region r = CreateRegion()
    set jnt_clock = CreateTimer()
    call RegionAddRect(r, GetWorldBounds())
    call TriggerRegisterEnterRegion(CreateTrigger(), r, Condition(function JNT_U))
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call JNT_Hear(EVENT_PLAYER_UNIT_ISSUED_ORDER, function JNT_O)
    call JNT_Hear(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function JNT_T)
    call JNT_Hear(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function JNT_P)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function JNT_H)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function JNT_C)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function JNT_E)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function JNT_F)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function JNT_N)
    call JNT_Hear(EVENT_PLAYER_UNIT_DEATH, function JNT_D)
    call JNT_Put("wait stopped", 'earc', 'ehip', 400.0, 0)
    call JNT_Put("wait partner dies", 'earc', 'ehip', 400.0, 0)
    call JNT_Put("called partner dies", 'earc', 'ehip', 800.0, 0)
    call JNT_Put("called archer goes", 'earc', 'ehip', 800.0, 0)
    call JNT_Put("called archer stops", 'earc', 'ehip', 800.0, 0)
    call JNT_Put("called partner stops", 'earc', 'ehip', 800.0, 0)
    call JNT_Put("at once 1000 away", 'earc', 'ehip', 1000.0, 0)
    call JNT_Put("smart 1100 away", 'earc', 'ehip', 1100.0, 0)
    call JNT_Put("two archers", 'earc', 'ehip', 700.0, 0)
    set jnt_r[jnt_n] = CreateUnit(Player(0), 'earc', GetUnitX(jnt_p[jnt_n]), GetUnitY(jnt_p[jnt_n]) - 250.0, 0.0)
    call JNT_Put("comes archer goes", 'earc', 'ehip', 800.0, 0)
    call JNT_Put("no taming", 'earc', 'ehip', 700.0, 0)
    call JNT_Put("comes archer dies", 'earc', 'ehip', 800.0, 0)
    call TimerStart(CreateTimer(), 2.0, false, function JNT_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function JNT_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function JNT_Run)
endfunction
