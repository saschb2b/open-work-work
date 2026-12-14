// #2178: a script's unloadall point order on a Goblin Zeppelin. Player 0 on Lost Temple, neutral hostiles removed, fog
// and black mask off. Five Zeppelins in a column, each with a Footman 120 east loaded by a "load" order at 0.2 s
// (z4 two Footmen, z3 none, as a control). At 3 s: z0 "unloadall" at its own point; z1 at a point 400 east; z2 at a
// point 1500 east; z3 (empty) at its own point; z4 (two aboard) at its own point. Logged: each order's return ("r"),
// every order event of player 0 with its target ("e"), and every 0.05 s tick where a case's state changes ("s": the
// Zeppelin's offset from its start, its current order, how many of its Footmen are loaded, the first Footman's
// offset from the Zeppelin).
// globals
//     timer probe_clock = null
//     unit array probe_zp
//     unit array probe_ft
//     unit array probe_f2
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

function Probe_N takes unit u returns string
    local integer i = 0
    loop
        exitwhen i > 4
        if u == probe_zp[i] then
            return "z" + I2S(i)
        elseif u == probe_ft[i] then
            return "f" + I2S(i)
        elseif u == probe_f2[i] and u != null then
            return "g" + I2S(i)
        endif
        set i = i + 1
    endloop
    if u == null then
        return "-"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Probe_Event takes nothing returns nothing
    call Preload("PROBE e " + Probe_T() + " " + Probe_N(GetTriggerUnit()) + " " + OrderId2String(GetIssuedOrderId()) + " tgt=" + Probe_N(GetOrderTargetUnit()) + " x=" + I2S(R2I(GetOrderPointX())))
endfunction

function Probe_Loaded takes unit u returns integer
    if u != null and IsUnitLoaded(u) then
        return 1
    endif
    return 0
endfunction

function Probe_State takes integer k returns nothing
    local unit z = probe_zp[k]
    local unit f = probe_ft[k]
    local string s = "dz=" + I2S(R2I(GetUnitX(z) - probe_zx[k])) + "," + I2S(R2I(GetUnitY(z) - probe_zy[k])) + " zo=" + OrderId2String(GetUnitCurrentOrder(z)) + " ld=" + I2S(Probe_Loaded(f) + Probe_Loaded(probe_f2[k]))
    if f != null then
        set s = s + " df=" + I2S(R2I(GetUnitX(f) - GetUnitX(z))) + "," + I2S(R2I(GetUnitY(f) - GetUnitY(z)))
    endif
    if s != probe_last[k] then
        set probe_last[k] = s
        call Preload("PROBE s" + I2S(k) + " " + Probe_T() + " " + s)
    endif
    set z = null
    set f = null
endfunction

function Probe_Unload takes integer k, real dx returns nothing
    call Preload("PROBE r " + Probe_T() + " unloadall" + I2S(k) + " " + Probe_B((IssuePointOrder(probe_zp[k], "unloadall", probe_zx[k] + dx, probe_zy[k]))))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer k = 0
    set probe_tick = probe_tick + 1
    if probe_tick == 4 then
        call IssueTargetOrder(probe_zp[0], "load", probe_ft[0])
        call IssueTargetOrder(probe_zp[1], "load", probe_ft[1])
        call IssueTargetOrder(probe_zp[2], "load", probe_ft[2])
        call IssueTargetOrder(probe_zp[4], "load", probe_ft[4])
    elseif probe_tick == 24 then
        call IssueTargetOrder(probe_zp[4], "load", probe_f2[4])
    elseif probe_tick == 60 then
        call Probe_Unload(0, 0.0)
        call Probe_Unload(1, 400.0)
        call Probe_Unload(2, 1500.0)
        call Probe_Unload(3, 0.0)
        call Probe_Unload(4, 0.0)
    endif
    loop
        exitwhen k > 4
        call Probe_State(k)
        set k = k + 1
    endloop
    if probe_tick >= 240 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unloadall-point.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Case takes integer k, real x, real y, boolean cargo returns nothing
    set probe_zx[k] = x
    set probe_zy[k] = y
    set probe_zp[k] = CreateUnit(Player(0), 'nzep', x, y, 270.0)
    set probe_last[k] = ""
    if cargo then
        set probe_ft[k] = CreateUnit(Player(0), 'hfoo', x + 120.0, y, 270.0)
        call SetUnitAcquireRange(probe_ft[k], 0.0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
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
    call Probe_Case(0, -1800.0, 1200.0, true)
    call Probe_Case(1, -1800.0, 600.0, true)
    call Probe_Case(2, -1800.0, 0.0, true)
    call Probe_Case(3, -1800.0, -600.0, false)
    call Probe_Case(4, -1800.0, -1200.0, true)
    set probe_f2[4] = CreateUnit(Player(0), 'hfoo', -1800.0 - 120.0, -1200.0, 270.0)
    call SetUnitAcquireRange(probe_f2[4], 0.0)
    call FogMaskEnable(false)
    call FogEnable(false)
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function Probe_Event)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Tick)
endfunction
