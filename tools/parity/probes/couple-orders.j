// PROBE (#3079): how an Archer and a Hippogryph become a Hippogryph Rider and how it splits into them: the orders, what
// scripts hear of them, and where the new units stand. Every case has a place of its own on a flat map
// (docs/retail-measurement.md#a-probe-map); its order is given at 0 s. couple-breaks.j has what ends a pair.
// Rows: the case, then in order of the events the seconds since the orders, the unit (p the Archer or the Rider, q the
// Hippogryph, n another) and what it told: o ID, t ID>UNIT or jnf_ ID for an issued order, H C E F N for a spell's channel,
// cast, effect, finish and end, d for a death, u for a unit that enters the map's region (its filter) with its place and
// facing and then the places of p and q, "now ID" the unit's order when it changed (looked at every 0.02 s), h1 h0 hidden
// or not, [ and ] around the script's own call with its answer. "at" rows: each case's units at 0, 1, 3 and 12 s.
// Run: tools/oww.py parity couple-orders --stock MAP --ensure --timeout 200
//
// globals
//     timer jnf_clock = null
//     unit array jnf_p
//     unit array jnf_q
//     item jnf_thing = null
//     string array jnf_name
//     string array jnf_log
//     integer array jnf_what
//     integer array jnf_order
//     boolean array jnf_hid
//     integer jnf_n = 0
//     boolean jnf_on = false
// endglobals

function JNF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function JNF_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function JNF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("couple-orders.txt")
endfunction

function JNF_Case takes unit u returns integer
    local integer i = 1
    local integer best = 0
    local real least = 420.0
    local real d
    loop
        exitwhen i > jnf_n
        if u == jnf_p[i] or u == jnf_q[i] then
            return i
        endif
        set i = i + 1
    endloop
    set i = 1
    loop
        exitwhen i > jnf_n
        set d = SquareRoot(Pow(GetUnitX(u) - (-2700.0 + 900.0 * ModuloInteger(i, 7)), 2.0) + Pow(GetUnitY(u) - (1900.0 - 800.0 * (i / 7)), 2.0))
        if d < least then
            set least = d
            set best = i
        endif
        set i = i + 1
    endloop
    return best
endfunction

function JNF_Who takes unit u returns string
    local integer i = JNF_Case(u)
    if u == null then
        return "null"
    elseif u == jnf_p[i] then
        return "p"
    elseif u == jnf_q[i] then
        return "q"
    endif
    return "n" + UnitId2String(GetUnitTypeId(u))
endfunction

function JNF_Say takes integer i, string what returns nothing
    if jnf_on then
        set jnf_log[i] = jnf_log[i] + " " + R2SW(TimerGetElapsed(jnf_clock), 1, 2) + what
    endif
endfunction

function JNF_Log takes unit u, string what returns nothing
    call JNF_Say(JNF_Case(u), JNF_Who(u) + ":" + what)
endfunction

function JNF_O takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "o" + I2S(GetIssuedOrderId()))
endfunction
function JNF_T takes nothing returns nothing
    if GetOrderTargetItem() != null then
        call JNF_Log(GetTriggerUnit(), "t" + I2S(GetIssuedOrderId()) + ">item now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    else
        call JNF_Log(GetTriggerUnit(), "t" + I2S(GetIssuedOrderId()) + ">" + JNF_Who(GetOrderTargetUnit()))
    endif
endfunction
function JNF_P takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "jnf_" + I2S(GetIssuedOrderId()))
endfunction
function JNF_H takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "H" + JNF_Who(GetSpellTargetUnit()))
endfunction
function JNF_C takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "C" + JNF_Who(GetSpellTargetUnit()))
endfunction
function JNF_E takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "E" + JNF_Who(GetSpellTargetUnit()))
endfunction
function JNF_F takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "F")
endfunction
function JNF_N takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "N")
endfunction
function JNF_S takes nothing returns nothing
    call JNF_Log(GetSummonedUnit(), "S")
endfunction
function JNF_D takes nothing returns nothing
    call JNF_Log(GetTriggerUnit(), "d" + JNF_Who(GetKillingUnit()))
endfunction
function JNF_U takes nothing returns boolean
    call JNF_Log(GetFilterUnit(), "u" + R2SW(GetUnitX(GetFilterUnit()), 1, 0) + "," + R2SW(GetUnitY(GetFilterUnit()), 1, 0) + "," + R2SW(GetUnitFacing(GetFilterUnit()), 1, 0) + " at " + R2SW(GetUnitX(jnf_p[JNF_Case(GetFilterUnit())]), 1, 0) + "," + R2SW(GetUnitY(jnf_p[JNF_Case(GetFilterUnit())]), 1, 0) + "," + R2SW(GetUnitFacing(jnf_p[JNF_Case(GetFilterUnit())]), 1, 0) + " and " + R2SW(GetUnitX(jnf_q[JNF_Case(GetFilterUnit())]), 1, 0) + "," + R2SW(GetUnitY(jnf_q[JNF_Case(GetFilterUnit())]), 1, 0) + "," + R2SW(GetUnitFacing(jnf_q[JNF_Case(GetFilterUnit())]), 1, 0))
    return false
endfunction
function JNF_Begun takes nothing returns nothing
    local integer i = JNF_Case(GetConstructingStructure())
    if jnf_q[i] == null then
        set jnf_q[i] = GetConstructingStructure()
    endif
    call JNF_Say(i, "b now " + I2S(GetUnitCurrentOrder(jnf_p[i])))
endfunction
function JNF_Cancelled takes nothing returns nothing
    call JNF_Log(GetCancelledStructure(), "c")
endfunction
function JNF_Finished takes nothing returns nothing
    call JNF_Log(GetConstructedStructure(), "B")
endfunction

function JNF_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), what, null)
    call TriggerAddAction(t, run)
endfunction

function JNF_Look takes nothing returns nothing
    local integer i = 1
    local integer k
    loop
        exitwhen i > jnf_n
        set k = GetUnitCurrentOrder(jnf_p[i])
        if k != jnf_order[i] then
            set jnf_order[i] = k
            call JNF_Say(i, "now " + I2S(k))
        endif
        if IsUnitHidden(jnf_p[i]) != jnf_hid[i] then
            set jnf_hid[i] = not jnf_hid[i]
            if jnf_hid[i] then
                call JNF_Say(i, "h1")
            else
                call JNF_Say(i, "h0")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function JNF_Put takes string name, integer a, integer b, real apart, integer what returns nothing
    local real x
    local real y
    set jnf_n = jnf_n + 1
    set x = -2700.0 + 900.0 * ModuloInteger(jnf_n, 7)
    set y = 1900.0 - 800.0 * (jnf_n / 7)
    set jnf_p[jnf_n] = CreateUnit(Player(0), a, x, y, 0.0)
    if b != 0 then
        set jnf_q[jnf_n] = CreateUnit(Player(0), b, x + apart, y, 180.0)
    endif
    if a == 'uaco' then
        call SetBlight(Player(0), x + 200.0, y, 500.0, true)
    endif
    set jnf_name[jnf_n] = name
    set jnf_what[jnf_n] = what
    set jnf_log[jnf_n] = ""
endfunction

function JNF_One takes unit u returns string
    if u == null or GetUnitTypeId(u) == 0 then
        return "gone"
    endif
    return UnitId2String(GetUnitTypeId(u)) + ":" + R2SW(GetUnitX(u), 1, 0) + "," + R2SW(GetUnitY(u), 1, 0) + ":o" + I2S(GetUnitCurrentOrder(u)) + ":h" + JNF_B(IsUnitHidden(u)) + ":" + R2SW(GetWidgetLife(u), 1, 0)
endfunction

function JNF_At takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > jnf_n
        call Preload("PROBE at " + I2S(R2I(TimerGetElapsed(jnf_clock) + 0.5)) + " " + jnf_name[i] + " p=" + JNF_One(jnf_p[i]) + " q=" + JNF_One(jnf_q[i]))
        set i = i + 1
    endloop
endfunction

function JNF_Rows takes nothing returns nothing
    local integer i = 1
    call JNF_At()
    set jnf_on = false
    loop
        exitwhen i > jnf_n
        call Preload("PROBE " + jnf_name[i] + " |" + jnf_log[i])
        set i = i + 1
    endloop
    call JNF_End()
endfunction

function JNF_Purse takes nothing returns string
    return I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER))
endfunction

function JNF_Order takes integer i returns nothing
    local integer k = jnf_what[i]
    local real x = GetUnitX(jnf_p[i])
    local real y = GetUnitY(jnf_p[i])
    local boolean b = false
    call JNF_Say(i, "[")
    if k == 1 then
        set b = IssueTargetOrder(jnf_p[i], "coupletarget", jnf_q[i])
    elseif k == 2 then
        set b = IssueTargetOrder(jnf_q[i], "coupletarget", jnf_p[i])
    elseif k == 3 then
        set b = IssueImmediateOrder(jnf_p[i], "coupleinstant")
    elseif k == 4 then
        set b = IssueImmediateOrder(jnf_q[i], "coupleinstant")
    elseif k == 5 then
        set b = IssueImmediateOrder(jnf_p[i], "decouple")
    elseif k == 6 then
        set b = IssueTargetOrder(jnf_p[i], "smart", jnf_q[i])
    elseif k == 7 then
        set b = IssueTargetOrder(jnf_q[i], "smart", jnf_p[i])
    elseif k == 8 then
        set b = IssueImmediateOrder(jnf_p[i], "spiritwolf")
    elseif k == 9 then
        set jnf_thing = CreateItem('rat6', x + 300.0, y)
        set b = IssueTargetOrder(jnf_p[i], "smart", jnf_thing)
    elseif k == 10 then
        set b = IssueBuildOrderById(jnf_p[i], 'uzig', x + 256.0, y)
    elseif k == 11 then
        set b = IssueBuildOrderById(jnf_p[i], 'hhou', x + 256.0, y)
    elseif k == 12 then
        set b = IssueBuildOrderById(jnf_p[i], 'otrb', x + 256.0, y)
    elseif k == 13 then
        set b = IssueBuildOrderById(jnf_p[i], 'emow', x + 256.0, y)
    elseif k == 14 then
        set b = IssueBuildOrderById(jnf_p[i], 'nntg', x + 256.0, y)
    endif
    call JNF_Say(i, JNF_B(b) + "]")
endfunction

function JNF_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(jnf_clock, 100.0, false, null)
    set jnf_on = true
    loop
        exitwhen i > jnf_n
        call JNF_Order(i)
        set i = i + 1
    endloop
    call JNF_At()
    call TimerStart(CreateTimer(), 0.02, true, function JNF_Look)
    call TimerStart(CreateTimer(), 1.0, false, function JNF_At)
    call TimerStart(CreateTimer(), 3.0, false, function JNF_At)
    call TimerStart(CreateTimer(), 5.0, false, function JNF_Rows)
endfunction

function JNF_Run takes nothing returns nothing
    local region r = CreateRegion()
    set jnf_clock = CreateTimer()
    call RegionAddRect(r, GetWorldBounds())
    call TriggerRegisterEnterRegion(CreateTrigger(), r, Condition(function JNF_U))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetPlayerTechResearched(Player(0), 'Reht', 1)
    call JNF_Hear(EVENT_PLAYER_UNIT_ISSUED_ORDER, function JNF_O)
    call JNF_Hear(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function JNF_T)
    call JNF_Hear(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function JNF_P)
    call JNF_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function JNF_H)
    call JNF_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function JNF_C)
    call JNF_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function JNF_E)
    call JNF_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function JNF_F)
    call JNF_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function JNF_N)
    call JNF_Hear(EVENT_PLAYER_UNIT_SUMMON, function JNF_S)
    call JNF_Hear(EVENT_PLAYER_UNIT_DEATH, function JNF_D)
    call JNF_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_START, function JNF_Begun)
    call JNF_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, function JNF_Cancelled)
    call JNF_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function JNF_Finished)
    call JNF_Put("hippogryph couples", 'earc', 'ehip', 400.0, 2)
    call JNF_Put("archer at once", 'earc', 'ehip', 400.0, 3)
    call JNF_Put("hippogryph at once", 'earc', 'ehip', 400.0, 4)
    call JNF_Put("rider parts", 'ehpr', 0, 0.0, 5)
    call SetUnitFacing(jnf_p[4], 90.0)
    call JNF_Put("archer smart", 'earc', 'ehip', 400.0, 6)
    call JNF_Put("hippogryph smart", 'earc', 'ehip', 400.0, 7)
    call TimerStart(CreateTimer(), 2.0, false, function JNF_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function JNF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function JNF_Run)
endfunction
