//===========================================================================
// PROBE (#2959): which kinds of damage alert the owner of the unit hit. The camera stays at (0, 0). Each 5 s step puts a
// Footman (or the unit the step names) of Player 0 (blue) at (1600, 1600), too far away to stay silent, and one enemy of
// Player 1 that does one thing to it. A shot in the middle of each step shows the red ping on the minimap or not.
// "AA n name" rows name the steps, "AA n life" rows the victim's life at the step's end and its damage events.
// The map needs [Misc] AttackNotifyDelay=1 so that no step waits for the one before it.
// Shots: STEP_SHOTS=DIR STEP_READY=alert-sources-ready.txt STEP_SECONDS=5 STEP_COUNT=38 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 500 --result alert-sources.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    constant real AS_X = 1600.0
    constant real AS_Y = 1600.0
    integer as_i = 0
    integer as_events = 0
    unit as_victim = null
    unit as_foe = null
    unit as_far = null
    string as_name = ""
    trigger as_trigger = null
endglobals

function AS_Damaged takes nothing returns nothing
    set as_events = as_events + 1
endfunction

function AS_Victim takes integer id returns nothing
    call RemoveUnit(as_victim)
    set as_victim = CreateUnit(Player(0), id, AS_X, AS_Y, 270.0)
    call PauseUnit(as_victim, true)
endfunction

function AS_Foe takes integer id, real gap returns unit
    call RemoveUnit(as_foe)
    set as_foe = CreateUnit(Player(1), id, AS_X - gap, AS_Y, 0.0)
    return as_foe
endfunction

function AS_Hero takes integer id, integer skill, real gap returns unit
    call AS_Foe(id, gap)
    call SetHeroLevel(as_foe, 6, false)
    call SelectHeroSkill(as_foe, skill)
    call SetUnitState(as_foe, UNIT_STATE_MANA, 1000.0)
    return as_foe
endfunction

function AS_Hit takes unit source, real amount, boolean attack, attacktype a, damagetype d returns nothing
    call UnitDamageTarget(source, as_victim, amount, attack, false, a, d, WEAPON_TYPE_WHOKNOWS)
endfunction

// Returns false for a step that goes on with the last one's units.
function AS_Do takes integer n returns string
    local unit u
    if n == 0 then
        call AS_Hit(as_far, 5.0, true, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        return "5 attack"
    elseif n == 1 then
        return "nothing"
    elseif n == 2 then
        call AS_Hit(as_far, 0.0, true, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        return "0 attack"
    elseif n == 3 then
        call AS_Hit(as_far, 0.0, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNKNOWN)
        return "0 no attack"
    elseif n == 4 then
        call AS_Hit(as_far, 5.0, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_MAGIC)
        return "5 spells magic"
    elseif n == 5 then
        call AS_Hit(as_far, 5.0, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_POISON)
        return "5 spells poison"
    elseif n == 6 then
        call AS_Hit(as_far, -5.0, true, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL)
        return "-5 spells universal"
    elseif n == 7 then
        call AS_Victim('hspt')
        call AS_Hit(as_far, 5.0, true, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC)
        return "5 magic at a Spell Breaker"
    elseif n == 8 then
        call SetUnitInvulnerable(as_victim, true)
        call AS_Hit(as_far, 5.0, true, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        return "5 attack at the invulnerable"
    elseif n == 9 then
        call AS_Hit(as_victim, 5.0, true, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        return "5 attack by itself"
    elseif n == 10 then
        set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', -2500.0, -2500.0, 0.0)
        call AS_Hit(u, 5.0, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        call RemoveUnit(u)
        return "5 by a creep"
    elseif n == 11 then
        set u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nshe', -2500.0, -2500.0, 0.0)
        call AS_Hit(u, 5.0, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        call RemoveUnit(u)
        return "5 by Neutral Passive"
    elseif n == 12 then
        call AS_Hit(as_far, 5000.0, true, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL)
        return "lethal attack"
    elseif n == 13 then
        call UnitDamagePoint(as_far, 0.0, 100.0, AS_X, AS_Y, 5.0, true, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        return "UnitDamagePoint"
    elseif n == 14 then
        call IssuePointOrder(AS_Foe('hmtm', 600.0), "attackground", AS_X - 70.0, AS_Y)
        return "Mortar splash"
    elseif n == 15 then
        call IssueTargetOrder(AS_Hero('Hmkg', 'AHtb', 400.0), "thunderbolt", as_victim)
        return "Storm Bolt"
    elseif n == 16 then
        call IssueTargetOrder(AS_Foe('hsor', 400.0), "slow", as_victim)
        return "Slow"
    elseif n == 17 then
        call IssueTargetOrder(AS_Hero('Ofar', 'AOcl', 400.0), "chainlightning", as_victim)
        return "Chain Lightning"
    elseif n == 18 then
        call IssuePointOrder(AS_Hero('Hblm', 'AHfs', 400.0), "flamestrike", AS_X, AS_Y)
        return "Flame Strike"
    elseif n == 19 then
        call IssuePointOrder(AS_Hero('Hamg', 'AHbz', 500.0), "blizzard", AS_X, AS_Y)
        return "Blizzard"
    elseif n == 20 then
        call IssueImmediateOrder(AS_Hero('Hmkg', 'AHtc', 120.0), "thunderclap")
        return "Thunder Clap"
    elseif n == 21 then
        call IssueTargetOrder(AS_Hero('Udre', 'AUcs', 400.0), "carrionswarm", as_victim)
        return "Carrion Swarm"
    elseif n == 22 then
        call IssueTargetOrder(AS_Hero('Ewar', 'AEsh', 300.0), "shadowstrike", as_victim)
        return "Shadow Strike"
    elseif n == 23 or n == 24 then
        return "Shadow Strike goes on"
    elseif n == 25 then
        call IssueImmediateOrder(AS_Hero('Edem', 'AEim', 130.0), "immolation")
        return "Immolation"
    elseif n == 26 then
        return "Immolation goes on"
    elseif n == 27 then
        call IssuePointOrder(AS_Hero('Ulic', 'AUdd', 500.0), "deathanddecay", AS_X, AS_Y)
        return "Death and Decay"
    elseif n == 28 then
        call IssueTargetOrder(AS_Hero('Ekee', 'AEer', 400.0), "entanglingroots", as_victim)
        return "Entangling Roots"
    elseif n == 29 then
        return "Entangling Roots go on"
    elseif n == 30 then
        call IssueTargetOrder(AS_Hero('Udre', 'AUsl', 400.0), "sleep", as_victim)
        return "Sleep"
    elseif n == 31 then
        call AS_Victim('hmpr')
        call SetUnitState(as_victim, UNIT_STATE_MANA, 200.0)
        call IssueTargetOrder(AS_Hero('Edem', 'AEmb', 250.0), "manaburn", as_victim)
        return "Mana Burn"
    elseif n == 32 then
        call IssueTargetOrder(AS_Hero('Nbrn', 'ANdr', 300.0), "drain", as_victim)
        return "Life Drain"
    elseif n == 33 then
        return "Life Drain goes on"
    elseif n == 34 then
        call PauseUnit(AS_Hero('Ekee', 'AEah', 100.0), true)
        call PauseUnit(as_victim, false)
        call IssueTargetOrder(as_victim, "attack", as_foe)
        return "Thorns"
    elseif n == 35 then
        call PauseUnit(AS_Foe('uabo', 100.0), true)
        return "Disease Cloud"
    elseif n == 36 then
        call IssueTargetOrder(AS_Foe('owyv', 300.0), "attack", as_victim)
        return "Envenomed Spears"
    elseif n == 37 then
        call PauseUnit(as_foe, true)
        return "the poison goes on"
    endif
    return ""
endfunction

function AS_Step takes nothing returns nothing
    if as_i == 0 then
        call PreloadGenEnd("alert-sources-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    else
        call Preload("AA " + I2S(as_i - 1) + " life " + R2S(GetUnitState(as_victim, UNIT_STATE_LIFE)) + " events " + I2S(as_events))
    endif
    if as_i > 37 then
        call PauseTimer(GetExpiredTimer())
        call Preload("AA done")
        call PreloadGenEnd("alert-sources.txt")
        return
    endif
    if not (as_i == 23 or as_i == 24 or as_i == 26 or as_i == 29 or as_i == 33 or as_i == 37) then
        call RemoveUnit(as_foe)
        set as_foe = null
        call AS_Victim('hfoo')
    endif
    set as_events = 0
    set as_name = AS_Do(as_i)
    if as_trigger != null then
        call DestroyTrigger(as_trigger)
    endif
    set as_trigger = CreateTrigger()
    call TriggerRegisterUnitEvent(as_trigger, as_victim, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(as_trigger, function AS_Damaged)
    call Preload("AA " + I2S(as_i) + " " + as_name)
    set as_i = as_i + 1
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call SetPlayerColor(Player(0), PLAYER_COLOR_BLUE)
    call SetPlayerColor(Player(1), PLAYER_COLOR_BROWN)
    call SetPlayerTechResearched(Player(1), 'Rhst', 2)
    call SetPlayerTechResearched(Player(1), 'Rovs', 1)
    call SetPlayerTechResearched(Player(1), 'Rupc', 1)
    set as_far = CreateUnit(Player(1), 'ogru', -2600.0, -2600.0, 270.0)
    call PauseUnit(as_far, true)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 5.0, true, function AS_Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 512.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_COMPUTER)
    call InitGenericPlayerSlots()
endfunction
