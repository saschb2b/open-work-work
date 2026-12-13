// Retail 1.29.2 probe (issue #602): what does cancelling a damaged building under construction refund?
// Splice into a copy of a melee map's war3map.j as tools/parity/route_probe.py splices routes.j: these globals before
// endglobals, the functions before main, and main calls Probe_Start() instead of the melee triggers. Measured on
// (4)LostTemple.w3m (Open Work Work with -tft). Player 0 gets a Town Hall and 10000 gold and lumber; eleven Peasants
// each start a building beside them, nine a Barracks (160 gold, 60 lumber, 1500 hit points) and two an Altar of Kings
// (180 gold, 50 lumber, 900 hit points). From 31 s one site is cancelled every 2 s after its case (Probe_Hurt):
// Barracks 0 undamaged, 1 set to half its life (SetWidgetLife), 2-4 hit for 150, 300 and 750 by an enemy unit
// (UnitDamageTarget, chaos and universal: no armor), 5 hit twice for 150, 6 hit for 300 and set back to its life
// before the hit, 7 hit for 900, 8 hit for 100 at 10 s; Altar 0 undamaged, 1 hit for 175. Results:
// CustomMapData/constructrefund.txt, PROBE <t> <what> ... lines: each site's start, its life and max life before and
// after its case, and gold and lumber before the cancel and a second after it.
//
// globals
//     timer probe_clock = null
//     integer probe_tick = 0
//     integer probe_bars = 0
//     integer probe_alts = 0
//     unit array probe_bar
//     unit array probe_alt
//     unit probe_hitter = null
// endglobals

function Probe_Log takes string s returns nothing
    call Preload("PROBE " + I2S(probe_tick) + " " + s)
endfunction

function Probe_Purse takes string what returns nothing
    call Probe_Log(what + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " lumber=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)))
endfunction

function Probe_Life takes unit u, string what returns nothing
    call Probe_Log(what + " life=" + R2S(GetUnitState(u, UNIT_STATE_LIFE)) + " max=" + R2S(GetUnitState(u, UNIT_STATE_MAX_LIFE)))
endfunction

function Probe_Hit takes unit u, real amount returns nothing
    call UnitDamageTarget(probe_hitter, u, amount, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
endfunction

function Probe_Built takes nothing returns nothing
    local unit u = GetConstructingStructure()
    if GetUnitTypeId(u) == 'hbar' then
        set probe_bar[probe_bars] = u
        call Probe_Log("start bar " + I2S(probe_bars) + " x=" + R2S(GetUnitX(u)) + " y=" + R2S(GetUnitY(u)))
        set probe_bars = probe_bars + 1
    else
        set probe_alt[probe_alts] = u
        call Probe_Log("start alt " + I2S(probe_alts) + " x=" + R2S(GetUnitX(u)) + " y=" + R2S(GetUnitY(u)))
        set probe_alts = probe_alts + 1
    endif
    set u = null
endfunction

// Does case k to its site (Barracks 0-8, then Altar 0-1 as 9-10), then cancels it.
function Probe_Cancel takes integer k returns nothing
    local unit u = probe_bar[k]
    local string name = "bar " + I2S(k)
    local real life
    if k >= 9 then
        set u = probe_alt[k - 9]
        set name = "alt " + I2S(k - 9)
    endif
    set life = GetUnitState(u, UNIT_STATE_LIFE)
    call Probe_Purse("before " + name)
    call Probe_Life(u, name + " before")
    if k == 1 then
        call SetWidgetLife(u, life * 0.5)
    elseif k == 2 then
        call Probe_Hit(u, 150.0)
    elseif k == 3 then
        call Probe_Hit(u, 300.0)
    elseif k == 4 then
        call Probe_Hit(u, 750.0)
    elseif k == 5 then
        call Probe_Hit(u, 150.0)
        call Probe_Hit(u, 150.0)
    elseif k == 6 then
        call Probe_Hit(u, 300.0)
        call SetWidgetLife(u, life)
    elseif k == 7 then
        call Probe_Hit(u, 900.0)
    elseif k == 10 then
        call Probe_Hit(u, 175.0)
    endif
    call Probe_Life(u, name + " after")
    if IssueImmediateOrderById(u, 851976) then
        call Probe_Log("cancel " + name + " true")
    else
        call Probe_Log("cancel " + name + " false")
    endif
    set u = null
endfunction

function Probe_Tick takes nothing returns nothing
    local integer k
    set probe_tick = probe_tick + 1
    if probe_tick == 10 then
        call Probe_Purse("started")
        call Probe_Life(probe_bar[8], "bar 8 early")
        call Probe_Hit(probe_bar[8], 100.0)
        call Probe_Life(probe_bar[8], "bar 8 early hit")
    elseif probe_tick >= 31 and probe_tick <= 52 then
        set k = (probe_tick - 31) / 2
        if probe_tick - (probe_tick / 2) * 2 == 1 then
            call Probe_Cancel(k)
        else
            call Probe_Purse("after " + I2S(k))
        endif
    elseif probe_tick == 54 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("constructrefund.txt")
        call PauseTimer(probe_clock)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
    local player p = Player(0)
    local integer i = 0
    local integer kind = 'hbar'
    local real x
    local real y
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if not IsUnitType(u, UNIT_TYPE_STRUCTURE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 10000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 10000)
    call CreateUnit(p, 'htow', -3200.0, -1600.0, 270.0)
    set probe_hitter = CreateUnit(Player(1), 'hfoo', -3600.0, -3800.0, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function Probe_Built)
    loop
        exitwhen i >= 11
        if i >= 9 then
            set kind = 'halt'
        endif
        set x = -3400.0 + 384.0 * ModuloInteger(i, 4)
        set y = -2500.0 - 384.0 * (i / 4)
        set u = CreateUnit(p, 'hpea', x + 192.0, y + 64.0, 270.0)
        if IssueBuildOrderById(u, kind, x, y) then
            call Probe_Log("order " + I2S(i) + " true")
        else
            call Probe_Log("order " + I2S(i) + " false")
        endif
        set i = i + 1
    endloop
    set u = null
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1.0, true, function Probe_Tick)
endfunction
