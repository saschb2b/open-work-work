// UnitRemoveAbility(u, 'Aatk') and UnitAddAbility(u, 'Aatk'). Lost Temple's centre creeps are removed first. Pairs of
// Footmen 100 apart, Player 0 west of Player 1: a (armed) and b (Aatk removed) as a control; c and d both disarmed;
// e (disarmed, then Aatk added back at 1 s) and f (disarmed). "PROBE api ..." gives GetUnitAbilityLevel before and
// after each call, the calls' answers and IssueTargetOrder "attack" answers; rows every 0.5 s until 4 s give every
// Footman's life and order.
// globals
//     unit array probe_u
//     integer probe_ms = 0
// endglobals

function Probe_Disarm takes unit u returns string
    local integer before = GetUnitAbilityLevel(u, 'Aatk')
    local boolean ok = UnitRemoveAbility(u, 'Aatk')
    return I2S(before) + (">" + I2S(GetUnitAbilityLevel(u, 'Aatk')) + ":" + I2S(IntegerTertiaryOp(ok, 1, 0)))
endfunction

function Probe_Log takes nothing returns nothing
    local integer n = 0
    local string s = "PROBE t=" + I2S(probe_ms)
    loop
        exitwhen n >= 6
        set s = s + " " + SubString("abcdef", n, n + 1) + "=" + I2S(R2I(GetUnitState(probe_u[n], UNIT_STATE_LIFE))) + "/" + I2S(GetUnitCurrentOrder(probe_u[n]))
        set n = n + 1
    endloop
    call Preload(s)
endfunction

function Probe_Tick takes nothing returns nothing
    local boolean ok
    set probe_ms = probe_ms + 500
    if probe_ms == 1000 then
        set ok = UnitAddAbility(probe_u[4], 'Aatk')
        call Preload("PROBE api add e=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " level " + I2S(GetUnitAbilityLevel(probe_u[4], 'Aatk')) + " attack-order " + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_u[4], "attack", probe_u[5]), 1, 0)))
    endif
    call Probe_Log()
    if probe_ms >= 4000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("remove-attack.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local string s
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 1200.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    set probe_u[0] = CreateUnit(Player(0), 'hfoo', -650.0, 300.0, 0.0)
    set probe_u[1] = CreateUnit(Player(1), 'hfoo', -550.0, 300.0, 180.0)
    set probe_u[2] = CreateUnit(Player(0), 'hfoo', -50.0, 300.0, 0.0)
    set probe_u[3] = CreateUnit(Player(1), 'hfoo', 50.0, 300.0, 180.0)
    set probe_u[4] = CreateUnit(Player(0), 'hfoo', 550.0, 300.0, 0.0)
    set probe_u[5] = CreateUnit(Player(1), 'hfoo', 650.0, 300.0, 180.0)
    set s = "PROBE api a-level " + I2S(GetUnitAbilityLevel(probe_u[0], 'Aatk')) + " remove b=" + Probe_Disarm(probe_u[1])
    set s = s + " c=" + Probe_Disarm(probe_u[2]) + " d=" + Probe_Disarm(probe_u[3]) + " e=" + Probe_Disarm(probe_u[4]) + " f=" + Probe_Disarm(probe_u[5])
    call Preload(s + " again b=" + I2S(IntegerTertiaryOp(UnitRemoveAbility(probe_u[1], 'Aatk'), 1, 0)))
    call Preload("PROBE api attack-order c=" + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_u[2], "attack", probe_u[3]), 1, 0)) + " a=" + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_u[0], "attack", probe_u[1]), 1, 0)))
    call TimerStart(CreateTimer(), 0.5, true, function Probe_Tick)
endfunction
