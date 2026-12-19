// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3210): "root" orders of a script and of a player
// to Ancient Protectors (and one Ancient of War). Every Ancient starts uprooted: created, ordered "unroot" at 0.2 s,
// ready after 2.5 s. The script's orders come at 5 s.
//   0  "root" at its own place             1  at free ground 192 east        2  192 east, 13 and 29 off the grid
//   3  onto a Farm 192 east                4  a rooted one, at its own place 5  a rooted one, 300 east
//   6  IssueImmediateOrder "root"          7  by id 852165, 192 east         8  as 1, "stop" 1 s later
//   9  IssueTargetOrder at the Farm       10  "unroot" while uprooted       11  an Ancient of War, 192 east
//  12  as 1, "move" back once the rooting has begun                         13  onto a Footman 192 east
//  14  the player's own: selected by a click, R, a click on the ground
//  15  as 1, "root" 192 west 2 s later                                      16  walking east, "root" onto a Farm 1 s later
//  17  as 1, a Farm is built there while it walks                           18  the player's own, onto a Footman 256 south
// Rows: "r n order ret", "ev t n event order x y" for every issued order event, "s t n ord x y facing" whenever the
// order of an Ancient changes (read every 0.05 s) and once a second while its place or facing does.
// globals
//     unit array ro_unit
//     string array ro_last
//     integer array ro_ord
//     real array ro_x
//     real array ro_y
//     integer ro_tick = 0
//     unit ro_farm = null
// endglobals

function RO_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function RO_N takes unit u returns string
    local integer i = 0
    loop
        exitwhen i > 18
        if ro_unit[i] == u then
            return I2S(i)
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function RO_Ev takes nothing returns nothing
    call IP_Row("ev " + RO_N(GetTriggerUnit()) + " event=" + I2S(GetHandleId(GetTriggerEventId())) + " order=" + I2S(GetIssuedOrderId()) + " at " + R2SW(GetOrderPointX() - ro_x[S2I(RO_N(GetTriggerUnit()))], 1, 1) + " " + R2SW(GetOrderPointY() - ro_y[S2I(RO_N(GetTriggerUnit()))], 1, 1))
endfunction

function RO_R takes integer i, string what, boolean ret returns nothing
    call IP_Row("r " + I2S(i) + " " + what + " " + RO_B(ret) + " ord=" + I2S(GetUnitCurrentOrder(ro_unit[i])))
endfunction

function RO_Orders takes nothing returns nothing
    call RO_R(0, "own", IssuePointOrder(ro_unit[0], "root", ro_x[0], ro_y[0]))
    call RO_R(1, "free", IssuePointOrder(ro_unit[1], "root", ro_x[1] + 192.0, ro_y[1]))
    call RO_R(2, "offgrid", IssuePointOrder(ro_unit[2], "root", ro_x[2] + 205.0, ro_y[2] + 29.0))
    call RO_R(3, "farm", IssuePointOrder(ro_unit[3], "root", ro_x[3] + 192.0, ro_y[3]))
    call RO_R(4, "rooted-own", IssuePointOrder(ro_unit[4], "root", ro_x[4], ro_y[4]))
    call RO_R(5, "rooted-free", IssuePointOrder(ro_unit[5], "root", ro_x[5] + 320.0, ro_y[5]))
    call RO_R(6, "immediate", IssueImmediateOrder(ro_unit[6], "root"))
    call RO_R(7, "by-id", IssuePointOrderById(ro_unit[7], 852165, ro_x[7] + 192.0, ro_y[7]))
    call RO_R(8, "free-stop", IssuePointOrder(ro_unit[8], "root", ro_x[8] + 192.0, ro_y[8]))
    call RO_R(9, "target", IssueTargetOrder(ro_unit[9], "root", ro_farm))
    call RO_R(10, "unroot", IssueImmediateOrder(ro_unit[10], "unroot"))
    call RO_R(11, "war", IssuePointOrder(ro_unit[11], "root", ro_x[11] + 192.0, ro_y[11]))
    call RO_R(12, "free-move", IssuePointOrder(ro_unit[12], "root", ro_x[12] + 256.0, ro_y[12]))
    call RO_R(13, "footman", IssuePointOrder(ro_unit[13], "root", ro_x[13] + 192.0, ro_y[13]))
    call RO_R(15, "again", IssuePointOrder(ro_unit[15], "root", ro_x[15] + 192.0, ro_y[15]))
    call RO_R(16, "walk", IssuePointOrder(ro_unit[16], "move", ro_x[16] + 320.0, ro_y[16]))
    call RO_R(17, "late", IssuePointOrder(ro_unit[17], "root", ro_x[17] + 192.0, ro_y[17]))
endfunction

function RO_Tick takes nothing returns nothing
    local integer i = 0
    local string s
    set ro_tick = ro_tick + 1
    if ro_tick == 4 then
        loop
            exitwhen i > 18
            if i != 4 and i != 5 then
                call RO_R(i, "uproot", IssueImmediateOrder(ro_unit[i], "unroot"))
            endif
            set i = i + 1
        endloop
    elseif ro_tick == 100 then
        call RO_Orders()
    elseif ro_tick == 120 then
        call RO_R(8, "stop", IssueImmediateOrder(ro_unit[8], "stop"))
        call RO_R(16, "walk-farm", IssuePointOrder(ro_unit[16], "root", ro_x[16], ro_y[16] - 192.0))
        call CreateUnit(Player(0), 'hhou', ro_x[17] + 192.0, ro_y[17], 270.0)
    elseif ro_tick == 140 then
        call RO_R(15, "back", IssuePointOrder(ro_unit[15], "root", ro_x[15] - 192.0, ro_y[15]))
    elseif ro_tick == 180 then
        call RO_R(12, "move", IssuePointOrder(ro_unit[12], "move", ro_x[12], ro_y[12]))
    elseif ro_tick == 590 then
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set i = 0
    loop
        exitwhen i > 18
        set s = "ord=" + I2S(GetUnitCurrentOrder(ro_unit[i])) + " at " + R2SW(GetUnitX(ro_unit[i]) - ro_x[i], 1, 0) + " " + R2SW(GetUnitY(ro_unit[i]) - ro_y[i], 1, 0) + " face=" + R2SW(GetUnitFacing(ro_unit[i]), 1, 0)
        if s != ro_last[i] and (GetUnitCurrentOrder(ro_unit[i]) != ro_ord[i] or ModuloInteger(ro_tick, 20) == 0) then
            set ro_last[i] = s
            set ro_ord[i] = GetUnitCurrentOrder(ro_unit[i])
            call IP_Row("s " + I2S(i) + " " + s)
        endif
        set i = i + 1
    endloop
endfunction

function Scene_Stage takes nothing returns nothing
endfunction

function RO_Unit takes integer i, integer id, real x, real y returns nothing
    set ro_unit[i] = CreateUnit(Player(0), id, x, y, 270.0)
    set ro_x[i] = GetUnitX(ro_unit[i])
    set ro_y[i] = GetUnitY(ro_unit[i])
    call IP_Row("at " + I2S(i) + " " + R2S(ro_x[i]) + " " + R2S(ro_y[i]))
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    local integer id
    call IP_Clean()
    call FogEnable(false)
    call FogMaskEnable(false)
    loop
        exitwhen i > 14
        set id = 'etrp'
        if i == 11 then
            set id = 'eaow'
        endif
        call RO_Unit(i, id, -1600.0 + 1600.0 * I2R(ModuloInteger(i, 2)) + 1600.0 * I2R(i / 14), 1600.0 - 512.0 * I2R(i / 2))
        set i = i + 1
    endloop
    call RO_Unit(15, 'etrp', 1600.0, 1600.0)
    call RO_Unit(16, 'etrp', 1600.0, 1088.0)
    call RO_Unit(17, 'etrp', 1600.0, 576.0)
    call RO_Unit(18, 'etrp', -448.0, -1984.0)
    call CreateUnit(Player(0), 'hhou', ro_x[16], ro_y[16] - 192.0, 270.0)
    call CreateUnit(Player(0), 'hfoo', ro_x[18], ro_y[18] - 256.0, 270.0)
    set ro_farm = CreateUnit(Player(0), 'hhou', ro_x[3] + 192.0, ro_y[3], 270.0)
    call CreateUnit(Player(0), 'hfoo', ro_x[13] + 192.0, ro_y[13], 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function RO_Ev)
    call TimerStart(CreateTimer(), 0.05, true, function RO_Tick)
    call SetCameraPosition(ro_x[14], ro_y[14])
    call IP_Begin(30.0)
endfunction
