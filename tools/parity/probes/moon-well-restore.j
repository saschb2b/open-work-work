// What a Moon Well's Replenish restores in 1.29.2 once its autocast is on. Player 0 Moon Wells, 1500 apart, each
// given "rechargeon" at 0.5 s: well 0 with a Footman at 100 life, well 1 with a Footman at 380 of 420 life,
// well 2 with a Footman at 100 life and a Banshee at 0 mana, well 3 with a Banshee at 200 mana, well 4 with a
// Footman at 100 life and its own mana set to 30. A Necromancer stands beside a Footman killed at 0.5 s, its
// Raise Dead autocast left at the default. Every second for 15 s:
// w<i> <t> well=<mana> foot=<life> bans=<mana>; nec <t> mana=<mana> units=<units of Player 0>.
// Splice into (4)LostTemple.w3m and run on both engines.
// globals
//     unit array cmr_well
//     unit array cmr_foot
//     unit array cmr_bans
//     unit cmr_nec = null
//     unit cmr_dead = null
//     integer cmr_tick = 0
// endglobals

function CMR_State takes unit u, unitstate s returns string
    if u == null then
        return "-"
    endif
    return R2S(GetUnitState(u, s))
endfunction

function CMR_Log takes nothing returns nothing
    local integer i = 0
    local group g
    set cmr_tick = cmr_tick + 1
    if cmr_tick == 1 then
        loop
            exitwhen i > 4
            call IssueImmediateOrder(cmr_well[i], "rechargeon")
            set i = i + 1
        endloop
        call KillUnit(cmr_dead)
        return
    endif
    if ModuloInteger(cmr_tick, 2) == 1 then
        return
    endif
    loop
        exitwhen i > 4
        call Preload("PROBE w" + I2S(i) + " " + I2S(cmr_tick / 2) + " well=" + R2S(GetUnitState(cmr_well[i], UNIT_STATE_MANA)) + " foot=" + CMR_State(cmr_foot[i], UNIT_STATE_LIFE) + " bans=" + CMR_State(cmr_bans[i], UNIT_STATE_MANA))
        set i = i + 1
    endloop
    set g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    call Preload("PROBE nec " + I2S(cmr_tick / 2) + " mana=" + R2S(GetUnitState(cmr_nec, UNIT_STATE_MANA)) + " units=" + I2S(CountUnitsInGroup(g)))
    call DestroyGroup(g)
    set g = null
    if cmr_tick == 30 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("moon-well-restore.txt")
    endif
endfunction

function CMR_Unit takes integer id, real x, unitstate s, real v returns unit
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
        set cmr_well[i] = CreateUnit(Player(0), 'emow', x, -2850.0, 270.0)
        set i = i + 1
    endloop
    set cmr_foot[0] = CMR_Unit('hfoo', -4200.0, UNIT_STATE_LIFE, 100.0)
    set cmr_foot[1] = CMR_Unit('hfoo', -2700.0, UNIT_STATE_LIFE, 380.0)
    set cmr_foot[2] = CMR_Unit('hfoo', -1200.0, UNIT_STATE_LIFE, 100.0)
    set cmr_bans[2] = CMR_Unit('uban', -1600.0, UNIT_STATE_MANA, 0.0)
    set cmr_bans[3] = CMR_Unit('uban', 300.0, UNIT_STATE_MANA, 200.0)
    set cmr_foot[4] = CMR_Unit('hfoo', 1800.0, UNIT_STATE_LIFE, 100.0)
    call SetUnitState(cmr_well[4], UNIT_STATE_MANA, 30.0)
    set cmr_nec = CMR_Unit('unec', -3400.0, UNIT_STATE_MANA, 200.0)
    set cmr_dead = CreateUnit(Player(0), 'hfoo', -3300.0, -3300.0, 90.0)
    call TimerStart(CreateTimer(), 0.5, true, function CMR_Log)
endfunction
