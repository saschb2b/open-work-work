//===========================================================================
// PROBE: whom a Mountain Giant's Taunt turns (#1754). On (4)LostTemple, five player-0 Giants each stand amid eight idle
// player-1 enemies with acquisition range 0, 10 apart from 430 or 500 (Footmen, Archers) or 20 apart from 440 (Kodo
// Beasts), one every 45 degrees. Before: where CreateUnit put a Giant and a Footman asked for (-1500,-2400) and
// (-1500,-2200), and walkability around them. At 0.4 s each enemy's distance, IsUnitVisible to player 0 and place; at
// 0.5 s each Giant taunts; every issued target order (ev: order id, target is its ring's Giant); at 0.6 s each enemy's
// current order.
// `python3 tools/oww.py parity tools/parity/probes/taunt-reach.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer tr_tick = 0
//     unit array tr_g
//     unit array tr_u
//     integer tr_n = 0
//     trigger tr_t = null
//     integer array tr_d
//     boolean array tr_vis
//     string array tr_at
//     real tr_step = 10.0
// endglobals
//===========================================================================
function TR_P takes string s returns nothing
    call Preload("PROBE " + s + " t=" + I2S(tr_tick))
endfunction

function TR_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function TR_Pos takes unit u returns string
    return I2S(R2I(GetUnitX(u))) + "," + I2S(R2I(GetUnitY(u)))
endfunction

function TR_Tick takes nothing returns nothing
    local integer i = 0
    local integer g
    local real d
    set tr_tick = tr_tick + 1
    if tr_tick == 4 then
        loop
            exitwhen i >= tr_n
            set g = i / 8
            set d = SquareRoot((GetUnitX(tr_u[i]) - GetUnitX(tr_g[g])) * (GetUnitX(tr_u[i]) - GetUnitX(tr_g[g])) + (GetUnitY(tr_u[i]) - GetUnitY(tr_g[g])) * (GetUnitY(tr_u[i]) - GetUnitY(tr_g[g])))
            set tr_d[i] = R2I(d)
            set tr_vis[i] = IsUnitVisible(tr_u[i], Player(0))
            set tr_at[i] = TR_Pos(tr_u[i])
            set i = i + 1
        endloop
    elseif tr_tick == 5 then
        loop
            exitwhen i >= 5
            call TR_P("g" + I2S(i) + " at=" + TR_Pos(tr_g[i]) + " taunt=" + TR_B(IssueImmediateOrder(tr_g[i], "taunt")))
            set i = i + 1
        endloop
    elseif tr_tick == 6 then
        loop
            exitwhen i >= tr_n
            call TR_P("u" + I2S(i) + " g=" + I2S(i / 8) + " d=" + I2S(tr_d[i]) + " vis=" + TR_B(tr_vis[i]) + " at=" + tr_at[i] + " ord=" + I2S(GetUnitCurrentOrder(tr_u[i])))
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("taunt-reach.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function TR_Ordered takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = 0
    loop
        exitwhen i >= tr_n or tr_u[i] == u
        set i = i + 1
    endloop
    call TR_P("ev u" + I2S(i) + " ord=" + I2S(GetIssuedOrderId()) + " tgt=" + TR_B(GetOrderTargetUnit() == tr_g[i / 8]))
endfunction

function TR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function TR_Ring takes integer g, integer id, real x, real y, real r0 returns nothing
    local integer k = 0
    local unit u
    set tr_g[g] = CreateUnit(Player(0), 'emtg', x, y, 90.0)
    call SetUnitAcquireRange(tr_g[g], 0.0)
    loop
        exitwhen k >= 8
        set u = CreateUnit(Player(1), id, x + (r0 + tr_step * k) * Cos(k * 0.7853982), y + (r0 + tr_step * k) * Sin(k * 0.7853982), 270.0)
        call SetUnitAcquireRange(u, 0.0)
        set tr_u[tr_n] = u
        call TriggerRegisterUnitEvent(tr_t, u, EVENT_UNIT_ISSUED_TARGET_ORDER)
        set tr_n = tr_n + 1
        set k = k + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer ix = 0
    local integer iy = 0
    local unit u
    local string s
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function TR_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    set tr_t = CreateTrigger()
    call TriggerAddAction(tr_t, function TR_Ordered)
    // placement: what CreateUnit does with the taunt scene's points
    set u = CreateUnit(Player(0), 'emtg', -1500.0, -2400.0, 90.0)
    call TR_P("place emtg want=-1500,-2400 at=" + TR_Pos(u))
    call RemoveUnit(u)
    set u = CreateUnit(Player(0), 'hfoo', -1500.0, -2200.0, 90.0)
    call TR_P("place hfoo want=-1500,-2200 at=" + TR_Pos(u))
    call RemoveUnit(u)
    loop
        exitwhen iy > 6
        set s = "walk y=" + I2S(-2600 + iy * 100) + " "
        set ix = 0
        loop
            exitwhen ix > 10
            set s = s + TR_B(not IsTerrainPathable(-2000.0 + ix * 100.0, -2600.0 + iy * 100.0, PATHING_TYPE_WALKABILITY))
            set ix = ix + 1
        endloop
        call TR_P(s)
        set iy = iy + 1
    endloop
    // reach: five Giants, each with 8 idle foes 10 apart (Footman 430.., 500.., Archer 430.., 500..) or 20 (Kodo 440..)
    call TR_Ring(0, 'hfoo', 1600.0, -2400.0, 430.0)
    call TR_Ring(1, 'hfoo', -2600.0, -800.0, 500.0)
    call TR_Ring(2, 'earc', 600.0, -800.0, 430.0)
    call TR_Ring(3, 'earc', 2600.0, -2400.0, 500.0)
    set tr_step = 20.0
    call TR_Ring(4, 'okod', -500.0, -2400.0, 440.0)
    call TimerStart(CreateTimer(), 0.1, true, function TR_Tick)
endfunction
