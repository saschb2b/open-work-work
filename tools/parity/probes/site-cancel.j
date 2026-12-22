// PROBE (#3326): in which order a building's cancel, its death and its builder's come, whoever ends the building: the
// "cancel" order on the site, KillUnit and RemoveUnit on the site or on the builder, for a builder that stays outside, one
// inside and one an Ancient uses up. Every case has a place of its own on the flat map (docs/retail-measurement.md#a-probe-map),
// its order is given at 0 s and its end at 4 s and later, half a second apart.
// Rows: the case, then in order of the events the seconds since the orders, the unit (p the builder, q the site) and what it
// told: o ID, t ID>UNIT or stc_ ID for an issued order, H C E F N for a spell's channel, cast, effect, finish and end, d for a
// death, u for a unit that enters the map's region (its filter), b c B a construction begun, cancelled or finished, "now ID"
// the builder's order when it changed (looked at every 0.02 s), h1 h0 hidden or not, [ and ] around the script's own call
// with the purse before and after it. "at" rows: each case's units at 0, 1, 3 and 12 s.
// Run: tools/oww.py parity site-cancel --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     timer stc_clock = null
//     unit array stc_p
//     unit array stc_q
//     item stc_thing = null
//     string array stc_name
//     string array stc_log
//     integer array stc_what
//     integer array stc_how
//     integer stc_cuts = 0
//     integer array stc_order
//     boolean array stc_hid
//     integer stc_n = 0
//     boolean stc_on = false
// endglobals

function STC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function STC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function STC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("site-cancel.txt")
endfunction

function STC_Case takes unit u returns integer
    local integer i = 1
    local integer best = 0
    local real least = 420.0
    local real d
    loop
        exitwhen i > stc_n
        if u == stc_p[i] or u == stc_q[i] then
            return i
        endif
        set i = i + 1
    endloop
    set i = 1
    loop
        exitwhen i > stc_n
        set d = SquareRoot(Pow(GetUnitX(u) - (-2700.0 + 900.0 * ModuloInteger(i, 7)), 2.0) + Pow(GetUnitY(u) - (1900.0 - 800.0 * (i / 7)), 2.0))
        if d < least then
            set least = d
            set best = i
        endif
        set i = i + 1
    endloop
    return best
endfunction

function STC_Who takes unit u returns string
    local integer i = STC_Case(u)
    if u == null then
        return "null"
    elseif u == stc_p[i] then
        return "p"
    elseif u == stc_q[i] then
        return "q"
    endif
    return "n" + UnitId2String(GetUnitTypeId(u))
endfunction

function STC_Say takes integer i, string what returns nothing
    if stc_on then
        set stc_log[i] = stc_log[i] + " " + R2SW(TimerGetElapsed(stc_clock), 1, 2) + what
    endif
endfunction

function STC_Log takes unit u, string what returns nothing
    call STC_Say(STC_Case(u), STC_Who(u) + ":" + what)
endfunction

function STC_O takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "o" + I2S(GetIssuedOrderId()))
endfunction
function STC_T takes nothing returns nothing
    if GetOrderTargetItem() != null then
        call STC_Log(GetTriggerUnit(), "t" + I2S(GetIssuedOrderId()) + ">item now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    else
        call STC_Log(GetTriggerUnit(), "t" + I2S(GetIssuedOrderId()) + ">" + STC_Who(GetOrderTargetUnit()))
    endif
endfunction
function STC_P takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "stc_" + I2S(GetIssuedOrderId()))
endfunction
function STC_H takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "H" + STC_Who(GetSpellTargetUnit()))
endfunction
function STC_C takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "C" + STC_Who(GetSpellTargetUnit()))
endfunction
function STC_E takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "E" + STC_Who(GetSpellTargetUnit()))
endfunction
function STC_F takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "F")
endfunction
function STC_N takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "N")
endfunction
function STC_S takes nothing returns nothing
    call STC_Log(GetSummonedUnit(), "S")
endfunction
function STC_D takes nothing returns nothing
    call STC_Log(GetTriggerUnit(), "d" + STC_Who(GetKillingUnit()))
endfunction
function STC_U takes nothing returns boolean
    call STC_Log(GetFilterUnit(), "u")
    return false
endfunction
function STC_Begun takes nothing returns nothing
    local integer i = STC_Case(GetConstructingStructure())
    if stc_q[i] == null then
        set stc_q[i] = GetConstructingStructure()
    endif
    call STC_Say(i, "b now " + I2S(GetUnitCurrentOrder(stc_p[i])))
endfunction
function STC_Cancelled takes nothing returns nothing
    call STC_Log(GetCancelledStructure(), "c")
endfunction
function STC_Finished takes nothing returns nothing
    call STC_Log(GetConstructedStructure(), "B")
endfunction

function STC_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), what, null)
    call TriggerAddAction(t, run)
endfunction

function STC_Look takes nothing returns nothing
    local integer i = 1
    local integer k
    loop
        exitwhen i > stc_n
        set k = GetUnitCurrentOrder(stc_p[i])
        if k != stc_order[i] then
            set stc_order[i] = k
            call STC_Say(i, "now " + I2S(k))
        endif
        if IsUnitHidden(stc_p[i]) != stc_hid[i] then
            set stc_hid[i] = not stc_hid[i]
            if stc_hid[i] then
                call STC_Say(i, "h1")
            else
                call STC_Say(i, "h0")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function STC_Put takes string name, integer a, integer b, real apart, integer what, integer how returns nothing
    local real x
    local real y
    set stc_n = stc_n + 1
    set x = -2700.0 + 900.0 * ModuloInteger(stc_n, 7)
    set y = 1900.0 - 800.0 * (stc_n / 7)
    set stc_p[stc_n] = CreateUnit(Player(0), a, x, y, 0.0)
    if b != 0 then
        set stc_q[stc_n] = CreateUnit(Player(0), b, x + apart, y, 180.0)
    endif
    if a == 'uaco' then
        call SetBlight(Player(0), x + 200.0, y, 500.0, true)
    endif
    set stc_name[stc_n] = name
    set stc_what[stc_n] = what
    set stc_how[stc_n] = how
    set stc_log[stc_n] = ""
endfunction

function STC_One takes unit u returns string
    if u == null or GetUnitTypeId(u) == 0 then
        return "gone"
    endif
    return UnitId2String(GetUnitTypeId(u)) + ":" + R2SW(GetUnitX(u), 1, 0) + "," + R2SW(GetUnitY(u), 1, 0) + ":o" + I2S(GetUnitCurrentOrder(u)) + ":h" + STC_B(IsUnitHidden(u)) + ":" + R2SW(GetWidgetLife(u), 1, 0)
endfunction

function STC_At takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > stc_n
        call Preload("PROBE at " + I2S(R2I(TimerGetElapsed(stc_clock) + 0.5)) + " " + stc_name[i] + " p=" + STC_One(stc_p[i]) + " q=" + STC_One(stc_q[i]))
        set i = i + 1
    endloop
endfunction

function STC_Rows takes nothing returns nothing
    local integer i = 1
    call STC_At()
    set stc_on = false
    loop
        exitwhen i > stc_n
        call Preload("PROBE " + stc_name[i] + " |" + stc_log[i])
        set i = i + 1
    endloop
    call STC_End()
endfunction

function STC_Purse takes nothing returns string
    return I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER))
endfunction

function STC_Order takes integer i returns nothing
    local integer k = stc_what[i]
    local real x = GetUnitX(stc_p[i])
    local real y = GetUnitY(stc_p[i])
    local boolean b = false
    call STC_Say(i, "[")
    if k == 1 then
        set b = IssueTargetOrder(stc_p[i], "coupletarget", stc_q[i])
    elseif k == 2 then
        set b = IssueTargetOrder(stc_q[i], "coupletarget", stc_p[i])
    elseif k == 3 then
        set b = IssueImmediateOrder(stc_p[i], "coupleinstant")
    elseif k == 4 then
        set b = IssueImmediateOrder(stc_q[i], "coupleinstant")
    elseif k == 5 then
        set b = IssueImmediateOrder(stc_p[i], "decouple")
    elseif k == 6 then
        set b = IssueTargetOrder(stc_p[i], "smart", stc_q[i])
    elseif k == 7 then
        set b = IssueTargetOrder(stc_q[i], "smart", stc_p[i])
    elseif k == 8 then
        set b = IssueImmediateOrder(stc_p[i], "spiritwolf")
    elseif k == 9 then
        set stc_thing = CreateItem('rat6', x + 300.0, y)
        set b = IssueTargetOrder(stc_p[i], "smart", stc_thing)
    elseif k == 10 then
        set b = IssueBuildOrderById(stc_p[i], 'uzig', x + 256.0, y)
    elseif k == 11 then
        set b = IssueBuildOrderById(stc_p[i], 'hhou', x + 256.0, y)
    elseif k == 12 then
        set b = IssueBuildOrderById(stc_p[i], 'otrb', x + 256.0, y)
    elseif k == 13 then
        set b = IssueBuildOrderById(stc_p[i], 'emow', x + 256.0, y)
    elseif k == 14 then
        set b = IssueBuildOrderById(stc_p[i], 'nntg', x + 256.0, y)
    elseif k == 15 then
        set b = IssueBuildOrderById(stc_p[i], 'etol', x + 256.0, y)
    endif
    call STC_Say(i, STC_B(b) + "]")
endfunction

function STC_Cut takes nothing returns nothing
    local integer i
    local integer k
    set stc_cuts = stc_cuts + 1
    set i = stc_cuts
    if i > stc_n then
        return
    endif
    set k = stc_how[i]
    call STC_Say(i, "[" + STC_Purse())
    if k == 1 then
        call IssueImmediateOrderById(stc_q[i], 851976)
    elseif k == 2 then
        call KillUnit(stc_q[i])
    elseif k == 3 then
        call RemoveUnit(stc_q[i])
    elseif k == 4 then
        call KillUnit(stc_p[i])
    elseif k == 5 then
        call RemoveUnit(stc_p[i])
    endif
    call STC_Say(i, STC_Purse() + "]")
endfunction

function STC_CutAll takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.5, true, function STC_Cut)
endfunction

function STC_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(stc_clock, 100.0, false, null)
    set stc_on = true
    loop
        exitwhen i > stc_n
        call STC_Order(i)
        set i = i + 1
    endloop
    call STC_At()
    call TimerStart(CreateTimer(), 0.02, true, function STC_Look)
    call TimerStart(CreateTimer(), 1.0, false, function STC_At)
    call TimerStart(CreateTimer(), 3.0, false, function STC_At)
    call TimerStart(CreateTimer(), 3.5, false, function STC_CutAll)
    call TimerStart(CreateTimer(), 16.0, false, function STC_Rows)
endfunction

function STC_Run takes nothing returns nothing
    local region r = CreateRegion()
    set stc_clock = CreateTimer()
    call RegionAddRect(r, GetWorldBounds())
    call TriggerRegisterEnterRegion(CreateTrigger(), r, Condition(function STC_U))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call STC_Hear(EVENT_PLAYER_UNIT_ISSUED_ORDER, function STC_O)
    call STC_Hear(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function STC_T)
    call STC_Hear(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function STC_P)
    call STC_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function STC_H)
    call STC_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function STC_C)
    call STC_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function STC_E)
    call STC_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function STC_F)
    call STC_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function STC_N)
    call STC_Hear(EVENT_PLAYER_UNIT_SUMMON, function STC_S)
    call STC_Hear(EVENT_PLAYER_UNIT_DEATH, function STC_D)
    call STC_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_START, function STC_Begun)
    call STC_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, function STC_Cancelled)
    call STC_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function STC_Finished)
    call STC_Put("farm cancelled", 'hpea', 0, 0.0, 11, 1)
    call STC_Put("burrow cancelled", 'opeo', 0, 0.0, 12, 1)
    call STC_Put("ziggurat cancelled", 'uaco', 0, 0.0, 10, 1)
    call STC_Put("moon well cancelled", 'ewsp', 0, 0.0, 13, 1)
    call STC_Put("guardian cancelled", 'nmpe', 0, 0.0, 14, 1)
    call STC_Put("ancient cancelled", 'ewsp', 0, 0.0, 15, 1)
    call STC_Put("farm killed", 'hpea', 0, 0.0, 11, 2)
    call STC_Put("burrow killed", 'opeo', 0, 0.0, 12, 2)
    call STC_Put("ancient killed", 'ewsp', 0, 0.0, 15, 2)
    call STC_Put("farm removed", 'hpea', 0, 0.0, 11, 3)
    call STC_Put("burrow removed", 'opeo', 0, 0.0, 12, 3)
    call STC_Put("ancient removed", 'ewsp', 0, 0.0, 15, 3)
    call STC_Put("ancient, wisp killed", 'ewsp', 0, 0.0, 15, 4)
    call STC_Put("ancient, wisp removed", 'ewsp', 0, 0.0, 15, 5)
    call STC_Put("farm, peasant killed", 'hpea', 0, 0.0, 11, 4)
    call STC_Put("ziggurat, acolyte killed", 'uaco', 0, 0.0, 10, 4)
    call TimerStart(CreateTimer(), 2.0, false, function STC_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function STC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function STC_Run)
endfunction
