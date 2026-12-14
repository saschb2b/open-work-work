// #1580: how far a unit that cannot fight back runs from the enemy that hits it. Lost Temple's centre creeps are
// removed first. Player 0 subjects at y=0, each with an unarmed Player 1 attacker straight south: s1..s4 Footmen
// without Aatk, attackers 100, 300, 500 and 700 away; s5 a Footman and s6 a Knight without Aatk and without an
// attacker, each ordered at 0.5 s to move 300 north (where a plain move ends); s7 a Paladin without Aatk, attacker 300
// away; s8 an armed Footman hit by an unarmed Gryphon Rider (a flyer it cannot target) 300 away, 1000 from the rest
// so no call for help reaches it. At 0.5 s every attacker hits its subject once for 10 (UnitDamageTarget, attack
// true). Rows every 0.25 s until 8 s: "PROBE t=<ms> s<n>=<distance moved>/<distance to its attacker>/<order>"; "PROBE
// at" rows give every subject's end position.
// globals
//     unit array probe_s
//     unit array probe_a
//     real array probe_x
//     integer probe_ms = 0
// endglobals

function Probe_Pair takes integer n, real x, real gap, integer subject, integer attacker, boolean disarm returns nothing
    set probe_x[n] = x
    set probe_s[n] = CreateUnit(Player(0), subject, x, 0.0, 270.0)
    if disarm then
        call UnitRemoveAbility(probe_s[n], 'Aatk')
    endif
    set probe_a[n] = CreateUnit(Player(1), attacker, x, -gap, 90.0)
    call UnitRemoveAbility(probe_a[n], 'Aatk')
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
        exitwhen n > 8
        set s = s + " s" + I2S(n) + "=" + I2S(Probe_Dist(probe_s[n], probe_x[n], 0.0)) + "/" + I2S(Probe_Dist(probe_s[n], GetUnitX(probe_a[n]), GetUnitY(probe_a[n]))) + "/" + I2S(GetUnitCurrentOrder(probe_s[n]))
        set n = n + 1
    endloop
    call Preload(s)
endfunction

function Probe_Tick takes nothing returns nothing
    local integer n = 1
    set probe_ms = probe_ms + 250
    if probe_ms == 500 then
        loop
            exitwhen n > 8
            if n == 5 or n == 6 then
                call IssuePointOrder(probe_s[n], "move", probe_x[n], 300.0)
            else
                call UnitDamageTarget(probe_a[n], probe_s[n], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
            endif
            set n = n + 1
        endloop
    endif
    call Probe_Log()
    if probe_ms >= 8000 then
        set n = 1
        loop
            exitwhen n > 8
            call Preload("PROBE at s" + I2S(n) + "=" + I2S(R2I(GetUnitX(probe_s[n]))) + "," + I2S(R2I(GetUnitY(probe_s[n]))))
            set n = n + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("flee-distance.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 2000.0, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    call Probe_Pair(1, -1600.0, 100.0, 'hfoo', 'hfoo', true)
    call Probe_Pair(2, -1200.0, 300.0, 'hfoo', 'hfoo', true)
    call Probe_Pair(3, -800.0, 500.0, 'hfoo', 'hfoo', true)
    call Probe_Pair(4, -400.0, 700.0, 'hfoo', 'hfoo', true)
    call Probe_Pair(5, 800.0, 1500.0, 'hfoo', 'hfoo', true)
    call Probe_Pair(6, 1200.0, 1500.0, 'hkni', 'hfoo', true)
    call Probe_Pair(7, 400.0, 300.0, 'Hpal', 'hfoo', true)
    call Probe_Pair(8, 2400.0, 300.0, 'hfoo', 'hgry', false)
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction
