// Whom a Moon Well's Replenish serves first in 1.29.2 when a unit missing life and one missing mana are both in reach
// (#1794). Player 0 Moon Wells at 100 mana, 1500 apart, each given "rechargeon" at 0.5 s, with a Footman (life) and
// a Banshee (mana) 150 below the well: w0 Footman at 100/420 life 100 to the side, Banshee at 0 mana 300 to the
// other; w1 the same with the sides swapped; w2 both 200 to the side (250 away), the Banshee made first; w3 a Footman
// at 380/420 and a Banshee at 0 mana, both 250 away; w4 a Footman at 100/420 and a Banshee at 200 mana, both 250
// away. At 0.5 s each unit's distance from its well, d<i> foot=<d> bans=<d> (the well's footprint may push them);
// every second for 6 s: w<i> <t> well=<mana> foot=<life> bans=<mana>.
// Splice into (4)LostTemple.w3m and run on both engines.
// globals
//     unit array mwt_well
//     unit array mwt_foot
//     unit array mwt_bans
//     integer mwt_tick = 0
// endglobals

function MWT_Dist takes unit a, unit b returns real
    local real dx = GetUnitX(a) - GetUnitX(b)
    local real dy = GetUnitY(a) - GetUnitY(b)
    return SquareRoot(dx * dx + dy * dy)
endfunction

function MWT_Log takes nothing returns nothing
    local integer i = 0
    set mwt_tick = mwt_tick + 1
    if mwt_tick == 1 then
        loop
            exitwhen i > 4
            call Preload("PROBE d" + I2S(i) + " foot=" + I2S(R2I(MWT_Dist(mwt_well[i], mwt_foot[i]))) + " bans=" + I2S(R2I(MWT_Dist(mwt_well[i], mwt_bans[i]))))
            call IssueImmediateOrder(mwt_well[i], "rechargeon")
            set i = i + 1
        endloop
        return
    endif
    if ModuloInteger(mwt_tick, 2) == 1 then
        return
    endif
    loop
        exitwhen i > 4
        call Preload("PROBE w" + I2S(i) + " " + I2S(mwt_tick / 2) + " well=" + I2S(R2I(GetUnitState(mwt_well[i], UNIT_STATE_MANA))) + " foot=" + I2S(R2I(GetUnitState(mwt_foot[i], UNIT_STATE_LIFE))) + " bans=" + I2S(R2I(GetUnitState(mwt_bans[i], UNIT_STATE_MANA))))
        set i = i + 1
    endloop
    if mwt_tick == 12 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("moon-well-target.txt")
    endif
endfunction

function MWT_Unit takes integer id, real x, unitstate s, real v returns unit
    local unit u = CreateUnit(Player(0), id, x, -3000.0, 90.0)
    call SetUnitState(u, s, v)
    return u
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer i = 0
    local real x
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    loop
        exitwhen i > 4
        set x = -4400.0 + 1500.0 * i
        set mwt_well[i] = CreateUnit(Player(0), 'emow', x, -2850.0, 270.0)
        call SetUnitState(mwt_well[i], UNIT_STATE_MANA, 100.0)
        set i = i + 1
    endloop
    set mwt_foot[0] = MWT_Unit('hfoo', -4300.0, UNIT_STATE_LIFE, 100.0)
    set mwt_bans[0] = MWT_Unit('uban', -4700.0, UNIT_STATE_MANA, 0.0)
    set mwt_bans[1] = MWT_Unit('uban', -2800.0, UNIT_STATE_MANA, 0.0)
    set mwt_foot[1] = MWT_Unit('hfoo', -3200.0, UNIT_STATE_LIFE, 100.0)
    set mwt_bans[2] = MWT_Unit('uban', -1600.0, UNIT_STATE_MANA, 0.0)
    set mwt_foot[2] = MWT_Unit('hfoo', -1200.0, UNIT_STATE_LIFE, 100.0)
    set mwt_foot[3] = MWT_Unit('hfoo', 300.0, UNIT_STATE_LIFE, 380.0)
    set mwt_bans[3] = MWT_Unit('uban', -100.0, UNIT_STATE_MANA, 0.0)
    set mwt_foot[4] = MWT_Unit('hfoo', 1800.0, UNIT_STATE_LIFE, 100.0)
    set mwt_bans[4] = MWT_Unit('uban', 1400.0, UNIT_STATE_MANA, 200.0)
    call TimerStart(CreateTimer(), 0.5, true, function MWT_Log)
endfunction
