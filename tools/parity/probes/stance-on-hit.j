// PROBE (#3234): when a unit that no user plays puts its Defend ('Adef') or Magic Defense ('Amdf') up because it is hit.
// Every unit is hit once at 1 s by UnitDamageTarget from a paused Footman, for 100 of one attack type (t0 spells, t1 melee,
// t2 pierce, t3 siege, t4 magic, t5 chaos, t6 hero; DAMAGE_TYPE_NORMAL, no attack), or it gets a real attacker or a bolt.
// Rows: the owner (p1 the computer's, p0 the user's, ph Neutral Hostile, pp Neutral Passive), the unit, the hit, then the
// damage of the first event, the speed right after the call and the orders (time=order) and speeds (time~speed) after it.
// A Footman walks 270 and 188 with Defend up, a Knight 350 and 234 with Magic Defense up.
// Run: tools/oww.py parity stance-on-hit --ensure --timeout 200 --stock <flat map>
//
// globals
//     timer soh_clock = null
//     unit array soh_u
//     string array soh_name
//     string array soh_log
//     integer array soh_kind
//     real array soh_hurt
//     real array soh_speed
//     unit soh_foe = null
//     integer soh_n = 0
// endglobals

function SOH_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SOH_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SOH_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("stance-on-hit.txt")
endfunction

function SOH_Time takes nothing returns string
    return R2SW(TimerGetElapsed(soh_clock), 1, 1)
endfunction

function SOH_Order takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    local string o = OrderId2String(GetIssuedOrderId())
    if i > 0 and StringLength(soh_log[i]) < 120 then
        set soh_log[i] = soh_log[i] + " " + SOH_Time() + "=" + o
    endif
endfunction

function SOH_Hurt takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 and soh_hurt[i] < 0.0 then
        set soh_hurt[i] = GetEventDamage()
        set soh_log[i] = soh_log[i] + " " + SOH_Time() + "!" + I2S(R2I(GetUnitMoveSpeed(soh_u[i]) + 0.5))
    endif
endfunction

function SOH_Put takes integer owner, integer id, integer kind, string what returns integer
    local trigger t = CreateTrigger()
    local string who = "p" + I2S(owner)
    set soh_n = soh_n + 1
    if owner == PLAYER_NEUTRAL_AGGRESSIVE then
        set who = "ph"
    elseif owner == PLAYER_NEUTRAL_PASSIVE then
        set who = "pp"
    endif
    set soh_u[soh_n] = CreateUnit(Player(owner), id, -2500.0 + 400.0 * ModuloInteger(soh_n, 13), -2200.0 + 600.0 * (soh_n / 13), 270.0)
    if id == 'hkni' then
        call UnitAddAbility(soh_u[soh_n], 'Amdf')
        set who = who + " knight "
    else
        set who = who + " footman "
    endif
    call SetWidgetLife(soh_u[soh_n], GetUnitState(soh_u[soh_n], UNIT_STATE_MAX_LIFE))
    call SetUnitUserData(soh_u[soh_n], soh_n)
    call TriggerRegisterUnitEvent(t, soh_u[soh_n], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function SOH_Hurt)
    set soh_kind[soh_n] = kind
    set soh_name[soh_n] = who + what
    set soh_hurt[soh_n] = -1.0
    set soh_log[soh_n] = ""
    set soh_speed[soh_n] = 0.0
    return soh_n
endfunction

function SOH_Look takes nothing returns nothing
    local integer i = 1
    local real s
    loop
        exitwhen i > soh_n
        set s = GetUnitMoveSpeed(soh_u[i])
        if s != soh_speed[i] and StringLength(soh_log[i]) < 120 then
            set soh_log[i] = soh_log[i] + " " + SOH_Time() + "~" + I2S(R2I(s + 0.5))
        endif
        set soh_speed[i] = s
        set i = i + 1
    endloop
endfunction

function SOH_Rows takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > soh_n
        call Preload("PROBE " + soh_name[i] + " | " + R2SW(soh_hurt[i], 1, 2) + " |" + soh_log[i])
        set i = i + 1
    endloop
    call SOH_End()
endfunction

function SOH_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(soh_clock, 100.0, false, null)
    loop
        exitwhen i > soh_n
        if soh_kind[i] >= 0 then
            call UnitDamageTarget(soh_foe, soh_u[i], 100.0, false, false, ConvertAttackType(soh_kind[i]), DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
            set soh_log[i] = soh_log[i] + " after " + I2S(R2I(GetUnitMoveSpeed(soh_u[i]) + 0.5))
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.1, true, function SOH_Look)
    call TimerStart(CreateTimer(), 20.0, false, function SOH_Rows)
endfunction

function SOH_Attacker takes integer id, integer i returns nothing
    local unit a = CreateUnit(Player(0), id, GetUnitX(soh_u[i]), GetUnitY(soh_u[i]) - 120.0, 90.0)
    if id == 'Hmkg' then
        call SelectHeroSkill(a, 'AHtb')
        call IssueTargetOrder(a, "thunderbolt", soh_u[i])
    else
        call IssueTargetOrder(a, "attack", soh_u[i])
    endif
endfunction

function SOH_Fight takes nothing returns nothing
    call SOH_Attacker('hfoo', SOH_Put(1, 'hfoo', -1, "a footman attacks"))
    call SOH_Attacker('hrif', SOH_Put(1, 'hfoo', -1, "a rifleman attacks"))
    call SOH_Attacker('hsor', SOH_Put(1, 'hkni', -1, "a sorceress attacks"))
    call SOH_Attacker('hfoo', SOH_Put(1, 'hkni', -1, "a footman attacks"))
    call SOH_Attacker('Hmkg', SOH_Put(1, 'hkni', -1, "a storm bolt"))
    call SOH_Attacker('hrif', SOH_Put(PLAYER_NEUTRAL_AGGRESSIVE, 'hfoo', -1, "a rifleman attacks"))
    call SOH_Attacker('hsor', SOH_Put(PLAYER_NEUTRAL_AGGRESSIVE, 'hkni', -1, "a sorceress attacks"))
    call SOH_Go()
endfunction

function SOH_Hear takes integer p returns nothing
    local trigger t = CreateTrigger()
    call SetPlayerTechResearched(Player(p), 'Rhde', 1)
    call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function SOH_Order)
endfunction

function SOH_Run takes nothing returns nothing
    local integer i = 0
    set soh_clock = CreateTimer()
    call SOH_Hear(0)
    call SOH_Hear(1)
    call SOH_Hear(PLAYER_NEUTRAL_AGGRESSIVE)
    call SOH_Hear(PLAYER_NEUTRAL_PASSIVE)
    set soh_foe = CreateUnit(Player(0), 'hfoo', 2600.0, 2600.0, 0.0)
    call PauseUnit(soh_foe, true)
    loop
        exitwhen i > 6
        call SOH_Put(1, 'hfoo', i, "t" + I2S(i))
        call SOH_Put(1, 'hkni', i, "t" + I2S(i))
        set i = i + 1
    endloop
    call SOH_Put(1, 'hfoo', -1, "unhurt")
    call SOH_Put(0, 'hfoo', 2, "t2")
    call SOH_Put(0, 'hkni', 0, "t0")
    call SOH_Put(PLAYER_NEUTRAL_AGGRESSIVE, 'hfoo', 2, "t2")
    call SOH_Put(PLAYER_NEUTRAL_AGGRESSIVE, 'hfoo', 1, "t1")
    call SOH_Put(PLAYER_NEUTRAL_AGGRESSIVE, 'hkni', 0, "t0")
    call SOH_Put(PLAYER_NEUTRAL_PASSIVE, 'hfoo', 2, "t2")
    call SOH_Put(PLAYER_NEUTRAL_PASSIVE, 'hkni', 0, "t0")
    call TimerStart(CreateTimer(), 0.5, false, function SOH_Fight)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SOH_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SOH_Run)
endfunction
