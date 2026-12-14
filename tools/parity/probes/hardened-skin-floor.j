// Hardened Skin's reduction and floor on raw amounts (#2186). paused-defences.j showed a Footman's 12 left at 3 and its
// 13 at 1 before the attack type, so the floor of 3 is not a plain MAX. This deals attack damage (UnitDamageTarget
// with attack true, ATTACK_TYPE_CHAOS: 1.0 against every armor type, DAMAGE_TYPE_NORMAL) of each amount below to a
// Mountain Giant of player 1, Hardened Skin researched (Assk: 12 off, at least 3), and to one of player 2 without the
// research as a control. Armor 0, 100000 life, topped up after each hit.
// Lines:
//   h <giant> <amount> <damage>   the damage event of one hit
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/hardened-skin-floor.j
// globals
//     unit hsf_src = null
//     unit array hsf_giant
//     string array hsf_name
//     real array hsf_amt
//     integer hsf_n = 0
//     integer hsf_i = 0
//     real hsf_cur = 0.0
//     trigger hsf_hit = null
// endglobals

function HSF_OnHit takes nothing returns nothing
    local unit t = GetTriggerUnit()
    local string n = "skin"
    if t == hsf_giant[1] then
        set n = "plain"
    endif
    call Preload("PROBE h " + n + " " + R2S(hsf_cur) + " " + R2S(GetEventDamage()))
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function HSF_Giant takes integer p, real x returns unit
    local unit u = CreateUnit(Player(p), 'emtg', x, -2500.0, 270.0)
    call UnitRemoveAbility(u, 'Aatk')
    call BlzSetUnitMaxHP(u, 100000)
    call SetUnitState(u, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(u, 0.0)
    call TriggerRegisterUnitEvent(hsf_hit, u, EVENT_UNIT_DAMAGED)
    return u
endfunction

function HSF_Amount takes real a returns nothing
    set hsf_amt[hsf_n] = a
    set hsf_n = hsf_n + 1
endfunction

function HSF_Step takes nothing returns nothing
    if hsf_i >= hsf_n then
        call Preload("PROBE done S end")
        call PreloadGenEnd("hardened-skin-floor.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set hsf_cur = hsf_amt[hsf_i]
    call UnitDamageTarget(hsf_src, hsf_giant[0], hsf_cur, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call UnitDamageTarget(hsf_src, hsf_giant[1], hsf_cur, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    set hsf_i = hsf_i + 1
endfunction

function HSF_Go takes nothing returns nothing
    set hsf_hit = CreateTrigger()
    call TriggerAddAction(hsf_hit, function HSF_OnHit)
    set hsf_src = CreateUnit(Player(0), 'hfoo', -3200.0, -3500.0, 90.0)
    call PauseUnit(hsf_src, true)
    set hsf_giant[0] = HSF_Giant(1, -3200.0)
    set hsf_giant[1] = HSF_Giant(2, -2400.0)
    call HSF_Amount(1.0)
    call HSF_Amount(2.0)
    call HSF_Amount(2.5)
    call HSF_Amount(3.0)
    call HSF_Amount(4.0)
    call HSF_Amount(10.0)
    call HSF_Amount(11.0)
    call HSF_Amount(12.0)
    call HSF_Amount(12.5)
    call HSF_Amount(13.0)
    call HSF_Amount(14.0)
    call HSF_Amount(14.9)
    call HSF_Amount(15.0)
    call HSF_Amount(16.0)
    call HSF_Amount(20.0)
    call HSF_Amount(40.0)
    call TimerStart(CreateTimer(), 0.25, true, function HSF_Step)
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
    call SetPlayerTechResearched(Player(1), 'Rehs', 1)
    call TimerStart(CreateTimer(), 1.0, false, function HSF_Go)
endfunction
