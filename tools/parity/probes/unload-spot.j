// #2179: where a Goblin Zeppelin lets a unit out. Player 0 on Lost Temple, neutral hostiles removed, fog off. Six
// Zeppelins in a row, each with a Footman 40 east of it, loaded by a "load" order at 0.2 s. At 2 s z0..z3 are turned
// to face 0, 90, 180 and 270. At 4 s: z0..z3 "unload" their Footman (a target order on it); z4 "unloadall" at a point
// 300 east and 300 north of it (a diagonal far point); z5 "unloadall" at a point 50 west of it (inside Drop's range).
// Logged: each order's return ("r"); every 0.05 s tick where a case changes ("s": the Zeppelin's offset from its
// start, its facing, its current order, whether the Footman is loaded and the Footman's offset from the Zeppelin and
// from the Zeppelin's start).
// globals
//     timer probe_clock = null
//     unit array probe_zp
//     unit array probe_ft
//     real array probe_zx
//     real array probe_zy
//     string array probe_last
//     integer probe_tick = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_State takes integer k returns nothing
    local unit z = probe_zp[k]
    local unit f = probe_ft[k]
    local string s = "dz=" + I2S(R2I(GetUnitX(z) - probe_zx[k])) + "," + I2S(R2I(GetUnitY(z) - probe_zy[k])) + " fc=" + I2S(R2I(GetUnitFacing(z))) + " zo=" + OrderId2String(GetUnitCurrentOrder(z)) + " ld=" + Probe_B(IsUnitLoaded(f))
    if not IsUnitLoaded(f) then
        set s = s + " df=" + I2S(R2I(GetUnitX(f) - GetUnitX(z))) + "," + I2S(R2I(GetUnitY(f) - GetUnitY(z))) + " d0=" + I2S(R2I(GetUnitX(f) - probe_zx[k])) + "," + I2S(R2I(GetUnitY(f) - probe_zy[k]))
    endif
    if s != probe_last[k] then
        set probe_last[k] = s
        call Preload("PROBE s" + I2S(k) + " " + Probe_T() + " " + s)
    endif
    set z = null
    set f = null
endfunction

function Probe_Tick takes nothing returns nothing
    local integer k = 0
    set probe_tick = probe_tick + 1
    if probe_tick == 4 then
        loop
            exitwhen k > 5
            call IssueTargetOrder(probe_zp[k], "load", probe_ft[k])
            set k = k + 1
        endloop
        set k = 0
    elseif probe_tick == 40 then
        call SetUnitFacing(probe_zp[0], 0.0)
        call SetUnitFacing(probe_zp[1], 90.0)
        call SetUnitFacing(probe_zp[2], 180.0)
        call SetUnitFacing(probe_zp[3], 270.0)
    elseif probe_tick == 80 then
        loop
            exitwhen k > 3
            call Preload("PROBE r " + Probe_T() + " unload" + I2S(k) + " " + Probe_B(IssueTargetOrder(probe_zp[k], "unload", probe_ft[k])))
            set k = k + 1
        endloop
        set k = 0
        call Preload("PROBE r " + Probe_T() + " unloadall4 " + Probe_B(IssuePointOrder(probe_zp[4], "unloadall", probe_zx[4] + 300.0, probe_zy[4] + 300.0)))
        call Preload("PROBE r " + Probe_T() + " unloadall5 " + Probe_B(IssuePointOrder(probe_zp[5], "unloadall", GetUnitX(probe_zp[5]) - 50.0, GetUnitY(probe_zp[5]))))
    endif
    loop
        exitwhen k > 5
        call Probe_State(k)
        set k = k + 1
    endloop
    if probe_tick >= 200 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unload-spot.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Case takes integer k, real x, real y returns nothing
    set probe_zx[k] = x
    set probe_zy[k] = y
    set probe_zp[k] = CreateUnit(Player(0), 'nzep', x, y, 270.0)
    set probe_ft[k] = CreateUnit(Player(0), 'hfoo', x + 40.0, y, 270.0)
    call SetUnitAcquireRange(probe_ft[k], 0.0)
    set probe_last[k] = ""
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer k = 0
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
    loop
        exitwhen k > 5
        call Probe_Case(k, -2400.0 + 600.0 * k, -1800.0)
        set k = k + 1
    endloop
    call FogMaskEnable(false)
    call FogEnable(false)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction
