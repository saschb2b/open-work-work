// #1719: a unit given Cargo Hold (Orc Burrow), UnitAddAbility(u, 'Abun'). Lost Temple's centre creeps removed, at
// night. Three Player 0 Footmen with Abun, each beside its own Player 1 Footman (paused, Aatk removed, so only the
// subject can hurt it): c is hit once for 10 by its Player 1 Footman at 1 s (UnitDamageTarget, attack true); h is put
// on Hold Position at 1 s, its Player 1 Footman 90 away; g is ordered to attack its Player 1 Footman at 1 s (the
// answer is logged). "PROBE api" gives the Aatk and Abun levels after the add; rows every 0.5 s until 5 s give each
// subject's offset from where it started, its order, and its Player 1 Footman's life.
// globals
//     unit array probe_s
//     unit array probe_t
//     real array probe_x
//     real array probe_y
//     integer probe_ms = 0
// endglobals

function Probe_Log takes nothing returns nothing
    local integer n = 0
    local string s = "PROBE t=" + I2S(probe_ms)
    loop
        exitwhen n >= 3
        set s = s + " " + SubString("chg", n, n + 1) + "=" + I2S(R2I(GetUnitX(probe_s[n]) - probe_x[n])) + "," + I2S(R2I(GetUnitY(probe_s[n]) - probe_y[n])) + "/" + I2S(GetUnitCurrentOrder(probe_s[n])) + "/" + I2S(R2I(GetUnitState(probe_t[n], UNIT_STATE_LIFE)))
        set n = n + 1
    endloop
    call Preload(s)
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_ms = probe_ms + 500
    if probe_ms == 1000 then
        call UnitDamageTarget(probe_t[0], probe_s[0], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call IssueImmediateOrder(probe_s[1], "holdposition")
        call Preload("PROBE api attack-order g=" + I2S(IntegerTertiaryOp(IssueTargetOrder(probe_s[2], "attack", probe_t[2]), 1, 0)))
    endif
    call Probe_Log()
    if probe_ms >= 5000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("abun-disarm.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Case takes integer k, real x, real y, real d returns nothing
    set probe_x[k] = x
    set probe_y[k] = y
    set probe_s[k] = CreateUnit(Player(0), 'hfoo', x, y, 0.0)
    call UnitAddAbility(probe_s[k], 'Abun')
    set probe_t[k] = CreateUnit(Player(1), 'hfoo', x + d, y, 180.0)
    call UnitRemoveAbility(probe_t[k], 'Aatk')
    call PauseUnit(probe_t[k], true)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 1500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0.0)
    call SetTimeOfDayScale(0.0)
    call Probe_Case(0, -700.0, 300.0, 300.0)
    call Probe_Case(1, -100.0, 300.0, 90.0)
    call Probe_Case(2, 500.0, 300.0, 200.0)
    call Preload("PROBE api c Aatk=" + I2S(GetUnitAbilityLevel(probe_s[0], 'Aatk')) + " Abun=" + I2S(GetUnitAbilityLevel(probe_s[0], 'Abun')))
    call TimerStart(CreateTimer(), 0.5, true, function Probe_Tick)
endfunction
