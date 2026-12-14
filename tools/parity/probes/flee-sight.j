// #1580: which far attackers a unit runs from. Lost Temple's centre creeps are removed first; the Footman sees 800
// at night, 1400 by day. Player 0 Footmen without Aatk at y=0, unarmed Player 1 Footmen straight south. At 0.5 s
// (night, time of day 0): n1 hit from 750, n2 from 850, n3 from 950 with a fog modifier making the attacker
// visible to Player 0. At 4 s the time of day is set to 12; at 4.5 s d1 is hit from 900 and d2 from 1500. Every hit
// is 10 (UnitDamageTarget, attack true). Rows every 0.5 s until 8 s: "PROBE t=<ms> <name>=<distance moved>/<order>".
// globals
//     unit array probe_s
//     unit array probe_a
//     real array probe_x
//     integer probe_ms = 0
// endglobals

function Probe_Pair takes integer n, real x, real gap returns nothing
    set probe_x[n] = x
    set probe_s[n] = CreateUnit(Player(0), 'hfoo', x, 0.0, 270.0)
    call UnitRemoveAbility(probe_s[n], 'Aatk')
    set probe_a[n] = CreateUnit(Player(1), 'hfoo', x, -gap, 90.0)
    call UnitRemoveAbility(probe_a[n], 'Aatk')
endfunction

function Probe_Hit takes integer n returns nothing
    call UnitDamageTarget(probe_a[n], probe_s[n], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
endfunction

function Probe_Moved takes integer n returns string
    local real dx = GetUnitX(probe_s[n]) - probe_x[n]
    local real dy = GetUnitY(probe_s[n])
    return I2S(R2I(SquareRoot(dx * dx + dy * dy))) + "/" + I2S(GetUnitCurrentOrder(probe_s[n]))
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_ms = probe_ms + 500
    if probe_ms == 500 then
        call Probe_Hit(1)
        call Probe_Hit(2)
        call Probe_Hit(3)
    elseif probe_ms == 4000 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    elseif probe_ms == 4500 then
        call Probe_Hit(4)
        call Probe_Hit(5)
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " n1=" + Probe_Moved(1) + " n2=" + Probe_Moved(2) + " n3=" + Probe_Moved(3) + " d1=" + Probe_Moved(4) + " d2=" + Probe_Moved(5))
    if probe_ms >= 8000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("flee-sight.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2500.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    call Probe_Pair(1, -1200.0, 750.0)
    call Probe_Pair(2, -600.0, 850.0)
    call Probe_Pair(3, 0.0, 950.0)
    call Probe_Pair(4, 600.0, 900.0)
    call Probe_Pair(5, 1200.0, 1500.0)
    call FogModifierStart(CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, -950.0, 200.0, true, false))
    call TimerStart(CreateTimer(), 0.5, true, function Probe_Tick)
endfunction
