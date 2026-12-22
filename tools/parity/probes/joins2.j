// PROBE (#3079, #3273, #3326, #3101, #3078): what a script's order does that makes one unit of two or two of one, when a
// builder's order ends and what a builder that goes leaves behind, and a right click on an item by a unit without a bag.
// Every case has a place of its own on the flat map (docs/retail-measurement.md#a-probe-map), its order is given at 0 s.
// Rows: the case, then in order of the events the seconds since the orders, the unit (p the first of the case, q the second,
// n another) and what it told: o ID, t ID>UNIT or jnt_ ID for an issued order, H C E F N for a spell's channel, cast, effect,
// finish and end, S for a summon, d for a death, u for a unit that enters the map's region (its filter), b c B a
// construction begun, cancelled or finished, "now ID" the unit's order when it changed (looked at every 0.02 s), h1 h0
// hidden or not, [ and ] around the script's own call with its answer and the purse after it. "at" rows: each case's units
// at 0, 1, 3 and 12 s.
// Run: tools/oww.py parity joins2 --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     timer jnt_clock = null
//     unit array jnt_p
//     unit array jnt_q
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
    call PreloadGenEnd("joins2.txt")
endfunction

function JNT_Case takes unit u returns integer
    local integer i = 1
    local integer best = 0
    local real least = 420.0
    local real d
    loop
        exitwhen i > jnt_n
        if u == jnt_p[i] or u == jnt_q[i] then
            return i
        endif
        set i = i + 1
    endloop
    set i = 1
    loop
        exitwhen i > jnt_n
        set d = SquareRoot(Pow(GetUnitX(u) - (-2700.0 + 900.0 * ModuloInteger(i, 7)), 2.0) + Pow(GetUnitY(u) - (1900.0 - 800.0 * (i / 7)), 2.0))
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
    set x = -2700.0 + 900.0 * ModuloInteger(jnt_n, 7)
    set y = 1900.0 - 800.0 * (jnt_n / 7)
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
        call Preload("PROBE at " + I2S(R2I(TimerGetElapsed(jnt_clock) + 0.5)) + " " + jnt_name[i] + " p=" + JNT_One(jnt_p[i]) + " q=" + JNT_One(jnt_q[i]))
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

function JNT_Purse takes nothing returns string
    return I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER))
endfunction

function JNT_Order takes integer i returns nothing
    local integer k = jnt_what[i]
    local real x = GetUnitX(jnt_p[i])
    local real y = GetUnitY(jnt_p[i])
    local boolean b = false
    call JNT_Say(i, "[")
    if k == 1 then
        set b = IssueTargetOrder(jnt_p[i], "coupletarget", jnt_q[i])
    elseif k == 2 then
        set b = IssueTargetOrder(jnt_q[i], "coupletarget", jnt_p[i])
    elseif k == 3 then
        set b = IssueImmediateOrder(jnt_p[i], "coupleinstant")
    elseif k == 4 then
        set b = IssueImmediateOrder(jnt_q[i], "coupleinstant")
    elseif k == 5 then
        set b = IssueImmediateOrder(jnt_p[i], "decouple")
    elseif k == 6 then
        set b = IssueTargetOrder(jnt_p[i], "smart", jnt_q[i])
    elseif k == 7 then
        set b = IssueTargetOrder(jnt_q[i], "smart", jnt_p[i])
    elseif k == 8 then
        set b = IssueImmediateOrder(jnt_p[i], "spiritwolf")
    elseif k == 9 then
        set jnt_thing = CreateItem('rat6', x + 300.0, y)
        set b = IssueTargetOrder(jnt_p[i], "smart", jnt_thing)
    elseif k == 10 then
        set b = IssueBuildOrderById(jnt_p[i], 'uzig', x + 256.0, y)
    elseif k == 11 then
        set b = IssueBuildOrderById(jnt_p[i], 'hhou', x + 256.0, y)
    elseif k == 12 then
        set b = IssueBuildOrderById(jnt_p[i], 'otrb', x + 256.0, y)
    elseif k == 13 then
        set b = IssueBuildOrderById(jnt_p[i], 'emow', x + 256.0, y)
    elseif k == 14 then
        set b = IssueBuildOrderById(jnt_p[i], 'nntg', x + 256.0, y)
    endif
    call JNT_Say(i, JNT_B(b) + "]")
endfunction

function JNT_Cut takes integer i, boolean kill returns nothing
    call JNT_Say(i, "[" + JNT_Purse())
    if kill then
        call KillUnit(jnt_p[i])
    else
        call RemoveUnit(jnt_p[i])
    endif
    call JNT_Say(i, JNT_Purse() + "]")
endfunction

function JNT_Cut1 takes nothing returns nothing
    call JNT_Cut(14, false)
endfunction
function JNT_Cut2 takes nothing returns nothing
    call JNT_Cut(15, true)
endfunction
function JNT_Cut3 takes nothing returns nothing
    call JNT_Cut(16, false)
endfunction
function JNT_Cut4 takes nothing returns nothing
    call JNT_Cut(17, true)
endfunction
function JNT_Cut5 takes nothing returns nothing
    call JNT_Cut(18, true)
endfunction
function JNT_Cut6 takes nothing returns nothing
    call JNT_Cut(19, false)
endfunction

function JNT_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(jnt_clock, 100.0, false, null)
    set jnt_on = true
    loop
        exitwhen i > jnt_n
        call JNT_Order(i)
        set i = i + 1
    endloop
    call JNT_At()
    call TimerStart(CreateTimer(), 0.02, true, function JNT_Look)
    call TimerStart(CreateTimer(), 1.0, false, function JNT_At)
    call TimerStart(CreateTimer(), 3.0, false, function JNT_At)
    call TimerStart(CreateTimer(), 4.0, false, function JNT_Cut1)
    call TimerStart(CreateTimer(), 4.5, false, function JNT_Cut2)
    call TimerStart(CreateTimer(), 5.0, false, function JNT_Cut3)
    call TimerStart(CreateTimer(), 5.5, false, function JNT_Cut4)
    call TimerStart(CreateTimer(), 6.0, false, function JNT_Cut5)
    call TimerStart(CreateTimer(), 6.5, false, function JNT_Cut6)
    call TimerStart(CreateTimer(), 12.0, false, function JNT_Rows)
endfunction

function JNT_Run takes nothing returns nothing
    local region r = CreateRegion()
    set jnt_clock = CreateTimer()
    call RegionAddRect(r, GetWorldBounds())
    call TriggerRegisterEnterRegion(CreateTrigger(), r, Condition(function JNT_U))
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 100)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetPlayerTechResearched(Player(0), 'Reht', 1)
    call JNT_Hear(EVENT_PLAYER_UNIT_ISSUED_ORDER, function JNT_O)
    call JNT_Hear(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function JNT_T)
    call JNT_Hear(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function JNT_P)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function JNT_H)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function JNT_C)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function JNT_E)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function JNT_F)
    call JNT_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function JNT_N)
    call JNT_Hear(EVENT_PLAYER_UNIT_SUMMON, function JNT_S)
    call JNT_Hear(EVENT_PLAYER_UNIT_DEATH, function JNT_D)
    call JNT_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_START, function JNT_Begun)
    call JNT_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, function JNT_Cancelled)
    call JNT_Hear(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function JNT_Finished)
    call JNT_Put("archer couples", 'earc', 'ehip', 300.0, 1)
    call JNT_Put("hippogryph couples", 'earc', 'ehip', 300.0, 2)
    call JNT_Put("archer at once", 'earc', 'ehip', 300.0, 3)
    call JNT_Put("hippogryph at once", 'earc', 'ehip', 300.0, 4)
    call JNT_Put("rider parts", 'ehpr', 0, 0.0, 5)
    call JNT_Put("archer smart", 'earc', 'ehip', 300.0, 6)
    call JNT_Put("hippogryph smart", 'earc', 'ehip', 300.0, 7)
    call JNT_Put("spirit wolves", 'Ofar', 0, 0.0, 8)
    call SelectHeroSkill(jnt_p[8], 'AOsf')
    call JNT_Put("footman item", 'hfoo', 0, 0.0, 9)
    call JNT_Put("peasant item", 'hpea', 0, 0.0, 9)
    call JNT_Put("acolyte builds", 'uaco', 0, 0.0, 10)
    call JNT_Put("peasant builds", 'hpea', 0, 0.0, 11)
    call JNT_Put("peon builds", 'opeo', 0, 0.0, 12)
    call JNT_Put("peon removed", 'opeo', 0, 0.0, 12)
    call JNT_Put("peon killed", 'opeo', 0, 0.0, 12)
    call JNT_Put("wisp removed", 'ewsp', 0, 0.0, 13)
    call JNT_Put("wisp killed", 'ewsp', 0, 0.0, 13)
    call JNT_Put("slave killed", 'nmpe', 0, 0.0, 14)
    call JNT_Put("peasant removed", 'hpea', 0, 0.0, 11)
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
