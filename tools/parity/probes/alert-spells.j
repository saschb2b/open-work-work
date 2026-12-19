//===========================================================================
// PROBE (#2959): which spells and which damage over time alert the owner of the unit hit. As alert-sources.j, but every
// enemy is disarmed ('Abun'), so that only its spell can alert. The Dryad and the Wind Rider shoot for one step first.
// The map needs [Misc] AttackNotifyDelay=1 so that no step waits for the one before it.
// Shots: STEP_SHOTS=DIR STEP_READY=alert-spells-ready.txt STEP_SECONDS=5 STEP_COUNT=47 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 500 --result alert-spells.txt
// --driver "python3 tools/parity/probes/step-shots-driver.py"
//===========================================================================
globals
    constant real AS_X = 1600.0
    constant real AS_Y = 1600.0
    integer as_i = 0
    integer as_events = 0
    string as_row = ""
    unit as_victim = null
    unit as_foe = null
    unit as_far = null
    string as_name = ""
    trigger as_trigger = null
endglobals

function AS_Damaged takes nothing returns nothing
    set as_events = as_events + 1
    set as_row = as_row + " " + R2SW(GetEventDamage(), 1, 1)
endfunction

function AS_Victim takes integer id returns nothing
    call RemoveUnit(as_victim)
    set as_victim = CreateUnit(Player(0), id, AS_X, AS_Y, 270.0)
    call PauseUnit(as_victim, true)
endfunction

function AS_Foe takes integer id, real gap returns unit
    call RemoveUnit(as_foe)
    set as_foe = CreateUnit(Player(1), id, AS_X - gap, AS_Y, 0.0)
    call UnitAddAbility(as_foe, 'Abun')
    call SetUnitState(as_foe, UNIT_STATE_MANA, 1000.0)
    return as_foe
endfunction

function AS_Hero takes integer id, integer skill, real gap returns unit
    call AS_Foe(id, gap)
    call SetHeroLevel(as_foe, 6, false)
    call SelectHeroSkill(as_foe, skill)
    call SetUnitState(as_foe, UNIT_STATE_MANA, 1000.0)
    return as_foe
endfunction

// Returns the step's name. The "go on" steps keep the last one's units.
function AS_Do takes integer n returns string
    if n == 0 then
        call AS_Foe('ogru', 100.0)
        return "a disarmed Grunt"
    elseif n == 1 then
        call IssueTargetOrder(AS_Hero('Ekee', 'AEer', 400.0), "entanglingroots", as_victim)
        return "Entangling Roots"
    elseif n == 2 then
        return "Entangling Roots goes on"
    elseif n == 3 then
        call IssueTargetOrder(AS_Hero('Ewar', 'AEsh', 300.0), "shadowstrike", as_victim)
        return "Shadow Strike"
    elseif n == 4 then
        return "Shadow Strike goes on"
    elseif n == 5 then
        return "Shadow Strike goes on"
    elseif n == 6 then
        call IssueImmediateOrder(AS_Hero('Edem', 'AEim', 130.0), "immolation")
        return "Immolation"
    elseif n == 7 then
        return "Immolation goes on"
    elseif n == 8 then
        call IssueTargetOrder(AS_Hero('Nbrn', 'ANdr', 300.0), "drain", as_victim)
        return "Life Drain"
    elseif n == 9 then
        return "Life Drain goes on"
    elseif n == 10 then
        call IssueTargetOrder(AS_Hero('Nfir', 'ANso', 300.0), "soulburn", as_victim)
        return "Soul Burn"
    elseif n == 11 then
        return "Soul Burn goes on"
    elseif n == 12 then
        call IssueTargetOrder(AS_Hero('Nalc', 'ANab', 300.0), "acidbomb", as_victim)
        return "Acid Bomb"
    elseif n == 13 then
        return "Acid Bomb goes on"
    elseif n == 14 then
        return "Acid Bomb goes on"
    elseif n == 15 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACpa')
        call IssueTargetOrder(as_foe, "parasite", as_victim)
        return "Parasite"
    elseif n == 16 then
        return "Parasite goes on"
    elseif n == 17 then
        call IssuePointOrder(AS_Hero('Nplh', 'ANrf', 500.0), "rainoffire", AS_X, AS_Y)
        return "Rain of Fire"
    elseif n == 18 then
        return "Rain of Fire goes on"
    elseif n == 19 then
        return "Rain of Fire goes on"
    elseif n == 20 then
        call IssuePointOrder(AS_Hero('Hblm', 'AHfs', 500.0), "flamestrike", AS_X, AS_Y)
        return "Flame Strike"
    elseif n == 21 then
        return "Flame Strike goes on"
    elseif n == 22 then
        return "Flame Strike goes on"
    elseif n == 23 then
        call IssuePointOrder(AS_Hero('Ulic', 'AUdd', 500.0), "deathanddecay", AS_X, AS_Y)
        return "Death and Decay"
    elseif n == 24 then
        return "Death and Decay goes on"
    elseif n == 25 then
        call UnitRemoveAbility(AS_Foe('edry', 300.0), 'Abun')
        call IssueTargetOrder(as_foe, "attack", as_victim)
        return "a Dryad's shots"
    elseif n == 26 then
        call UnitAddAbility(as_foe, 'Abun')
        return "a Dryad's shots go on"
    elseif n == 27 then
        return "a Dryad's shots go on"
    elseif n == 28 then
        call UnitRemoveAbility(AS_Foe('owyv', 300.0), 'Abun')
        call IssueTargetOrder(as_foe, "attack", as_victim)
        return "a Wind Rider's shots"
    elseif n == 29 then
        call UnitAddAbility(as_foe, 'Abun')
        return "a Wind Rider's shots go on"
    elseif n == 30 then
        return "a Wind Rider's shots go on"
    elseif n == 31 then
        call AS_Foe('uabo', 100.0)
        return "Disease Cloud"
    elseif n == 32 then
        return "Disease Cloud goes on"
    elseif n == 33 then
        call AS_Foe('hphx', 300.0)
        return "Phoenix Fire"
    elseif n == 34 then
        return "Phoenix Fire goes on"
    elseif n == 35 then
        call IssueTargetOrder(AS_Hero('Ulic', 'AUfn', 400.0), "frostnova", as_victim)
        return "Frost Nova"
    elseif n == 36 then
        call IssueImmediateOrder(AS_Hero('Otch', 'AOws', 120.0), "stomp")
        return "War Stomp"
    elseif n == 37 then
        call IssueTargetOrder(AS_Hero('Oshd', 'AOhx', 400.0), "hex", as_victim)
        return "Hex"
    elseif n == 38 then
        call IssueTargetOrder(AS_Hero('Hblm', 'AHbn', 400.0), "banish", as_victim)
        return "Banish"
    elseif n == 39 then
        call IssuePointOrder(AS_Hero('Nbrn', 'ANsi', 400.0), "silence", AS_X, AS_Y)
        return "Silence"
    elseif n == 40 then
        call IssuePointOrder(AS_Hero('Ucrl', 'AUim', 300.0), "impale", AS_X, AS_Y)
        return "Impale"
    elseif n == 41 then
        call IssuePointOrder(AS_Hero('Ntin', 'ANcs', 400.0), "clusterrockets", AS_X, AS_Y)
        return "Cluster Rockets"
    elseif n == 42 then
        call IssueImmediateOrder(AS_Hero('Ewar', 'AEfk', 200.0), "fanofknives")
        return "Fan of Knives"
    elseif n == 43 then
        call IssueTargetOrder(AS_Foe('edot', 300.0), "faeriefire", as_victim)
        return "Faerie Fire"
    elseif n == 44 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACpu')
        call IssueTargetOrder(as_foe, "purge", as_victim)
        return "Purge"
    elseif n == 45 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACcs')
        call IssueTargetOrder(as_foe, "curse", as_victim)
        return "Curse"
    elseif n == 46 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACcr')
        call IssueTargetOrder(as_foe, "cripple", as_victim)
        return "Cripple"
    endif
    return ""
endfunction

function AS_Step takes nothing returns nothing
    if as_i == 0 then
        call PreloadGenEnd("alert-spells-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    else
        call Preload("AA " + I2S(as_i - 1) + " life " + R2S(GetUnitState(as_victim, UNIT_STATE_LIFE)) + " events" + as_row)
    endif
    if as_i > 46 then
        call PauseTimer(GetExpiredTimer())
        call Preload("AA done")
        call PreloadGenEnd("alert-spells.txt")
        return
    endif
    if not (as_i == 2 or as_i == 4 or as_i == 5 or as_i == 7 or as_i == 9 or as_i == 11 or as_i == 13 or as_i == 14 or as_i == 16 or as_i == 18 or as_i == 19 or as_i == 21 or as_i == 22 or as_i == 24 or as_i == 26 or as_i == 27 or as_i == 29 or as_i == 30 or as_i == 32 or as_i == 34) then
        call RemoveUnit(as_foe)
        set as_foe = null
        call AS_Victim('hfoo')
    endif
    set as_events = 0
    set as_row = ""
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
