// When the AI native TownThreatened answers true and how long (#2908): one scripted hit at a time from a paused enemy in
// the far corner, on a computer whose script has no captains first, then makes them as Blizzard's scripts do and leads
// three Footmen. The answer is read 0.3 s after the hit; "until" is the game second it ended in. Hits come half a second
// before an even one, where the script has already looked at them; the one "just before an even second" it has not, and
// its answer is over when it is read. Once the script's own Footman is hit the end varies by 2 s and is not logged.
// Run with: python3 tools/oww.py parity town-threatened --import Scripts/town-threatened.ai=tools/parity/probes/town-threatened.ai
// globals
//     timer tt_clock = null
//     unit tt_farm = null
//     unit tt_farfarm = null
//     unit tt_old = null
//     unit tt_new = null
//     unit tt_peasant = null
//     unit tt_foe = null
//     unit tt_own = null
//     unit tt_ally = null
//     unit tt_creep = null
//     unit tt_passive = null
//     integer tt_n = 0
//     string tt_row = ""
//     boolean tt_was = false
//     boolean tt_ends = true
// endglobals

function TT_Now takes nothing returns boolean
    return GetPlayerName(Player(1)) == "T1"
endfunction

// The end of an answer is logged by the next hit or the poll, whichever comes first.
function TT_Poll takes nothing returns nothing
    if tt_was and not TT_Now() then
        set tt_was = false
        if tt_ends then
            call Preload("PROBE until " + I2S(R2I(TimerGetElapsed(tt_clock))))
        endif
    endif
endfunction

function TT_Read takes nothing returns nothing
    if TT_Now() then
        set tt_was = true
        call Preload("PROBE " + tt_row + " threatened")
    else
        call Preload("PROBE " + tt_row + " no")
    endif
    // The unit hit would set off after the attacker, and its chase is not measured here.
    if tt_new != null then
        call SetUnitPosition(tt_new, GetStartLocationX(1) - 400.0, GetStartLocationY(1) - 500.0)
    endif
endfunction

function TT_Hit takes string s, unit a, unit v, real d, boolean attack returns nothing
    set tt_row = s
    call UnitDamageTarget(a, v, d, attack, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call TimerStart(CreateTimer(), 0.3, false, function TT_Read)
endfunction

function TT_Unit takes integer pl, integer id, real x, real y, boolean hold returns unit
    local unit u = CreateUnit(Player(pl), id, x, y, 270.0)
    if hold then
        call PauseUnit(u, true)
    endif
    return u
endfunction

// The unit hit `along` east of the start, where nothing of the computer's stands nearer than its Farm at 640.
function TT_At takes string s, unit u, real along returns nothing
    call SetUnitX(u, GetStartLocationX(1) + along)
    call SetUnitY(u, GetStartLocationY(1))
    call TT_Hit(s + " " + I2S(R2I(along)), tt_foe, u, 5.0, true)
endfunction

function TT_Army takes nothing returns nothing
    set tt_new = TT_Unit(1, 'hfoo', GetStartLocationX(1) - 400.0, GetStartLocationY(1) - 500.0, false)
    call TT_Unit(1, 'hfoo', GetStartLocationX(1) - 480.0, GetStartLocationY(1) - 500.0, false)
    call TT_Unit(1, 'hfoo', GetStartLocationX(1) - 560.0, GetStartLocationY(1) - 500.0, false)
endfunction

function TT_Next takes nothing returns nothing
    local integer n
    local real next = 4.0
    set tt_n = tt_n + 1
    set n = tt_n
    if n == 1 then
        call TT_Hit("without captains", tt_foe, tt_farm, 5.0, true)
    elseif n == 2 then
        call CommandAI(Player(1), 1, 0)
    elseif n == 3 then
        call TT_Army()
    elseif n == 4 then
        call TT_Hit("farm", tt_foe, tt_farm, 5.0, true)
    elseif n == 5 then
        call TT_Hit("far farm", tt_foe, tt_farfarm, 5.0, true)
        set next = 4.3
    elseif n == 6 then
        call TT_Hit("just before an even second", tt_foe, tt_farm, 5.0, true)
        set next = 3.7
    elseif n == 7 then
        call TT_At("peasant", tt_peasant, 5000.0)
    elseif n == 8 then
        call TT_At("older footman", tt_old, 3000.0)
    elseif n == 9 then
        call TT_Hit("by its own unit", tt_own, tt_farm, 5.0, true)
    elseif n == 10 then
        call TT_Hit("by an ally", tt_ally, tt_farm, 5.0, true)
    elseif n == 11 then
        call TT_Hit("by a creep", tt_creep, tt_farm, 5.0, true)
    elseif n == 12 then
        call TT_Hit("by Neutral Passive", tt_passive, tt_farm, 5.0, true)
    elseif n == 13 then
        call TT_Hit("by no attack", tt_foe, tt_farm, 5.0, false)
    elseif n == 14 then
        set tt_ends = false
        call TT_At("new footman by the peasant", tt_new, 5912.0)
        set next = 8.0
    elseif n == 15 then
        call TT_At("new footman by the peasant", tt_new, 5920.0)
    elseif n == 16 then
        call TT_Hit("lethal", tt_foe, tt_peasant, 5000.0, true)
        set next = 8.0
    elseif n == 17 then
        call TT_At("new footman", tt_new, 5000.0)
    elseif n == 18 then
        call TT_At("new footman", tt_new, 1620.0)
    elseif n == 19 then
        call TT_At("new footman", tt_new, 1605.0)
        set next = 8.0
    elseif n == 20 then
        call TT_Hit("attacker removed at once", tt_foe, tt_farm, 5.0, true)
        set next = 0.4
    elseif n == 21 then
        call RemoveUnit(tt_foe)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("town-threatened.txt")
        return
    endif
    call TimerStart(CreateTimer(), next, false, function TT_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    set tt_clock = CreateTimer()
    call TimerStart(tt_clock, 100000.0, false, null)
    call SetPlayerAllianceStateBJ(Player(1), Player(2), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(2), Player(1), bj_ALLIANCE_ALLIED)
    set tt_farm = TT_Unit(1, 'hhou', x + 640.0, y, false)
    set tt_farfarm = TT_Unit(1, 'hhou', GetStartLocationX(3), GetStartLocationY(3), false)
    set tt_old = TT_Unit(1, 'hfoo', x - 600.0, y, false)
    set tt_own = TT_Unit(1, 'hmtm', x, y - 600.0, true)
    set tt_peasant = TT_Unit(1, 'hpea', x, y + 600.0, true)
    set tt_foe = TT_Unit(0, 'hfoo', GetStartLocationX(0), GetStartLocationY(0), true)
    set tt_ally = TT_Unit(2, 'hfoo', GetStartLocationX(2), GetStartLocationY(2), true)
    set tt_creep = TT_Unit(PLAYER_NEUTRAL_AGGRESSIVE, 'nmrl', 0.0, 0.0, true)
    set tt_passive = TT_Unit(PLAYER_NEUTRAL_PASSIVE, 'nshe', 0.0, 300.0, true)
    call StartMeleeAI(Player(1), "Scripts\\town-threatened.ai")
    call TimerStart(CreateTimer(), 0.02, true, function TT_Poll)
    call TimerStart(CreateTimer(), 3.5, false, function TT_Next)
endfunction
