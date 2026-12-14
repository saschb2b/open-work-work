// #1687: a script's load and unload orders on a Goblin Zeppelin. Player 0 on Lost Temple, neutral hostiles removed,
// fog and black mask off. Four Zeppelins, each with its own Footman (all 270 facing, acquire range 0):
// z0 orders "load" on a Footman 350 east at 1 s; z1 on a Footman 60 east (in reach); z2 on an enemy Footman (player
// 1, paused) 300 east; z3 on a Footman 1200 east. At 5 s z0 orders "unload" on its Footman; at 6 s z1 orders
// "unloadall" at a point 600 north of it. Logged: each order's return ("r"), every order event of player 0 with its
// target ("e"), and every 0.05 s tick where a case's state changes ("s": the Zeppelin's offset from its start, the
// Footman's offset from the Zeppelin, loaded, hidden, both current orders).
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

function Probe_N takes unit u returns string
    local integer i = 0
    loop
        exitwhen i > 3
        if u == probe_zp[i] then
            return "z" + I2S(i)
        elseif u == probe_ft[i] then
            return "f" + I2S(i)
        endif
        set i = i + 1
    endloop
    if u == null then
        return "-"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Probe_Event takes nothing returns nothing
    call Preload("PROBE e " + Probe_T() + " " + Probe_N(GetTriggerUnit()) + " " + OrderId2String(GetIssuedOrderId()) + " " + I2S(GetIssuedOrderId()) + " tgt=" + Probe_N(GetOrderTargetUnit()))
endfunction

function Probe_State takes integer k returns nothing
    local unit z = probe_zp[k]
    local unit f = probe_ft[k]
    local string s = "dz=" + I2S(R2I(GetUnitX(z) - probe_zx[k])) + "," + I2S(R2I(GetUnitY(z) - probe_zy[k])) + " df=" + I2S(R2I(GetUnitX(f) - GetUnitX(z))) + "," + I2S(R2I(GetUnitY(f) - GetUnitY(z))) + " ld=" + Probe_B(IsUnitLoaded(f)) + " hd=" + Probe_B(IsUnitHidden(f)) + " zo=" + OrderId2String(GetUnitCurrentOrder(z)) + " fo=" + OrderId2String(GetUnitCurrentOrder(f))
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
    if probe_tick == 20 then
        loop
            exitwhen k > 3
            call Preload("PROBE r " + Probe_T() + " load" + I2S(k) + " " + Probe_B((IssueTargetOrder(probe_zp[k], "load", probe_ft[k]))))
            set k = k + 1
        endloop
        set k = 0
    elseif probe_tick == 100 then
        call Preload("PROBE r " + Probe_T() + " unload0 " + Probe_B((IssueTargetOrder(probe_zp[0], "unload", probe_ft[0]))))
    elseif probe_tick == 120 then
        call Preload("PROBE r " + Probe_T() + " unloadall1 " + Probe_B((IssuePointOrder(probe_zp[1], "unloadall", probe_zx[1], probe_zy[1] + 600.0))))
    endif
    loop
        exitwhen k > 3
        call Probe_State(k)
        set k = k + 1
    endloop
    if probe_tick >= 240 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("zeppelin-load.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Case takes integer k, real x, real y, real d, integer p returns nothing
    set probe_zx[k] = x
    set probe_zy[k] = y
    set probe_zp[k] = CreateUnit(Player(0), 'nzep', x, y, 270.0)
    set probe_ft[k] = CreateUnit(Player(p), 'hfoo', x + d, y, 270.0)
    call SetUnitAcquireRange(probe_ft[k], 0.0)
    set probe_last[k] = ""
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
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
    call Probe_Case(0, x - 900.0, y - 600.0, 350.0, 0)
    call Probe_Case(1, x - 900.0, y - 1200.0, 60.0, 0)
    call Probe_Case(2, x - 900.0, y - 1800.0, 300.0, 1)
    call PauseUnit(probe_ft[2], true)
    call Probe_Case(3, x - 900.0, y + 600.0, 1200.0, 0)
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
