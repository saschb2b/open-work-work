//===========================================================================
// PROBE: Defend, Hardened Skin and Anti-magic Shell against real attacks and a real spell (unit-damage-abilities.j
// does the same through UnitDamageTarget). Victims of player 0 (5000 life) or player 2 (no research); attackers of
// player 1, all with acquisition range 0, ordered to attack at 2 s for 15 s: an Archer at a Footman with Defend on
// and one at a plain Footman; a Footman at a Mountain Giant with Hardened Skin (player 0) and one at a Giant without
// (player 2). At 1 s a Banshee shields a Footman with Anti-magic Shell; at 3 s a level-1 Mountain King of player 1
// Storm Bolts it, and another one a plain Footman. Logged per victim: hits and the damage the damage events report,
// and the life lost, at 17 s; each Storm Bolt's damage event. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/unit-damage-attacks.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array uk_v
//     unit array uk_a
//     string array uk_name
//     integer array uk_hits
//     real array uk_dmg
//     integer uk_n = 0
//     integer uk_tick = 0
//     unit uk_ban = null
//     unit uk_ams = null
//     unit uk_mk1 = null
//     unit uk_mk2 = null
//     unit uk_plain = null
// endglobals
//===========================================================================
function UK_Hit takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= uk_n
        if uk_v[i] == GetTriggerUnit() then
            set uk_hits[i] = uk_hits[i] + 1
            set uk_dmg[i] = uk_dmg[i] + GetEventDamage()
            if uk_a[i] == null then
                call Preload("PROBE " + uk_name[i] + " t=" + I2S(uk_tick) + " event=" + R2SW(GetEventDamage(), 1, 1))
            endif
        endif
        set i = i + 1
    endloop
endfunction

function UK_Add takes string name, integer p, integer vt, integer at returns unit
    local integer i = uk_n
    local real x = -3000.0 + I2R(i) * 800.0
    local trigger t = CreateTrigger()
    set uk_v[i] = CreateUnit(Player(p), vt, x, -2000.0, 90.0)
    call SetUnitAcquireRange(uk_v[i], 0.0)
    call BlzSetUnitMaxHP(uk_v[i], 5000)
    call SetWidgetLife(uk_v[i], 5000.0)
    if at != 0 then
        set uk_a[i] = CreateUnit(Player(1), at, x, -1700.0, 270.0)
        call SetUnitAcquireRange(uk_a[i], 0.0)
    endif
    set uk_name[i] = name
    set uk_hits[i] = 0
    set uk_dmg[i] = 0.0
    call TriggerRegisterUnitEvent(t, uk_v[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function UK_Hit)
    set uk_n = uk_n + 1
    set t = null
    return uk_v[i]
endfunction

function UK_Tick takes nothing returns nothing
    local integer i = 0
    set uk_tick = uk_tick + 1
    if uk_tick == 10 then
        call IssueImmediateOrder(uk_v[0], "defend")
        call IssueTargetOrder(uk_ban, "antimagicshell", uk_ams)
    elseif uk_tick == 20 then
        loop
            exitwhen i >= uk_n
            if uk_a[i] != null then
                call IssueTargetOrder(uk_a[i], "attack", uk_v[i])
            endif
            set i = i + 1
        endloop
    elseif uk_tick == 30 then
        call Preload("PROBE ams buff=" + I2S(GetUnitAbilityLevel(uk_ams, 'Bam2')))
        call IssueTargetOrder(uk_mk1, "thunderbolt", uk_ams)
        call IssueTargetOrder(uk_mk2, "thunderbolt", uk_plain)
    elseif uk_tick == 170 then
        loop
            exitwhen i >= uk_n
            call Preload("PROBE " + uk_name[i] + " hits=" + I2S(uk_hits[i]) + " events=" + R2SW(uk_dmg[i], 1, 1) + " lost=" + R2SW(5000.0 - GetWidgetLife(uk_v[i]), 1, 1))
            set i = i + 1
        endloop
        call Preload("PROBE ams after buff=" + I2S(GetUnitAbilityLevel(uk_ams, 'Bam2')))
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-damage-attacks.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UK_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function UK_Hero takes real x, real y returns unit
    local unit h = CreateUnit(Player(1), 'Hmkg', x, y, 270.0)
    call SetUnitAcquireRange(h, 0.0)
    call SelectHeroSkill(h, 'AHtb')
    return h
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UK_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerTechResearched(Player(0), 'Rehs', 1)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call UK_Add("defend", 0, 'hfoo', 'earc')
    call UK_Add("plain", 0, 'hfoo', 'earc')
    call UK_Add("giant-skin", 0, 'emtg', 'hfoo')
    call UK_Add("giant", 2, 'emtg', 'hfoo')
    set uk_ams = UK_Add("ams", 0, 'hfoo', 0)
    set uk_plain = UK_Add("bolted", 0, 'hfoo', 0)
    set uk_ban = CreateUnit(Player(0), 'uban', GetUnitX(uk_ams), -2250.0, 90.0)
    call SetUnitAcquireRange(uk_ban, 0.0)
    call IssueImmediateOrder(uk_ban, "curseoff")
    set uk_mk1 = UK_Hero(GetUnitX(uk_ams), -1600.0)
    set uk_mk2 = UK_Hero(GetUnitX(uk_plain), -1600.0)
    call TimerStart(CreateTimer(), 0.1, true, function UK_Tick)
endfunction
