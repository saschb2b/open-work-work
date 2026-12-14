//===========================================================================
// PROBE (issue #1740): what SetUnitAcquireRange does with a small range. 1.29.2 refuses 50 or less and keeps the
// unit's current range (the type's, or one set before); 51 and up are taken. Lost Temple, one scene at a time at
// Player 1's start: a player-0 Footman (acquisition 500, weapon range 90) or Rifleman (acquisition 600, weapon range
// 400) is made, given range <pre> (0: none) and then <set> (-1: none), and a paused player-1 Footman is made at
// distance d east of it. Rows: "a <foo|rif> <set> <d> pre=<pre> get=<range right after the sets> get1=<range 1 s
// later> moved=<how far it walked by 4 s>". Recorded 1.29.2 rows of earlier runs: a Footman takes 51, 60, 64, 70,
// 75, 80, 85, 88, 89, 90, 91, 100, 128, 150 and 199, and a Rifleman 100 and 300.
// Run: tools/oww.py parity tools/parity/probes/acquire-zero.j --record
//
// globals
//         unit az_a = null
//         unit az_e = null
//         integer az_scene = 0
//         integer az_count = 0
//         integer az_ticks = 0
//         real az_x = 0.0
//         real az_get = 0.0
//         real az_get1 = 0.0
//         real array az_set
//         real array az_d
//         integer array az_type
//         real array az_pre
// endglobals
//===========================================================================
function Az_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Az_Name takes integer t returns string
    if t == 'hrif' then
        return "rif"
    endif
    return "foo"
endfunction

function Az_Next takes nothing returns nothing
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    if az_scene >= az_count then
        call PauseTimer(GetExpiredTimer())
        call Az_Log("done S end")
        call PreloadGenEnd("acquirezero1740.txt")
        return
    endif
    set az_a = CreateUnit(Player(0), az_type[az_scene], x, y, 0.0)
    if az_pre[az_scene] > 0.0 then
        call SetUnitAcquireRange(az_a, az_pre[az_scene])
    endif
    if az_set[az_scene] >= 0.0 then
        call SetUnitAcquireRange(az_a, az_set[az_scene])
    endif
    set az_get = GetUnitAcquireRange(az_a)
    set az_e = CreateUnit(Player(1), 'hfoo', x + az_d[az_scene], y, 180.0)
    call PauseUnit(az_e, true)
    set az_x = GetUnitX(az_a)
    set az_ticks = 0
endfunction

function Az_Tick takes nothing returns nothing
    local real dx
    local real dy
    if az_a == null then
        call Az_Next()
        return
    endif
    set az_ticks = az_ticks + 1
    if az_ticks == 20 then
        set az_get1 = GetUnitAcquireRange(az_a)
    endif
    if az_ticks < 80 then
        return
    endif
    set dx = GetUnitX(az_a) - az_x
    set dy = GetUnitY(az_a) - GetStartLocationY(1)
    call Az_Log("a " + Az_Name(az_type[az_scene]) + " " + I2S(R2I(az_set[az_scene])) + " " + I2S(R2I(az_d[az_scene])) + " pre=" + I2S(R2I(az_pre[az_scene])) + " get=" + I2S(R2I(az_get)) + " get1=" + I2S(R2I(az_get1)) + " moved=" + I2S(R2I(SquareRoot(dx * dx + dy * dy))))
    call RemoveUnit(az_a)
    call RemoveUnit(az_e)
    set az_a = null
    set az_e = null
    set az_scene = az_scene + 1
endfunction

function Az_Scene takes integer t, real pre, real rng, real d returns nothing
    set az_type[az_count] = t
    set az_pre[az_count] = pre
    set az_set[az_count] = rng
    set az_d[az_count] = d
    set az_count = az_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set g = null
    call Az_Scene('hfoo', 0.0, -1.0, 300.0)
    call Az_Scene('hfoo', 0.0, 0.0, 300.0)
    call Az_Scene('hfoo', 0.0, 1.0, 300.0)
    call Az_Scene('hfoo', 0.0, 50.0, 300.0)
    call Az_Scene('hfoo', 0.0, 51.0, 300.0)
    call Az_Scene('hfoo', 0.0, 200.0, 300.0)
    call Az_Scene('hfoo', 300.0, 0.0, 300.0)
    call Az_Scene('hfoo', 300.0, 50.0, 300.0)
    call Az_Scene('hrif', 0.0, -1.0, 550.0)
    call Az_Scene('hrif', 0.0, 50.0, 550.0)
    call Az_Scene('hrif', 0.0, 80.0, 550.0)
    call Az_Scene('hfoo', 0.0, 800.0, 600.0)
    call TimerStart(CreateTimer(), 0.05, true, function Az_Tick)
endfunction
