//===========================================================================
// PROBE (#2959): which spells and which damage over time alert the owner of the unit hit. As alert-sources.j, but every
// enemy is disarmed ('Abun'), so that only its spell can alert. The Dryad and the Wind Rider shoot for one step first.
// The victim is disarmed and holds its position but is not paused: damage over time rests on a paused unit, which the
// first run of this probe (alert-spells.j) had.
// The map needs [Misc] AttackNotifyDelay=1 so that no step waits for the one before it.
// Shots: STEP_SHOTS=DIR STEP_READY=alert-ticks-ready.txt STEP_SECONDS=5 STEP_COUNT=45 tools/oww.py retail MAP
// --fullscreen --size 800x600 --timeout 500 --result alert-ticks.txt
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
    call UnitAddAbility(as_victim, 'Abun')
    call IssueImmediateOrder(as_victim, "holdposition")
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
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACsw')
        call IssueTargetOrder(as_foe, "slow", as_victim)
        return "Slow"
    elseif n == 2 then
        call IssueTargetOrder(AS_Hero('Ekee', 'AEer', 300.0), "entanglingroots", as_victim)
        return "Entangling Roots"
    elseif n == 3 then
        return "Entangling Roots goes on"
    elseif n == 4 then
        call IssueTargetOrder(AS_Hero('Ewar', 'AEsh', 300.0), "shadowstrike", as_victim)
        return "Shadow Strike"
    elseif n == 5 then
        return "Shadow Strike goes on"
    elseif n == 6 then
        return "Shadow Strike goes on"
    elseif n == 7 then
        call IssueImmediateOrder(AS_Hero('Edem', 'AEim', 130.0), "immolation")
        return "Immolation"
    elseif n == 8 then
        return "Immolation goes on"
    elseif n == 9 then
        call IssueTargetOrder(AS_Hero('Nfir', 'ANso', 300.0), "soulburn", as_victim)
        return "Soul Burn"
    elseif n == 10 then
        return "Soul Burn goes on"
    elseif n == 11 then
        call IssueTargetOrder(AS_Hero('Nalc', 'ANab', 300.0), "acidbomb", as_victim)
        return "Acid Bomb"
    elseif n == 12 then
        return "Acid Bomb goes on"
    elseif n == 13 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACpa')
        call IssueTargetOrder(as_foe, "parasite", as_victim)
        return "Parasite"
    elseif n == 14 then
        return "Parasite goes on"
    elseif n == 15 then
        call IssuePointOrder(AS_Hero('Nplh', 'ANrf', 400.0), "rainoffire", AS_X, AS_Y)
        return "Rain of Fire"
    elseif n == 16 then
        return "Rain of Fire goes on"
    elseif n == 17 then
        return "Rain of Fire goes on"
    elseif n == 18 then
        call IssuePointOrder(AS_Hero('Hblm', 'AHfs', 400.0), "flamestrike", AS_X, AS_Y)
        return "Flame Strike"
    elseif n == 19 then
        return "Flame Strike goes on"
    elseif n == 20 then
        return "Flame Strike goes on"
    elseif n == 21 then
        call UnitRemoveAbility(AS_Foe('edry', 300.0), 'Abun')
        call IssueTargetOrder(as_foe, "attack", as_victim)
        return "a Dryad's shots"
    elseif n == 22 then
        call UnitAddAbility(as_foe, 'Abun')
        return "a Dryad's shots go on"
    elseif n == 23 then
        call UnitRemoveAbility(AS_Foe('owyv', 300.0), 'Abun')
        call IssueTargetOrder(as_foe, "attack", as_victim)
        return "a Wind Rider's shots"
    elseif n == 24 then
        call UnitAddAbility(as_foe, 'Abun')
        return "a Wind Rider's shots go on"
    elseif n == 25 then
        call AS_Foe('uabo', 100.0)
        return "Disease Cloud"
    elseif n == 26 then
        return "Disease Cloud goes on"
    elseif n == 27 then
        call AS_Foe('hphx', 300.0)
        return "Phoenix Fire"
    elseif n == 28 then
        return "Phoenix Fire goes on"
    elseif n == 29 then
        call SetHeroLevel(AS_Hero('Nplh', 'ANrf', 300.0), 10, false)
        call SelectHeroSkill(as_foe, 'ANdo')
        call SetUnitState(as_foe, UNIT_STATE_MANA, 1000.0)
        call IssueTargetOrder(as_foe, "doom", as_victim)
        return "Doom"
    elseif n == 30 then
        return "Doom goes on"
    elseif n == 31 then
        call IssuePointOrder(AS_Hero('Ucrl', 'AUim', 300.0), "impale", AS_X, AS_Y)
        return "Impale"
    elseif n == 32 then
        call IssueTargetOrder(AS_Hero('Udre', 'AUsl', 300.0), "sleep", as_victim)
        return "Sleep"
    elseif n == 33 then
        call IssuePointOrder(AS_Hero('Nbrn', 'ANsi', 400.0), "silence", AS_X, AS_Y)
        return "Silence"
    elseif n == 34 then
        call IssueTargetOrder(AS_Hero('Npbm', 'ANdh', 300.0), "drunkenhaze", as_victim)
        return "Drunken Haze"
    elseif n == 35 then
        call IssuePointOrder(AS_Hero('Npbm', 'ANbf', 300.0), "breathoffire", AS_X, AS_Y)
        return "Breath of Fire"
    elseif n == 36 then
        return "Breath of Fire goes on"
    elseif n == 37 then
        call IssueImmediateOrder(AS_Hero('Nplh', 'ANht', 200.0), "howlofterror")
        return "Howl of Terror"
    elseif n == 38 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACcy')
        call IssueTargetOrder(as_foe, "cyclone", as_victim)
        return "Cyclone"
    elseif n == 39 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACen')
        call IssueTargetOrder(as_foe, "ensnare", as_victim)
        return "Ensnare"
    elseif n == 40 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACwb')
        call IssueTargetOrder(as_foe, "web", as_victim)
        return "Web"
    elseif n == 41 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACpy')
        call IssueTargetOrder(as_foe, "polymorph", as_victim)
        return "Polymorph"
    elseif n == 42 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACch')
        call IssueTargetOrder(as_foe, "charm", as_victim)
        return "Charm"
    elseif n == 43 then
        call AS_Foe('hsor', 300.0)
        call UnitAddAbility(as_foe, 'ACuf')
        call IssueTargetOrder(as_foe, "unholyfrenzy", as_victim)
        return "Unholy Frenzy"
    elseif n == 44 then
        return "Unholy Frenzy goes on"
    endif
    return ""
endfunction

function AS_Step takes nothing returns nothing
    if as_i == 0 then
        call PreloadGenEnd("alert-ticks-ready.txt")
        call PreloadGenClear()
        call PreloadGenStart()
    else
        call Preload("AA " + I2S(as_i - 1) + " life " + R2S(GetUnitState(as_victim, UNIT_STATE_LIFE)) + " events" + as_row)
    endif
    if as_i > 44 then
        call PauseTimer(GetExpiredTimer())
        call Preload("AA done")
        call PreloadGenEnd("alert-ticks.txt")
        return
    endif
    if not (as_i == 3 or as_i == 5 or as_i == 6 or as_i == 8 or as_i == 10 or as_i == 12 or as_i == 14 or as_i == 16 or as_i == 17 or as_i == 19 or as_i == 20 or as_i == 22 or as_i == 24 or as_i == 26 or as_i == 28 or as_i == 30 or as_i == 36 or as_i == 44) then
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
