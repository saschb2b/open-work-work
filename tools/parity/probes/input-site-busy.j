// SCENE for input-probe.py on the map of shadow-strength.py --plain (#3210): own units that are busy when a Farm is
// ordered on the place they are on. input-site-clear.j has the idle ones.
// Rows: "site i what ret ord" for the order and the unit's order after it, "ev i order x y" for every order the unit
// gets from then on, its point relative to the site, "end i x y ord" 8 s later.
// globals
//     unit array sb_unit
//     real array sb_x
//     real array sb_y
//     unit array sb_boss
//     integer sb_site = 0
//     boolean sb_on = false
//     unit sb_hurt = null
// endglobals

function SB_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function SB_Ev takes nothing returns nothing
    local integer i = 0
    if not sb_on then
        return
    endif
    loop
        exitwhen i >= sb_site
        if sb_unit[i] == GetTriggerUnit() then
            call IP_Row("ev " + I2S(i) + " order=" + I2S(GetIssuedOrderId()) + " " + R2SW(GetOrderPointX() - sb_x[i], 1, 1) + " " + R2SW(GetOrderPointY() - sb_y[i], 1, 1))
        endif
        set i = i + 1
    endloop
endfunction

// The next site with one unit of a type near its centre.
function SB_Site takes integer id returns integer
    set sb_x[sb_site] = -2560.0 + 1024.0 * I2R(ModuloInteger(sb_site, 6))
    set sb_y[sb_site] = 1536.0 - 1280.0 * I2R(sb_site / 6)
    set sb_boss[sb_site] = CreateUnit(Player(0), 'hpea', sb_x[sb_site] + 448.0, sb_y[sb_site] - 448.0, 270.0)
    set sb_unit[sb_site] = CreateUnit(Player(0), id, sb_x[sb_site] + 10.0, sb_y[sb_site] + 30.0, 270.0)
    call SetUnitX(sb_unit[sb_site], sb_x[sb_site] + 10.0)
    call SetUnitY(sb_unit[sb_site], sb_y[sb_site] + 30.0)
    set sb_site = sb_site + 1
    return sb_site - 1
endfunction

function SB_Order takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    set sb_on = true
    loop
        exitwhen i >= sb_site
        call IP_Row("at " + I2S(i) + " " + GetUnitName(sb_unit[i]) + " " + R2SW(GetUnitX(sb_unit[i]) - sb_x[i], 1, 1) + " " + R2SW(GetUnitY(sb_unit[i]) - sb_y[i], 1, 1) + " ord=" + I2S(GetUnitCurrentOrder(sb_unit[i])))
        call IP_Row("site " + I2S(i) + " " + SB_B(IssueBuildOrderById(sb_boss[i], 'hhou', sb_x[i], sb_y[i])) + " ord=" + I2S(GetUnitCurrentOrder(sb_unit[i])))
        set i = i + 1
    endloop
endfunction

function SB_End takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    loop
        exitwhen i >= sb_site
        call IP_Row("end " + I2S(i) + " " + R2SW(GetUnitX(sb_unit[i]) - sb_x[i], 1, 1) + " " + R2SW(GetUnitY(sb_unit[i]) - sb_y[i], 1, 1) + " ord=" + I2S(GetUnitCurrentOrder(sb_unit[i])))
        set i = i + 1
    endloop
endfunction

// 0.1 s before the Farms, so that each unit is still on its place.
function SB_Busy takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call IssuePointOrder(sb_unit[0], "patrol", sb_x[0], sb_y[0] + 600.0)
    call IssuePointOrder(sb_unit[1], "attack", sb_x[1], sb_y[1] + 600.0)
    call IssueTargetOrder(sb_unit[2], "smart", sb_boss[1])
    call IssueTargetOrder(sb_unit[3], "harvest", CreateDestructable('LTlt', sb_x[3], sb_y[3] + 512.0, 270.0, 1.0, 0))
    call IssueBuildOrderById(sb_unit[5], 'hhou', sb_x[5], sb_y[5] + 512.0)
    call IssuePointOrder(sb_unit[11], "smart", sb_x[11], sb_y[11] + 600.0)
    call IssueTargetOrder(sb_unit[12], "move", sb_boss[11])
    call IssueImmediateOrder(sb_unit[13], "returnresources")
    call IssueTargetOrder(sb_unit[14], "patrol", sb_boss[13])
endfunction

// The ones that stand at their work are sent to it early.
function SB_Work takes nothing returns nothing
    local unit foe = CreateUnit(Player(1), 'hhou', sb_x[4], sb_y[4] + 384.0, 270.0)
    call DestroyTimer(GetExpiredTimer())
    call IssueTargetOrder(sb_unit[4], "attack", foe)
    call IssuePointOrder(sb_unit[7], "blizzard", sb_x[7], sb_y[7] + 500.0)
    call IssuePointOrder(sb_unit[9], "attack", sb_x[9] + 10.0, sb_y[9] + 30.0)
    call IssueTargetOrder(sb_unit[10], "repair", sb_hurt)
    call PauseUnit(sb_unit[8], true)
    set foe = null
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
    // 0 patrols, 1 attack-moves, 2 follows, 3 goes to a tree, 4 shoots, 5 goes to build, 6 flies, 7 channels,
    // 8 is paused, 9 stands after an attack-move to its own place, 10 repairs a
    // Barracks from its place, 11 goes to a point by smart, 12 moves to a unit, 13 carries lumber home,
    // 14 patrols between units
    call SB_Site('hfoo')
    call SB_Site('hfoo')
    call SB_Site('hfoo')
    call SB_Site('hpea')
    call SB_Site('hrif')
    call SB_Site('hpea')
    call SB_Site('hgry')
    call SB_Site('Hamg')
    call SB_Site('hfoo')
    call SB_Site('hfoo')
    call SB_Site('hpea')
    call SB_Site('hfoo')
    call SB_Site('hfoo')
    call SB_Site('hpea')
    call SB_Site('hfoo')
    call SetHeroLevel(sb_unit[7], 6, false)
    call SelectHeroSkill(sb_unit[7], 'AHbz')
    call SetUnitState(sb_unit[7], UNIT_STATE_MANA, 400.0)
    set sb_hurt = CreateUnit(Player(0), 'hbar', sb_x[10], sb_y[10] + 256.0, 270.0)
    call SetUnitState(sb_hurt, UNIT_STATE_LIFE, 500.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function SB_Ev)
    call TimerStart(CreateTimer(), 2.0, false, function SB_Work)
    call TimerStart(CreateTimer(), 3.9, false, function SB_Busy)
    call TimerStart(CreateTimer(), 4.0, false, function SB_Order)
    call TimerStart(CreateTimer(), 12.0, false, function SB_End)
    call IP_Begin(14.0)
endfunction
