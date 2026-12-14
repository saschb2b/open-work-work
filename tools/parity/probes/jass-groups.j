//===========================================================================
// PROBE (JASS discovery): group enumeration. A fixed cast of units (tagged with SetUnitUserData 1..N): footmen of
// two players in a row, a corpse, a hidden unit, a locust unit, a hero, a building, peasants, an invulnerable unit, and
// four footmen at distances 499 / 500 / 501 / 531 from a second centre. Each enumeration native is run with a null
// filter and with a filter, and the group printed three ways: the FirstOfGroup order, the ForGroup order, and the count.
// Also: counted variants, GroupAddUnit twice, GroupRemoveUnit of a non-member, removing a unit from the world while it is
// in a group, IsUnitInGroup, GetFilterUnit / GetEnumUnit outside their callbacks, rect edges and a swapped rect.
// Rows: "enum <name> n=<count> first=<ids in FirstOfGroup order> for=<ids in ForGroup order>".
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-groups.j build/jass/jass-groups
//
// globals
//     unit array probe_u
//     string probe_for = ""
//     integer probe_forn = 0
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_Id takes unit u returns string
    if u == null then
        return "null"
    endif
    return I2S(GetUnitUserData(u))
endfunction

function Probe_ForCb takes nothing returns nothing
    set probe_for = probe_for + Probe_Id(GetEnumUnit()) + ","
    set probe_forn = probe_forn + 1
endfunction

function Probe_FilterAll takes nothing returns boolean
    return true
endfunction

function Probe_FilterNone takes nothing returns boolean
    return false
endfunction

function Probe_FilterP0 takes nothing returns boolean
    return GetOwningPlayer(GetFilterUnit()) == Player(0)
endfunction

function Probe_FilterAlive takes nothing returns boolean
    return GetUnitState(GetFilterUnit(), UNIT_STATE_LIFE) > 0.405
endfunction

function Probe_FilterFoot takes nothing returns boolean
    return GetUnitTypeId(GetFilterUnit()) == 'hfoo'
endfunction

function Probe_FilterSecond takes nothing returns boolean
    return GetUnitUserData(GetFilterUnit()) == 2
endfunction

// Print the group: FirstOfGroup drain on a copy, then ForGroup on the original.
function Probe_Show takes string name, group g returns nothing
    local group c = CreateGroup()
    local unit f
    local string first = ""
    local integer n = 0
    call GroupAddGroup(g, c)
    loop
        set f = FirstOfGroup(c)
        exitwhen f == null
        set first = first + Probe_Id(f) + ","
        set n = n + 1
        call GroupRemoveUnit(c, f)
    endloop
    set probe_for = ""
    set probe_forn = 0
    call ForGroup(g, function Probe_ForCb)
    call Probe_P("enum " + name + " n=" + I2S(n) + " first=" + first + " for=" + probe_for + " forn=" + I2S(probe_forn))
    call DestroyGroup(c)
endfunction

function Probe_Make takes integer id, player p, integer typ, real x, real y returns unit
    local unit u = CreateUnit(p, typ, x, y, 270.0)
    call SetUnitUserData(u, id)
    set probe_u[id] = u
    return u
endfunction

function Probe_Setup takes nothing returns nothing
    local unit u
    call Probe_Make(1, Player(0), 'hfoo', 0.0, -3000.0)
    call Probe_Make(2, Player(0), 'hfoo', 100.0, -3000.0)
    call Probe_Make(3, Player(0), 'hfoo', 200.0, -3000.0)
    call Probe_Make(4, Player(0), 'hfoo', 300.0, -3000.0)
    call Probe_Make(5, Player(0), 'hfoo', 400.0, -3000.0)
    call Probe_Make(6, Player(0), 'hfoo', 450.0, -3150.0)
    call Probe_Make(7, Player(1), 'hfoo', 50.0, -2850.0)
    call Probe_Make(8, Player(1), 'hfoo', 150.0, -2850.0)
    call Probe_Make(9, Player(1), 'hfoo', 250.0, -2850.0)
    set u = Probe_Make(10, Player(0), 'hfoo', 100.0, -3150.0)
    call KillUnit(u)
    set u = Probe_Make(11, Player(0), 'hfoo', 150.0, -3150.0)
    call ShowUnit(u, false)
    set u = Probe_Make(12, Player(0), 'hfoo', 200.0, -3150.0)
    call UnitAddAbility(u, 'Aloc')
    call Probe_Make(13, Player(0), 'Hpal', 250.0, -3150.0)
    call Probe_Make(14, Player(0), 'hhou', 700.0, -3000.0)
    call Probe_Make(15, Player(0), 'hpea', 300.0, -3150.0)
    call Probe_Make(16, Player(1), 'hpea', 350.0, -3150.0)
    set u = Probe_Make(17, Player(0), 'hfoo', 400.0, -3150.0)
    call SetUnitInvulnerable(u, true)
    // distances 499 / 500 / 501 / 531 from (3000, -3000)
    call Probe_Make(18, Player(0), 'hfoo', 3499.0, -3000.0)
    call Probe_Make(19, Player(0), 'hfoo', 3000.0, -2500.0)
    call Probe_Make(20, Player(0), 'hfoo', 2499.0, -3000.0)
    call Probe_Make(21, Player(0), 'hfoo', 3000.0, -3531.0)
endfunction

function Probe_Enums takes nothing returns nothing
    local group g = CreateGroup()
    local rect r
    local integer i = 1
    local string ids = ""
    call Probe_P("enums begin")
    loop
        exitwhen i > 21
        set ids = ids + I2S(i) + ":" + I2S(GetHandleId(probe_u[i]) - GetHandleId(probe_u[1])) + ","
        set i = i + 1
    endloop
    call Probe_P("handle ids relative to unit 1: " + ids)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, null)
    call Probe_Show("range null r600", g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, Filter(function Probe_FilterAll))
    call Probe_Show("range all r600 (group not cleared)", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, Filter(function Probe_FilterAll))
    call Probe_Show("range all r600", g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, Filter(function Probe_FilterNone))
    call Probe_Show("range none r600 (group not cleared)", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, Filter(function Probe_FilterP0))
    call Probe_Show("range p0 r600", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, Filter(function Probe_FilterAlive))
    call Probe_Show("range alive r600", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, And(Filter(function Probe_FilterP0), Filter(function Probe_FilterFoot)))
    call Probe_Show("range And(p0,foot) r600", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, Or(Filter(function Probe_FilterSecond), Filter(function Probe_FilterFoot)))
    call Probe_Show("range Or(second,foot) r600", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 600.0, Not(Filter(function Probe_FilterFoot)))
    call Probe_Show("range Not(foot) r600", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, 0.0, null)
    call Probe_Show("range r0 at footman 3", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 200.0, -3000.0, -5.0, null)
    call Probe_Show("range r-5", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 3000.0, -3000.0, 500.0, null)
    call Probe_Show("range centre2 r500 (499,500,501,531)", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 3000.0, -3000.0, 530.0, null)
    call Probe_Show("range centre2 r530", g)
    call GroupClear(g)
    call GroupEnumUnitsInRange(g, 3000.0, -3000.0, 532.0, null)
    call Probe_Show("range centre2 r532", g)
    call GroupClear(g)
    call GroupEnumUnitsInRangeCounted(g, 200.0, -3000.0, 600.0, null, 3)
    call Probe_Show("range counted 3", g)
    call GroupClear(g)
    call GroupEnumUnitsInRangeCounted(g, 200.0, -3000.0, 600.0, null, 0)
    call Probe_Show("range counted 0", g)
    call GroupClear(g)
    call GroupEnumUnitsInRangeCounted(g, 200.0, -3000.0, 600.0, null, -1)
    call Probe_Show("range counted -1", g)
    call GroupClear(g)
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    call Probe_Show("player0 null", g)
    call GroupClear(g)
    call GroupEnumUnitsOfPlayer(g, Player(1), Filter(function Probe_FilterAll))
    call Probe_Show("player1 all", g)
    call GroupClear(g)
    call GroupEnumUnitsOfPlayer(g, Player(5), null)
    call Probe_Show("player5 null", g)
    call GroupClear(g)
    call GroupEnumUnitsOfType(g, "footman", null)
    call Probe_Show("type footman", g)
    call GroupClear(g)
    call GroupEnumUnitsOfType(g, "Footman", null)
    call Probe_Show("type Footman (case)", g)
    call GroupClear(g)
    call GroupEnumUnitsOfType(g, "hfoo", null)
    call Probe_Show("type hfoo (rawcode string)", g)
    call GroupClear(g)
    call GroupEnumUnitsOfType(g, "nosuchtype", null)
    call Probe_Show("type nosuchtype", g)
    call GroupClear(g)
    call GroupEnumUnitsOfTypeCounted(g, "footman", null, 4)
    call Probe_Show("type footman counted 4", g)
    call GroupClear(g)
    call GroupEnumUnitsOfPlayer(g, Player(0), Filter(function Probe_FilterFoot))
    call Probe_Show("player0 foot", g)
    call GroupClear(g)
    set r = Rect(0.0, -3200.0, 300.0, -2900.0)
    call GroupEnumUnitsInRect(g, r, null)
    call Probe_Show("rect 0,-3200..300,-2900", g)
    call GroupClear(g)
    set r = Rect(300.0, -2900.0, 0.0, -3200.0)
    call GroupEnumUnitsInRect(g, r, null)
    call Probe_Show("rect swapped", g)
    call GroupClear(g)
    set r = Rect(100.0, -3000.0, 300.0, -3000.0)
    call GroupEnumUnitsInRect(g, r, null)
    call Probe_Show("rect flat y=-3000 x100..300", g)
    call GroupClear(g)
    set r = Rect(100.5, -3100.0, 299.5, -2900.0)
    call GroupEnumUnitsInRect(g, r, null)
    call Probe_Show("rect 100.5..299.5 (unit 2 and 4 at 100/300 just outside)", g)
    call GroupClear(g)
    set r = Rect(50.0, -3000.0, 250.0, -2800.0)
    call GroupEnumUnitsInRect(g, r, null)
    call Probe_Show("rect 50..250 corners on units 7,9 (50,-2850) (250,-2850)", g)
    call GroupClear(g)
    call GroupEnumUnitsInRectCounted(g, r, null, 2)
    call Probe_Show("rect counted 2", g)
    call GroupClear(g)
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call Probe_Show("world bounds", g)
    call GroupClear(g)
    call GroupEnumUnitsSelected(g, Player(0), null)
    call Probe_Show("selected p0", g)
    call Probe_P("enums end")
endfunction

function Probe_Members takes nothing returns nothing
    local group g = CreateGroup()
    local group h = CreateGroup()
    local unit u
    call Probe_P("members begin")
    call GroupAddUnit(g, probe_u[1])
    call GroupAddUnit(g, probe_u[2])
    call GroupAddUnit(g, probe_u[1])
    call Probe_Show("add 1,2,1", g)
    call GroupRemoveUnit(g, probe_u[5])
    call Probe_Show("remove non-member 5", g)
    call GroupRemoveUnit(g, probe_u[1])
    call Probe_Show("remove 1", g)
    call GroupAddUnit(g, probe_u[3])
    call GroupAddUnit(g, probe_u[4])
    call GroupAddUnit(g, probe_u[1])
    call Probe_Show("add 3,4,1 (order after removal)", g)
    call Probe_P("in group 2=" + Probe_B(IsUnitInGroup(probe_u[2], g)) + " 9=" + Probe_B(IsUnitInGroup(probe_u[9], g)) + " null=" + Probe_B(IsUnitInGroup(null, g)))
    call GroupAddGroup(g, h)
    call GroupAddUnit(h, probe_u[9])
    call Probe_Show("h = g + 9", h)
    call GroupRemoveGroup(g, h)
    call Probe_Show("h minus g", h)
    call GroupClear(g)
    call Probe_Show("cleared g", g)
    call Probe_P("first of empty=" + Probe_Id(FirstOfGroup(g)))
    call GroupAddUnit(g, null)
    call Probe_Show("add null", g)
    call GroupAddUnit(g, probe_u[3])
    call GroupAddUnit(g, probe_u[4])
    call RemoveUnit(probe_u[3])
    call Probe_Show("removed unit 3 from world", g)
    call KillUnit(probe_u[4])
    call Probe_Show("killed unit 4 stays", g)
    call Probe_P("filter unit outside=" + Probe_Id(GetFilterUnit()) + " enum unit outside=" + Probe_Id(GetEnumUnit()))
    call Probe_P("members end")
endfunction

function Probe_F1 takes nothing returns nothing
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-groups-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_End takes nothing returns nothing
    call Probe_P("done S end")
    call PreloadGenEnd("jass-groups.txt")
endfunction

function Probe_Run takes nothing returns nothing
    call Probe_Setup()
    call ExecuteFunc("Probe_Enums")
    call Probe_F1()
    call ExecuteFunc("Probe_Members")
    call TimerStart(CreateTimer(), 0.5, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction
