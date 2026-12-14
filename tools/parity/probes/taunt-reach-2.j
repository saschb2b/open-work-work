//===========================================================================
// PROBE: how far 1.29.2's Taunt reaches and whom it leaves out (#2213), follow-up of taunt-reach.j. On (4)LostTemple
// seven player-0 casters each stand amid player-1 enemies with acquisition range 0, one every 45 degrees (scene 6:
// 30), every unit's pathing off, put on its exact spot with SetUnitX/Y and held (holdposition), so nothing moves. Scenes: 0 Giant,
// Footmen 470-540 (10 apart); 1 as 0, taunting at 0.5 s; 2 Giant, Archers 470-540; 3 Giant, Knights 480-620 (20
// apart); 4 a Footman given Taunt, Footmen 440-510; 5 Giant, Footmen with permanent invisibility 430-500; 6 Giant,
// twelve Footmen 200-420 (20 apart, past Taunt's 10). The casters taunt at 3 s (scene 1: 0.5 s). Logged: each
// caster's answer; every issued target order (which caster it is at); 0.1 s after the taunt each enemy's distance to
// its caster, IsUnitVisible to player 0 at the taunt and current order.
// `python3 tools/oww.py parity tools/parity/probes/taunt-reach-2.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer tr_tick = 0
//     unit array tr_g
//     integer array tr_at
//     unit array tr_u
//     integer array tr_s
//     boolean array tr_vis
//     integer array tr_by
//     integer tr_n = 0
//     trigger tr_t = null
// endglobals
//===========================================================================
function TR_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function TR_Put takes unit u, real x, real y returns nothing
    call SetUnitPathing(u, false)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call SetUnitAcquireRange(u, 0.0)
    call IssueImmediateOrder(u, "holdposition")
endfunction

function TR_Dist takes integer i returns integer
    local real dx = GetUnitX(tr_u[i]) - GetUnitX(tr_g[tr_s[i]])
    local real dy = GetUnitY(tr_u[i]) - GetUnitY(tr_g[tr_s[i]])
    return R2I(SquareRoot(dx * dx + dy * dy) + 0.5)
endfunction

function TR_Report takes integer s returns nothing
    local integer i = 0
    loop
        exitwhen i >= tr_n
        if tr_s[i] == s then
            call Preload("PROBE s" + I2S(s) + " d=" + I2S(TR_Dist(i)) + " vis=" + TR_B(tr_vis[i]) + " ord=" + I2S(GetUnitCurrentOrder(tr_u[i])) + " by=" + I2S(tr_by[i]))
        endif
        set i = i + 1
    endloop
endfunction

function TR_Taunt takes integer s returns nothing
    local integer i = 0
    loop
        exitwhen i >= tr_n
        if tr_s[i] == s then
            set tr_vis[i] = IsUnitVisible(tr_u[i], Player(0))
        endif
        set i = i + 1
    endloop
    call Preload("PROBE s" + I2S(s) + " taunt=" + TR_B(IssueImmediateOrder(tr_g[s], "taunt")))
endfunction

function TR_Tick takes nothing returns nothing
    local integer s = 0
    set tr_tick = tr_tick + 1
    loop
        exitwhen s >= 7
        if tr_tick == tr_at[s] then
            call TR_Taunt(s)
        elseif tr_tick == tr_at[s] + 1 then
            call TR_Report(s)
        endif
        set s = s + 1
    endloop
    if tr_tick >= 32 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("taunt-reach-2.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function TR_Ordered takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = 0
    local integer s = 0
    loop
        exitwhen i >= tr_n or tr_u[i] == u
        set i = i + 1
    endloop
    set tr_by[i] = -1
    loop
        exitwhen s >= 7
        if GetOrderTargetUnit() == tr_g[s] then
            set tr_by[i] = s
        endif
        set s = s + 1
    endloop
endfunction

function TR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// Scene S: caster CT at (X, Y) taunting at tick AT; N enemies ID from R0, STEP apart, one every 360 / N degrees.
function TR_Ring takes integer s, integer ct, real x, real y, integer at, integer id, integer n, real r0, real step returns nothing
    local integer k = 0
    local real a
    local unit u
    set tr_g[s] = CreateUnit(Player(0), ct, x, y, 90.0)
    call TR_Put(tr_g[s], x, y)
    if ct == 'hfoo' then
        call UnitAddAbility(tr_g[s], 'Atau')
    endif
    set tr_at[s] = at
    loop
        exitwhen k >= n
        set a = k * 6.2831853 / n
        set u = CreateUnit(Player(1), id, x + (r0 + step * k) * Cos(a), y + (r0 + step * k) * Sin(a), 270.0)
        call TR_Put(u, x + (r0 + step * k) * Cos(a), y + (r0 + step * k) * Sin(a))
        if s == 5 then
            call UnitAddAbility(u, 'Apiv')
        endif
        set tr_u[tr_n] = u
        set tr_s[tr_n] = s
        set tr_by[tr_n] = -2
        call TriggerRegisterUnitEvent(tr_t, u, EVENT_UNIT_ISSUED_TARGET_ORDER)
        set tr_n = tr_n + 1
        set k = k + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function TR_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    set tr_t = CreateTrigger()
    call TriggerAddAction(tr_t, function TR_Ordered)
    call TR_Ring(0, 'emtg', -2600.0, -2400.0, 30, 'hfoo', 8, 470.0, 10.0)
    call TR_Ring(1, 'emtg', -500.0, -2400.0, 5, 'hfoo', 8, 470.0, 10.0)
    call TR_Ring(2, 'emtg', 1600.0, -2400.0, 30, 'earc', 8, 470.0, 10.0)
    call TR_Ring(3, 'emtg', -2600.0, -600.0, 30, 'hkni', 8, 480.0, 20.0)
    call TR_Ring(4, 'hfoo', -500.0, -600.0, 30, 'hfoo', 8, 440.0, 10.0)
    call TR_Ring(5, 'emtg', 1600.0, -600.0, 30, 'hfoo', 8, 430.0, 10.0)
    call TR_Ring(6, 'emtg', -1500.0, 1300.0, 30, 'hfoo', 12, 200.0, 20.0)
    call TimerStart(CreateTimer(), 0.1, true, function TR_Tick)
endfunction
