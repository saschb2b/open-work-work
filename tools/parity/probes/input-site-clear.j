// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3210): own units standing where a building is
// ordered, or an Ancient is told to root. 1.29.2 gives them a move order as the order is taken.
// Rows: "site i what ret" for the order, "mv i n x y" for a move order the n-th unit of site i gets, its point relative
// to the site, "end i n x y" where that unit stands 8 s later. Sites 0 to 11 are Farms, 12 to 14 Town Halls, 15 to 17
// Ancient Protectors that root.
// globals
//     unit array sc_unit
//     unit array sc_boss
//     real array sc_x
//     real array sc_y
//     integer sc_site = 0
// endglobals

function SC_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function SC_Ev takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 35
        if sc_unit[i] == GetTriggerUnit() then
            call IP_Row("mv " + I2S(i / 2) + " " + I2S(ModuloInteger(i, 2)) + " " + R2SW(GetOrderPointX() - sc_x[i / 2], 1, 1) + " " + R2SW(GetOrderPointY() - sc_y[i / 2], 1, 1) + " order=" + I2S(GetIssuedOrderId()))
        endif
        set i = i + 1
    endloop
endfunction

function SC_Foot takes integer i, integer n, real dx, real dy returns nothing
    set sc_unit[2 * i + n] = CreateUnit(Player(0), 'hfoo', sc_x[i] + dx, sc_y[i] + dy, 270.0)
    call SetUnitX(sc_unit[2 * i + n], sc_x[i] + dx)
    call SetUnitY(sc_unit[2 * i + n], sc_y[i] + dy)
    call SetUnitAcquireRange(sc_unit[2 * i + n], 0.0)
endfunction

// The next site with one Footman at an offset from its centre.
function SC_Site takes integer boss, real dx, real dy returns nothing
    set sc_x[sc_site] = -2560.0 + 1024.0 * I2R(ModuloInteger(sc_site, 6))
    set sc_y[sc_site] = 1536.0 - 1280.0 * I2R(sc_site / 6)
    if boss == 'etrp' then
        // a Protector stands on an even grid of 32
        set sc_x[sc_site] = sc_x[sc_site] + 32.0
        set sc_y[sc_site] = sc_y[sc_site] + 32.0
    endif
    set sc_boss[sc_site] = CreateUnit(Player(0), boss, sc_x[sc_site] + 448.0, sc_y[sc_site] - 448.0, 270.0)
    call SC_Foot(sc_site, 0, dx, dy)
    set sc_site = sc_site + 1
endfunction

function SC_Order takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    call IssueImmediateOrder(sc_unit[18], "holdposition")
    call IssuePointOrder(sc_unit[20], "move", sc_x[10] + 600.0, sc_y[10])
    loop
        exitwhen i > 17
        if i < 12 then
            call IP_Row("site " + I2S(i) + " farm " + SC_B(IssueBuildOrderById(sc_boss[i], 'hhou', sc_x[i], sc_y[i])))
        elseif i < 15 then
            call IP_Row("site " + I2S(i) + " hall " + SC_B(IssueBuildOrderById(sc_boss[i], 'htow', sc_x[i], sc_y[i])))
        else
            call IP_Row("site " + I2S(i) + " root " + SC_B(IssuePointOrder(sc_boss[i], "root", sc_x[i], sc_y[i])) + " ord=" + I2S(GetUnitCurrentOrder(sc_boss[i])))
        endif
        set i = i + 1
    endloop
endfunction

function SC_End takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    loop
        exitwhen i > 35
        if sc_unit[i] != null then
            call IP_Row("end " + I2S(i / 2) + " " + I2S(ModuloInteger(i, 2)) + " " + R2SW(GetUnitX(sc_unit[i]) - sc_x[i / 2], 1, 1) + " " + R2SW(GetUnitY(sc_unit[i]) - sc_y[i / 2], 1, 1) + " ord=" + I2S(GetUnitCurrentOrder(sc_unit[i])))
        endif
        set i = i + 1
    endloop
endfunction

function SC_Uproot takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call IssueImmediateOrder(sc_boss[15], "unroot")
    call IssueImmediateOrder(sc_boss[16], "unroot")
    call IssueImmediateOrder(sc_boss[17], "unroot")
endfunction

function Scene_Stage takes nothing returns nothing
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call SC_Site('hpea', 0.0, 0.0)
    call SC_Site('hpea', 0.0, 0.0)
    call SC_Site('hpea', 32.0, 0.0)
    call SC_Site('hpea', 0.0, -48.0)
    call SC_Site('hpea', -60.0, -60.0)
    call SC_Site('hpea', 72.0, 0.0)
    call SC_Site('hpea', 76.0, 76.0)
    call SC_Site('hpea', 100.0, 0.0)
    call SC_Site('hpea', -20.0, 0.0)
    call SC_Foot(8, 1, 20.0, 0.0)
    // 9 holds its position, 10 is on its way somewhere else, 11 has a Knight beside its Footman
    call SC_Site('hpea', 10.0, 30.0)
    call SC_Site('hpea', 10.0, 30.0)
    call SC_Site('hpea', 30.0, 30.0)
    set sc_unit[23] = CreateUnit(Player(0), 'hkni', sc_x[11] - 40.0, sc_y[11] - 20.0, 270.0)
    call SC_Site('hpea', 0.0, 0.0)
    call SC_Site('hpea', 100.0, 0.0)
    call SC_Site('hpea', -150.0, 200.0)
    call SC_Site('etrp', 0.0, 0.0)
    call SC_Site('etrp', 50.0, 0.0)
    call SC_Site('etrp', 0.0, 90.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function SC_Ev)
    call TimerStart(CreateTimer(), 0.2, false, function SC_Uproot)
    call TimerStart(CreateTimer(), 4.0, false, function SC_Order)
    call TimerStart(CreateTimer(), 12.0, false, function SC_End)
    call IP_Begin(14.0)
endfunction
