// #3075: what a script's `sacrifice` order on a Sacrificial Pit does. The Acolyte walks in, raises its spell events there
// and is gone when the Shade comes. Every case has a place of its own on the flat map
// (docs/retail-measurement.md#a-probe-map), its order is given at 0 s, and a second thing happens to some at 0.4 s, while
// the Acolyte walks, or at 5 s, while the Pit works.
// Rows: the case, then in order of the events the seconds since the orders, the unit (p the Pit, q the Acolyte, n another)
// and what it told: o ID, t ID>UNIT or sac_ ID for an issued order, H C E F N for a spell's channel, cast, effect, finish and
// end with the caster's place, T+ T- Tx for a unit begun, trained or cancelled, d for a death with its killer, u for a unit
// that enters the map's region (its filter), "now ID" the Acolyte's order when it changed (looked at every 0.02 s), h1 h0
// hidden or not, [ and ] around the script's own call with its answer. "at" rows: each case's units at 0, 1, 6 and 20 s.
// Run: tools/oww.py parity sacrifice-order --stock MAP --ensure --timeout 200
//
// globals
//     timer sac_clock = null
//     unit array sac_p
//     unit array sac_q
//     unit array sac_r
//     string array sac_name
//     string array sac_log
//     integer array sac_what
//     integer array sac_later
//     integer array sac_order
//     boolean array sac_hid
//     integer sac_n = 0
//     boolean sac_on = false
// endglobals

function SAC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SAC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SAC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("sacrifice-order.txt")
endfunction

function SAC_Case takes unit u returns integer
    local integer i = 1
    local integer best = 0
    local real least = 440.0
    local real d
    loop
        exitwhen i > sac_n
        if u == sac_p[i] or u == sac_q[i] or u == sac_r[i] then
            return i
        endif
        set i = i + 1
    endloop
    set i = 1
    loop
        exitwhen i > sac_n
        set d = SquareRoot(Pow(GetUnitX(u) - GetUnitX(sac_p[i]), 2.0) + Pow(GetUnitY(u) - GetUnitY(sac_p[i]), 2.0))
        if d < least then
            set least = d
            set best = i
        endif
        set i = i + 1
    endloop
    return best
endfunction

function SAC_Who takes unit u returns string
    local integer i = SAC_Case(u)
    if u == null then
        return "null"
    elseif u == sac_p[i] then
        return "p"
    elseif u == sac_q[i] then
        return "q"
    elseif u == sac_r[i] then
        return "r"
    endif
    return "n" + UnitId2String(GetUnitTypeId(u))
endfunction

function SAC_Say takes integer i, string what returns nothing
    if sac_on then
        set sac_log[i] = sac_log[i] + " " + R2SW(TimerGetElapsed(sac_clock), 1, 2) + what
    endif
endfunction

function SAC_Log takes unit u, string what returns nothing
    call SAC_Say(SAC_Case(u), SAC_Who(u) + ":" + what)
endfunction

function SAC_O takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "o" + I2S(GetIssuedOrderId()))
endfunction
function SAC_T takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "t" + I2S(GetIssuedOrderId()) + ">" + SAC_Who(GetOrderTargetUnit()))
endfunction
function SAC_P takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "sac_" + I2S(GetIssuedOrderId()))
endfunction
function SAC_Place takes nothing returns string
    return SAC_Who(GetSpellTargetUnit()) + "sac_" + R2SW(GetUnitX(GetTriggerUnit()) - GetUnitX(sac_p[SAC_Case(GetTriggerUnit())]), 1, 0) + "," + R2SW(GetUnitY(GetTriggerUnit()) - GetUnitY(sac_p[SAC_Case(GetTriggerUnit())]), 1, 0)
endfunction
function SAC_H takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "H" + SAC_Place())
endfunction
function SAC_C takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "C" + SAC_Place())
endfunction
function SAC_E takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "E" + SAC_Place())
endfunction
function SAC_F takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "F")
endfunction
function SAC_N takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "N")
endfunction
function SAC_D takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "d" + SAC_Who(GetKillingUnit()))
endfunction
function SAC_U takes nothing returns boolean
    call SAC_Log(GetFilterUnit(), "u" + R2SW(GetUnitX(GetFilterUnit()) - GetUnitX(sac_p[SAC_Case(GetFilterUnit())]), 1, 0) + "," + R2SW(GetUnitY(GetFilterUnit()) - GetUnitY(sac_p[SAC_Case(GetFilterUnit())]), 1, 0))
    return false
endfunction
function SAC_Begun takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "T+" + UnitId2String(GetTrainedUnitType()))
endfunction
function SAC_Done takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "T-" + UnitId2String(GetTrainedUnitType()))
endfunction
function SAC_Cancelled takes nothing returns nothing
    call SAC_Log(GetTriggerUnit(), "Tx" + UnitId2String(GetTrainedUnitType()))
endfunction

function SAC_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), what, null)
    call TriggerAddAction(t, run)
endfunction

function SAC_Look takes nothing returns nothing
    local integer i = 1
    local integer k
    loop
        exitwhen i > sac_n
        set k = GetUnitCurrentOrder(sac_q[i])
        if k != sac_order[i] then
            set sac_order[i] = k
            call SAC_Say(i, "now " + I2S(k))
        endif
        if IsUnitHidden(sac_q[i]) != sac_hid[i] then
            set sac_hid[i] = not sac_hid[i]
            if sac_hid[i] then
                call SAC_Say(i, "h1")
            else
                call SAC_Say(i, "h0")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function SAC_Put takes string name, real apart, integer what, integer later returns nothing
    local real x
    local real y
    set sac_n = sac_n + 1
    set x = -2688.0 + 896.0 * ModuloInteger(sac_n, 7)
    set y = 1920.0 - 832.0 * (sac_n / 7)
    set sac_p[sac_n] = CreateUnit(Player(0), 'usap', x, y, 270.0)
    set sac_q[sac_n] = CreateUnit(Player(0), 'uaco', x + apart, y, 180.0)
    set sac_name[sac_n] = name
    set sac_what[sac_n] = what
    set sac_later[sac_n] = later
    set sac_log[sac_n] = ""
endfunction

function SAC_One takes unit u returns string
    if u == null or GetUnitTypeId(u) == 0 then
        return "gone"
    endif
    return UnitId2String(GetUnitTypeId(u)) + ":" + R2SW(GetUnitX(u), 1, 0) + "," + R2SW(GetUnitY(u), 1, 0) + ":o" + I2S(GetUnitCurrentOrder(u)) + ":h" + SAC_B(IsUnitHidden(u)) + ":" + R2SW(GetWidgetLife(u), 1, 0)
endfunction

function SAC_At takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > sac_n
        call Preload("PROBE at " + I2S(R2I(TimerGetElapsed(sac_clock) + 0.5)) + " " + sac_name[i] + " p=" + SAC_One(sac_p[i]) + " q=" + SAC_One(sac_q[i]))
        set i = i + 1
    endloop
    call Preload("PROBE at " + I2S(R2I(TimerGetElapsed(sac_clock) + 0.5)) + " food " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)) + " gold " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)))
endfunction

function SAC_Rows takes nothing returns nothing
    local integer i = 1
    call SAC_At()
    set sac_on = false
    loop
        exitwhen i > sac_n
        call Preload("PROBE " + sac_name[i] + " |" + sac_log[i])
        set i = i + 1
    endloop
    call SAC_End()
endfunction

function SAC_Order takes integer i, integer k returns nothing
    local boolean b = false
    call SAC_Say(i, "[")
    if k == 1 then
        set b = IssueTargetOrder(sac_p[i], "sacrifice", sac_q[i])
    elseif k == 2 then
        set b = IssueTargetOrder(sac_p[i], "requestsacrifice", sac_q[i])
    elseif k == 3 then
        set b = IssueTargetOrder(sac_q[i], "requestsacrifice", sac_p[i])
    elseif k == 4 then
        set b = IssueTargetOrder(sac_q[i], "smart", sac_p[i])
    elseif k == 5 then
        set b = IssueTargetOrder(sac_p[i], "sacrifice", sac_r[i])
    elseif k == 6 then
        set b = IssueImmediateOrder(sac_q[i], "stop")
    elseif k == 7 then
        set b = IssuePointOrder(sac_q[i], "move", GetUnitX(sac_q[i]), GetUnitY(sac_q[i]) - 300.0)
    elseif k == 8 then
        set b = IssueImmediateOrderById(sac_p[i], 851976)
    elseif k == 9 then
        call KillUnit(sac_p[i])
    elseif k == 10 then
        call KillUnit(sac_q[i])
    elseif k == 11 then
        call RemoveUnit(sac_q[i])
    elseif k == 12 then
        set b = IssueImmediateOrderById(sac_p[i], 'ushd')
    endif
    call SAC_Say(i, SAC_B(b) + "]")
endfunction

function SAC_Soon takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > sac_n
        if sac_later[i] > 100 then
            call SAC_Order(i, sac_later[i] - 100)
        endif
        set i = i + 1
    endloop
endfunction

function SAC_Late takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > sac_n
        if sac_later[i] > 0 and sac_later[i] < 100 then
            call SAC_Order(i, sac_later[i])
        endif
        set i = i + 1
    endloop
endfunction

function SAC_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(sac_clock, 100.0, false, null)
    set sac_on = true
    loop
        exitwhen i > sac_n
        call SAC_Order(i, sac_what[i])
        set i = i + 1
    endloop
    call SAC_At()
    call TimerStart(CreateTimer(), 0.02, true, function SAC_Look)
    call TimerStart(CreateTimer(), 0.4, false, function SAC_Soon)
    call TimerStart(CreateTimer(), 1.0, false, function SAC_At)
    call TimerStart(CreateTimer(), 5.0, false, function SAC_Late)
    call TimerStart(CreateTimer(), 6.0, false, function SAC_At)
    call TimerStart(CreateTimer(), 20.0, false, function SAC_Rows)
endfunction

function SAC_Second takes nothing returns nothing
    set sac_r[sac_n] = CreateUnit(Player(0), 'uaco', GetUnitX(sac_p[sac_n]) + 300.0, GetUnitY(sac_p[sac_n]) + 200.0, 180.0)
endfunction

function SAC_Run takes nothing returns nothing
    local region r = CreateRegion()
    set sac_clock = CreateTimer()
    call RegionAddRect(r, GetWorldBounds())
    call TriggerRegisterEnterRegion(CreateTrigger(), r, Condition(function SAC_U))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SAC_Hear(EVENT_PLAYER_UNIT_ISSUED_ORDER, function SAC_O)
    call SAC_Hear(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function SAC_T)
    call SAC_Hear(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function SAC_P)
    call SAC_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function SAC_H)
    call SAC_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function SAC_C)
    call SAC_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function SAC_E)
    call SAC_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function SAC_F)
    call SAC_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function SAC_N)
    call SAC_Hear(EVENT_PLAYER_UNIT_DEATH, function SAC_D)
    call SAC_Hear(EVENT_PLAYER_UNIT_TRAIN_START, function SAC_Begun)
    call SAC_Hear(EVENT_PLAYER_UNIT_TRAIN_FINISH, function SAC_Done)
    call SAC_Hear(EVENT_PLAYER_UNIT_TRAIN_CANCEL, function SAC_Cancelled)
    call SAC_Put("far", 400.0, 1, 0)
    call SAC_Put("near", 170.0, 1, 0)
    call SAC_Put("pit requests", 400.0, 2, 0)
    call SAC_Put("acolyte requests", 400.0, 3, 0)
    call SAC_Put("acolyte smart", 400.0, 4, 0)
    call SAC_Put("stopped", 400.0, 1, 106)
    call SAC_Put("sent away", 400.0, 1, 107)
    call SAC_Put("second asked", 400.0, 1, 105)
    call SAC_Second()
    call SAC_Put("second later", 400.0, 1, 5)
    call SAC_Second()
    call SAC_Put("cancelled", 400.0, 1, 8)
    call SAC_Put("pit killed", 400.0, 1, 9)
    call SAC_Put("acolyte killed", 400.0, 1, 10)
    call SAC_Put("acolyte removed", 400.0, 1, 11)
    call SAC_Put("pit killed first", 400.0, 1, 109)
    call SAC_Put("trains a shade", 400.0, 12, 0)
    call TimerStart(CreateTimer(), 2.0, false, function SAC_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SAC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SAC_Run)
endfunction
