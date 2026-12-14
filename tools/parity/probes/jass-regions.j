//===========================================================================
// PROBE (JASS discovery): region enter / leave events at the edge, player state and timer events.
//   g1 a Footman walks west to east across Rect(1000, -3300, 1300, -3000) (cells 992..1312 in 1.29.2) and north to south
//      across the same rect; the enter and leave triggers log the unit's x or y at the event. Also: a unit created inside the
//      rect, a unit teleported in (SetUnitPosition, SetUnitX), a unit killed inside, a unit removed inside, a filter on the
//      enter registration, IsUnitInRegion after entering, and the two enter triggers' order.
//   g2 TriggerRegisterPlayerStateEvent on gold (fires on every change or only when the comparison turns true),
//      TriggerRegisterTimerEvent (one-shot and periodic) with the clock, TriggerRegisterTimerExpireEvent,
//      TriggerRegisterGameStateEvent on the time of day, TriggerRegisterVariableEvent.
// Rows are "tag key=value"; times are the master clock at the event.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-regions.j build/jass/jass-regions
//
// globals
//     timer probe_clock = null
//     unit probe_walker = null
//     integer probe_golds = 0
//     integer probe_var = 0
//     integer probe_ticks = 0
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_R1 takes real r returns string
    return R2SW(r, 1, 1)
endfunction

function Probe_T takes nothing returns string
    return "T=" + R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Tag takes unit u returns string
    local integer d = GetUnitUserData(u)
    if d == 0 then
        return "-"
    endif
    return I2S(d)
endfunction

function Probe_EnterA takes nothing returns nothing
    call Probe_P(Probe_T() + " enterA unit=" + Probe_Tag(GetEnteringUnit()) + " x=" + Probe_R1(GetUnitX(GetEnteringUnit())) + " y=" + Probe_R1(GetUnitY(GetEnteringUnit())) + " trg=" + Probe_Tag(GetTriggerUnit()))
endfunction

function Probe_EnterB takes nothing returns nothing
    call Probe_P(Probe_T() + " enterB unit=" + Probe_Tag(GetEnteringUnit()))
endfunction

function Probe_Leave takes nothing returns nothing
    call Probe_P(Probe_T() + " leave unit=" + Probe_Tag(GetLeavingUnit()) + " x=" + Probe_R1(GetUnitX(GetLeavingUnit())) + " y=" + Probe_R1(GetUnitY(GetLeavingUnit())) + " dead=" + Probe_B(IsUnitType(GetLeavingUnit(), UNIT_TYPE_DEAD)) + " trg=" + Probe_Tag(GetTriggerUnit()))
endfunction

function Probe_FilterOdd takes nothing returns boolean
    return ModuloInteger(GetUnitUserData(GetFilterUnit()), 2) == 1
endfunction

function Probe_EnterOdd takes nothing returns nothing
    call Probe_P(Probe_T() + " enterOdd unit=" + Probe_Tag(GetEnteringUnit()))
endfunction

function Probe_Mk takes integer tag, real x, real y returns unit
    local unit u = CreateUnit(Player(0), 'hfoo', x, y, 0.0)
    call SetUnitUserData(u, tag)
    return u
endfunction

function Probe_Walk takes nothing returns nothing
    local rect r = Rect(1000.0, -3300.0, 1300.0, -3000.0)
    local region g = CreateRegion()
    local trigger a = CreateTrigger()
    local trigger b = CreateTrigger()
    local trigger l = CreateTrigger()
    local trigger o = CreateTrigger()
    local unit w = Probe_Mk(1, 800.0, -3150.0)
    local unit v = Probe_Mk(2, 1150.0, -2700.0)
    local unit c
    call Probe_P("walk begin")
    call RegionAddRect(g, r)
    call TriggerRegisterEnterRegion(a, g, null)
    call TriggerAddAction(a, function Probe_EnterA)
    call TriggerRegisterEnterRegion(b, g, null)
    call TriggerAddAction(b, function Probe_EnterB)
    call TriggerRegisterLeaveRegion(l, g, null)
    call TriggerAddAction(l, function Probe_Leave)
    call TriggerRegisterEnterRegion(o, g, Filter(function Probe_FilterOdd))
    call TriggerAddAction(o, function Probe_EnterOdd)
    set probe_walker = w
    call IssuePointOrder(w, "move", 1500.0, -3150.0)
    call IssuePointOrder(v, "move", 1150.0, -3500.0)
    call TriggerSleepAction(0.5)
    set c = Probe_Mk(3, 1100.0, -3150.0)
    call Probe_P(Probe_T() + " created unit 3 inside; in region=" + Probe_B(IsUnitInRegion(g, c)))
    call TriggerSleepAction(0.5)
    set c = Probe_Mk(5, 1500.0, -3150.0)
    call SetUnitPosition(c, 1200.0, -3150.0)
    call Probe_P(Probe_T() + " SetUnitPosition unit 5 inside; in region=" + Probe_B(IsUnitInRegion(g, c)))
    call TriggerSleepAction(0.5)
    call SetUnitPosition(c, 1500.0, -3150.0)
    call Probe_P(Probe_T() + " SetUnitPosition unit 5 out; in region=" + Probe_B(IsUnitInRegion(g, c)))
    call TriggerSleepAction(0.5)
    call SetUnitX(c, 1150.0)
    call SetUnitY(c, -3150.0)
    call Probe_P(Probe_T() + " SetUnitX/Y unit 5 inside; in region=" + Probe_B(IsUnitInRegion(g, c)))
    call TriggerSleepAction(0.5)
    call KillUnit(c)
    call Probe_P(Probe_T() + " killed unit 5 inside")
    call TriggerSleepAction(0.5)
    set c = Probe_Mk(7, 1100.0, -3100.0)
    call TriggerSleepAction(0.5)
    call RemoveUnit(c)
    call Probe_P(Probe_T() + " removed unit 7 inside")
    call TriggerSleepAction(6.0)
    call Probe_P(Probe_T() + " walker end x=" + Probe_R1(GetUnitX(w)) + " y=" + Probe_R1(GetUnitY(w)) + " v y=" + Probe_R1(GetUnitY(v)))
    call Probe_P("walk end")
endfunction

function Probe_GoldA takes nothing returns nothing
    set probe_golds = probe_golds + 1
    call Probe_P(Probe_T() + " gold event #" + I2S(probe_golds) + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " player=" + I2S(GetPlayerId(GetTriggerPlayer())))
endfunction

function Probe_TimerEv takes nothing returns nothing
    set probe_ticks = probe_ticks + 1
    call Probe_P(Probe_T() + " timer event #" + I2S(probe_ticks))
endfunction

function Probe_TimerEv0 takes nothing returns nothing
    call Probe_P(Probe_T() + " timer event 0 one-shot")
endfunction

function Probe_ExpireEv takes nothing returns nothing
    call Probe_P(Probe_T() + " expire event timer=" + Probe_B(GetExpiredTimer() != null))
endfunction

function Probe_TodEv takes nothing returns nothing
    call Probe_P(Probe_T() + " time of day event tod=" + R2SW(GetFloatGameState(GAME_STATE_TIME_OF_DAY), 1, 2))
endfunction

function Probe_VarEv takes nothing returns nothing
    call Probe_P(Probe_T() + " variable event var=" + I2S(probe_var))
endfunction

function Probe_Events takes nothing returns nothing
    local trigger g = CreateTrigger()
    local trigger t = CreateTrigger()
    local trigger t0 = CreateTrigger()
    local trigger e = CreateTrigger()
    local trigger d = CreateTrigger()
    local trigger vv = CreateTrigger()
    local timer tm = CreateTimer()
    call Probe_P("events begin")
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 400)
    call TriggerRegisterPlayerStateEvent(g, Player(0), PLAYER_STATE_RESOURCE_GOLD, GREATER_THAN_OR_EQUAL, 500.0)
    call TriggerAddAction(g, function Probe_GoldA)
    call TriggerRegisterTimerEvent(t, 0.4, true)
    call TriggerAddAction(t, function Probe_TimerEv)
    call TriggerRegisterTimerEvent(t0, 0.0, false)
    call TriggerAddAction(t0, function Probe_TimerEv0)
    call TriggerRegisterTimerExpireEvent(e, tm)
    call TriggerAddAction(e, function Probe_ExpireEv)
    call TimerStart(tm, 0.7, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 11.0)
    call TriggerRegisterGameStateEvent(d, GAME_STATE_TIME_OF_DAY, EQUAL, 12.0)
    call TriggerAddAction(d, function Probe_TodEv)
    call TriggerRegisterVariableEvent(vv, "probe_var", GREATER_THAN, 5.0)
    call TriggerAddAction(vv, function Probe_VarEv)
    call TriggerSleepAction(0.3)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 450)
    call Probe_P(Probe_T() + " gold set 450 (below)")
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 500)
    call Probe_P(Probe_T() + " gold set 500")
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 600)
    call Probe_P(Probe_T() + " gold set 600 (still above)")
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 600)
    call Probe_P(Probe_T() + " gold set 600 again")
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 100)
    call Probe_P(Probe_T() + " gold set 100")
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 700)
    call Probe_P(Probe_T() + " gold set 700")
    set probe_var = 3
    call Probe_P(Probe_T() + " var 3")
    set probe_var = 9
    call Probe_P(Probe_T() + " var 9")
    call TriggerSleepAction(2.5)
    call Probe_P(Probe_T() + " timer events so far=" + I2S(probe_ticks) + " tod=" + R2SW(GetFloatGameState(GAME_STATE_TIME_OF_DAY), 1, 2))
    call Probe_P("events end")
endfunction

function Probe_F1 takes nothing returns nothing
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-regions-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_End takes nothing returns nothing
    call Probe_P("done S end")
    call PreloadGenEnd("jass-regions.txt")
endfunction

function Probe_StartEvents takes nothing returns nothing
    call ExecuteFunc("Probe_Events")
endfunction

function Probe_Run takes nothing returns nothing
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call ExecuteFunc("Probe_Walk")
    call TimerStart(CreateTimer(), 12.0, false, function Probe_F1)
    call TimerStart(CreateTimer(), 12.2, false, function Probe_StartEvents)
    call TimerStart(CreateTimer(), 17.0, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction
