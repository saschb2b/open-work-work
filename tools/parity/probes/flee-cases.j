// #1580: which units run and how far. Lost Temple's centre creeps are removed first. Player 0 subjects without Aatk at
// y=0, unarmed Player 1 Footmen 300 straight south; each subject is hit once for 10 at 0.5 s (UnitDamageTarget, attack
// true). k: a Knight (speed 350); m: a Footman ordered at 0.25 s to move 1000 east; h: a Footman on Hold Position;
// f: a plain Footman. Rows every 0.25 s until 4 s: "PROBE t=<ms> <name>=<x>,<y>/<order>".
// globals
//     unit array probe_s
//     unit array probe_a
//     integer probe_ms = 0
// endglobals

function Probe_Pair takes integer n, real x, integer subject returns nothing
    set probe_s[n] = CreateUnit(Player(0), subject, x, 0.0, 270.0)
    call UnitRemoveAbility(probe_s[n], 'Aatk')
    set probe_a[n] = CreateUnit(Player(1), 'hfoo', x, -300.0, 90.0)
    call UnitRemoveAbility(probe_a[n], 'Aatk')
endfunction

function Probe_At takes integer n returns string
    return I2S(R2I(GetUnitX(probe_s[n]))) + "," + I2S(R2I(GetUnitY(probe_s[n]))) + "/" + I2S(GetUnitCurrentOrder(probe_s[n]))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer n = 1
    set probe_ms = probe_ms + 250
    if probe_ms == 250 then
        call IssuePointOrder(probe_s[2], "move", GetUnitX(probe_s[2]) + 1000.0, 0.0)
        call IssueImmediateOrder(probe_s[3], "holdposition")
    elseif probe_ms == 500 then
        loop
            exitwhen n > 4
            call UnitDamageTarget(probe_a[n], probe_s[n], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
            set n = n + 1
        endloop
    endif
    call Preload("PROBE t=" + I2S(probe_ms) + " k=" + Probe_At(1) + " m=" + Probe_At(2) + " h=" + Probe_At(3) + " f=" + Probe_At(4))
    if probe_ms >= 4000 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("flee-cases.txt")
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
    call Probe_Pair(1, -1200.0, 'hkni')
    call Probe_Pair(2, -800.0, 'hfoo')
    call Probe_Pair(3, 600.0, 'hfoo')
    call Probe_Pair(4, 1200.0, 'hfoo')
    call TimerStart(CreateTimer(), 0.25, true, function Probe_Tick)
endfunction
