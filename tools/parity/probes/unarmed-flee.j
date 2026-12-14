// What a unit that cannot fight back does when it is hit. Lost Temple's centre creeps are removed first. Player 0
// Footmen without Aatk stand at y=300, each 500 north of an unarmed Player 1 Paladin (Aatk removed too, so nobody
// fights); at 0.5 s each Paladin hits its Footman with UnitDamageTarget for 10: u1 as a spell (attack false), u2 as
// an attack, u3 by a Player 0 Paladin (friendly fire), u4 as an attack by a Paladin of Player 1 standing 150 away.
// Rows every 0.1 s until 4 s: "PROBE t=<ms> u<n>=<distance moved>/<distance to its Paladin>/<order>".
// "PROBE at" gives every Footman's position at the end.
// globals
//     unit array probe_u
//     unit array probe_src
//     real array probe_x
//     real array probe_y
//     integer probe_ms = 0
// endglobals

function Probe_Pair takes integer n, real x, real gap, player srcp returns nothing
    set probe_x[n] = x
    set probe_y[n] = 300.0
    set probe_u[n] = CreateUnit(Player(0), 'hfoo', x, 300.0, 270.0)
    call UnitRemoveAbility(probe_u[n], 'Aatk')
    set probe_src[n] = CreateUnit(srcp, 'Hpal', x, 300.0 - gap, 90.0)
    call UnitRemoveAbility(probe_src[n], 'Aatk')
endfunction

function Probe_Dist takes unit u, real x, real y returns integer
    local real dx = GetUnitX(u) - x
    local real dy = GetUnitY(u) - y
    return R2I(SquareRoot(dx * dx + dy * dy))
endfunction

function Probe_Log takes nothing returns nothing
    local integer n = 1
    local string s = "PROBE t=" + I2S(probe_ms)
    loop
        exitwhen n > 4
        set s = s + " u" + I2S(n) + "=" + I2S(Probe_Dist(probe_u[n], probe_x[n], probe_y[n])) + "/" + I2S(Probe_Dist(probe_u[n], GetUnitX(probe_src[n]), GetUnitY(probe_src[n]))) + "/" + I2S(GetUnitCurrentOrder(probe_u[n]))
        set n = n + 1
    endloop
    call Preload(s)
endfunction

function Probe_Tick takes nothing returns nothing
    local integer n = 1
    set probe_ms = probe_ms + 100
    if probe_ms == 500 then
        call UnitDamageTarget(probe_src[1], probe_u[1], 10.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_MAGIC, WEAPON_TYPE_WHOKNOWS)
        call UnitDamageTarget(probe_src[2], probe_u[2], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call UnitDamageTarget(probe_src[3], probe_u[3], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call UnitDamageTarget(probe_src[4], probe_u[4], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
    call Probe_Log()
    if probe_ms >= 4000 then
        set n = 1
        loop
            exitwhen n > 4
            call Preload("PROBE at u" + I2S(n) + "=" + I2S(R2I(GetUnitX(probe_u[n]))) + "," + I2S(R2I(GetUnitY(probe_u[n]))) + " life " + I2S(R2I(GetUnitState(probe_u[n], UNIT_STATE_LIFE))))
            set n = n + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("unarmed-flee.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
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
    call Probe_Pair(1, -600.0, 500.0, Player(1))
    call Probe_Pair(2, -200.0, 500.0, Player(1))
    call Probe_Pair(3, 200.0, 500.0, Player(0))
    call Probe_Pair(4, 600.0, 150.0, Player(1))
    call TimerStart(CreateTimer(), 0.1, true, function Probe_Tick)
endfunction
