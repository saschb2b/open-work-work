// #1546: whom Lightning Shield damages, how far and how often. Lost Temple's centre creeps sleep (time of day 0, the
// melee triggers are gone); one Gnoll Assassin sleeps at (121, -44). A Paladin of Player 0 uses a Wand of Lightning
// Shield (wlsd, AIls: Area1 160, DataA1 20) at 0.5 s on a Player 0 Footman 100 east of that Gnoll. Around the carrier:
// Player 0 Footmen at 150, 175, 190, 205 and 220, a Player 1 Footman at 120 and a new, awake Neutral Hostile Gnoll
// Assassin at 130, both without Aatk. Rows every 0.1 s until 3 s: "PROBE t=<ms> c=<carrier> p=<Paladin> a=<sleeping
// Gnoll> f<distance>=<life> ... e=<Player 1 Footman> n=<new Gnoll>", a trailing z when a Gnoll sleeps; "PROBE at"
// rows give each unit's distance from the carrier before the cast and at the end.
// globals
//     unit probe_carrier = null
//     unit probe_pal = null
//     unit probe_gnoll = null
//     unit probe_enemy = null
//     unit probe_new = null
//     unit array probe_v
//     integer array probe_d
//     integer probe_n = 0
//     integer probe_ms = 400
// endglobals

function Probe_Unit takes player p, integer id, integer d, real angle returns unit
    local real x = GetUnitX(probe_carrier) + d * Cos(angle * bj_DEGTORAD)
    local real y = GetUnitY(probe_carrier) + d * Sin(angle * bj_DEGTORAD)
    return CreateUnit(p, id, x, y, 0.0)
endfunction

function Probe_Victim takes integer d, real angle returns nothing
    set probe_v[probe_n] = Probe_Unit(Player(0), 'hfoo', d, angle)
    set probe_d[probe_n] = d
    set probe_n = probe_n + 1
endfunction

function Probe_Life takes unit u returns string
    local string s = I2S(R2I(GetUnitState(u, UNIT_STATE_LIFE)))
    if UnitIsSleeping(u) then
        set s = s + "z"
    endif
    return s
endfunction

function Probe_Dist takes unit u returns string
    local real dx = GetUnitX(u) - GetUnitX(probe_carrier)
    local real dy = GetUnitY(u) - GetUnitY(probe_carrier)
    return I2S(R2I(SquareRoot(dx * dx + dy * dy)))
endfunction

function Probe_At takes nothing returns nothing
    local integer n = 0
    local string s = "PROBE at t=" + I2S(probe_ms) + " c=" + I2S(R2I(GetUnitX(probe_carrier))) + "," + I2S(R2I(GetUnitY(probe_carrier))) + " p=" + Probe_Dist(probe_pal) + " a=" + Probe_Dist(probe_gnoll)
    loop
        exitwhen n >= probe_n
        set s = s + " f" + I2S(probe_d[n]) + "=" + Probe_Dist(probe_v[n])
        set n = n + 1
    endloop
    call Preload(s + " e=" + Probe_Dist(probe_enemy) + " n=" + Probe_Dist(probe_new))
endfunction

function Probe_Log takes nothing returns nothing
    local integer n = 0
    local string s = "PROBE t=" + I2S(probe_ms) + " c=" + Probe_Life(probe_carrier) + " p=" + Probe_Life(probe_pal) + " a=" + Probe_Life(probe_gnoll)
    loop
        exitwhen n >= probe_n
        set s = s + " f" + I2S(probe_d[n]) + "=" + Probe_Life(probe_v[n])
        set n = n + 1
    endloop
    call Preload(s + " e=" + Probe_Life(probe_enemy) + " n=" + Probe_Life(probe_new))
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_ms = probe_ms + 100
    call Probe_Log()
    if probe_ms == 500 then
        call Probe_At()
        if not UnitUseItemTarget(probe_pal, UnitItemInSlot(probe_pal, 0), probe_carrier) then
            call Preload("PROBE cast refused")
        endif
    elseif probe_ms >= 3000 then
        call Probe_At()
        call Preload("PROBE done S end")
        call PreloadGenEnd("lightning-shield.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRange(g, 121.0, -44.0, 32.0, null)
    set probe_gnoll = FirstOfGroup(g)
    call DestroyGroup(g)
    set probe_carrier = CreateUnit(Player(0), 'hfoo', GetUnitX(probe_gnoll) + 100.0, GetUnitY(probe_gnoll), 0.0)
    set probe_pal = Probe_Unit(Player(0), 'Hpal', 360, 270.0)
    call UnitAddItemById(probe_pal, 'wlsd')
    call Probe_Victim(150, 0.0)
    call Probe_Victim(175, 40.0)
    call Probe_Victim(190, -40.0)
    call Probe_Victim(205, 80.0)
    call Probe_Victim(220, -80.0)
    set probe_enemy = Probe_Unit(Player(1), 'hfoo', 120, 120.0)
    call UnitRemoveAbility(probe_enemy, 'Aatk')
    set probe_new = Probe_Unit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngna', 130, 250.0)
    call UnitRemoveAbility(probe_new, 'Aatk')
    call TimerStart(CreateTimer(), 0.1, true, function Probe_Tick)
endfunction
