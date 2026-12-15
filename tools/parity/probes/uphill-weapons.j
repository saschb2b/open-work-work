// The high-ground miss of the weapon types #1728 left unmeasured, in 1.29.2 (#2102). Four units of each type on
// cliff level 2 attack paused Footmen of player 1 on level 3 to their north, fog off, for 40 s, beside the same
// pairs on level ground ("flat"):
//   mortar   Mortar Team (artillery)        lizard   Lightning Lizard (msplash)
//   glaive   Glaive Thrower (aline)         huntress Huntress (mbounce), 220 from its target, the others 450
// For Moon Glaive count only hits on the attacker's own target. Half damage on a neighbour is a bounce.
// Targets have armor 0 and 100000 life, topped up after each hit; an area weapon's half-damage miss shows in the
// damage of a hit on its own target. Lines:
//   p <name> <x> <y> <cliff level>          where each unit stands at the start
//   a <t> <attacker> <source level> <target level>    actual levels at the swing
//   h <t> <attacker> <damaged unit> <damage>
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/uphill-weapons.j
// globals
//     unit array uhw_att
//     string array uhw_name
//     integer uhw_n = 0
//     unit array uhw_tgt
//     string array uhw_tname
//     integer uhw_tn = 0
//     timer uhw_clock = null
//     trigger uhw_hit = null
// endglobals

function UHW_Idx takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= uhw_n
        if uhw_att[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function UHW_TName takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= uhw_tn
        if uhw_tgt[i] == u then
            return uhw_tname[i]
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function UHW_OnHit takes nothing returns nothing
    local integer i = UHW_Idx(GetEventDamageSource())
    local unit t = GetTriggerUnit()
    if i >= 0 then
        call Preload("PROBE h " + R2S(TimerGetElapsed(uhw_clock)) + " " + uhw_name[i] + " " + UHW_TName(t) + " " + R2S(GetEventDamage()))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function UHW_OnSwing takes nothing returns nothing
    local integer i = UHW_Idx(GetAttacker())
    if i >= 0 then
        call Preload("PROBE a " + R2S(TimerGetElapsed(uhw_clock)) + " " + uhw_name[i] + " " + I2S(GetTerrainCliffLevel(GetUnitX(GetAttacker()), GetUnitY(GetAttacker()))) + " " + I2S(GetTerrainCliffLevel(GetUnitX(GetTriggerUnit()), GetUnitY(GetTriggerUnit()))))
    endif
endfunction

function UHW_Where takes unit u, string name returns nothing
    call Preload("PROBE p " + name + " " + I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u))) + " " + I2S(GetTerrainCliffLevel(GetUnitX(u), GetUnitY(u))))
endfunction

function UHW_Tgt takes real x, real y, string name returns unit
    local unit u = CreateUnit(Player(1), 'hfoo', x, y, 90.0)
    call PauseUnit(u, true)
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(u, 0.0)
    call TriggerRegisterUnitEvent(uhw_hit, u, EVENT_UNIT_DAMAGED)
    set uhw_tgt[uhw_tn] = u
    set uhw_tname[uhw_tn] = name
    set uhw_tn = uhw_tn + 1
    return u
endfunction

// An attacker of `id` at (x, y) ordered to attack a target `dist` north of it.
function UHW_Pair takes integer id, real x, real y, real dist, string name returns nothing
    local unit t = UHW_Tgt(x, y + dist, name + "-t")
    local unit a = CreateUnit(Player(0), id, x, y, 90.0)
    if id == 'esen' then
        // CreateUnit can snap both onto the same plateau. Keep the pair within the Huntress's 225 range.
        call SetUnitPathing(a, false)
        call SetUnitX(a, x)
        call SetUnitY(a, y)
        call SetUnitX(t, x)
        call SetUnitY(t, y + dist)
    endif
    call UHW_Where(t, name + "-t")
    set uhw_att[uhw_n] = a
    set uhw_name[uhw_n] = name
    set uhw_n = uhw_n + 1
    call UHW_Where(a, name)
    call IssueTargetOrder(a, "attack", t)
    set t = null
    set a = null
endfunction

function UHW_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("uphill-weapons.txt")
endfunction

// One weapon type: four attackers uphill at x0, x0 + 100, ... and four on level ground at fx0, fx0 + 130, ...
function UHW_Type takes integer id, string name, real dist, real x0, real fx0 returns nothing
    local integer k = 0
    loop
        exitwhen k >= 4
        if id == 'esen' then
            call UHW_Pair(id, x0 + 150.0 * k, -2180.0, dist, "up-" + name + I2S(k))
        else
            call UHW_Pair(id, x0 + 100.0 * k, -2250.0, dist, "up-" + name + I2S(k))
        endif
        call UHW_Pair(id, fx0 + 130.0 * k, -2500.0, dist, "flat-" + name + I2S(k))
        set k = k + 1
    endloop
endfunction

function UHW_Go takes nothing returns nothing
    local trigger tr = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(tr, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function UHW_OnSwing)
    set uhw_hit = CreateTrigger()
    call TriggerAddAction(uhw_hit, function UHW_OnHit)
    set uhw_clock = CreateTimer()
    call TimerStart(uhw_clock, 1000.0, false, null)
    // Uphill: shooters on level 2 below y -1800, their targets on level 3 at y -1800, as combat-attacks-2.j's.
    call UHW_Type('hmtm', "mortar", 450.0, -2000.0, -4400.0)
    call UHW_Type('nltl', "lizard", 450.0, -1600.0, -3800.0)
    call UHW_Type('ebal', "glaive", 450.0, -1200.0, -3200.0)
    call UHW_Type('esen', "huntress", 220.0, -800.0, -2600.0)
    call TimerStart(CreateTimer(), 40.0, false, function UHW_End)
    set tr = null
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function UHW_Go)
endfunction
