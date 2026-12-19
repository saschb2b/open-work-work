//===========================================================================
// PROBE (#2868): what UnitIgnoreAlarm controls. One scene each 9 s: a Mortar Team at x -1000 shells a victim at x 0;
// its neighbour stands at x 450, out of its own acquisition range of the Mortar Team and inside the call for help
// (600). Scene kinds: 0 no flag, 1 the neighbour ignores the alarm, 2 the victim does. Owners: creeps (Ogres), a
// computer player (Grunts), the local player (Footmen). Scenes 9 to 17 repeat them with a building as the victim. The
// log gives each one's order and x after 1 s steps, and what the natives return.
// tools/oww.py retail MAP --result ignore-alarm.txt
//===========================================================================
globals
    integer ia_scene = 0
    integer ia_tick = 0
    unit ia_gun = null
    unit ia_victim = null
    unit ia_helper = null
endglobals

function IA_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function IA_Begin takes nothing returns nothing
    local integer owner = ModuloInteger(ia_scene / 3, 3)
    local integer kind = ModuloInteger(ia_scene, 3)
    local player p = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local player foe = Player(0)
    local integer id = 'nogr'
    local integer bldg = 'nth0'
    local string s = ""
    if owner == 1 then
        set p = Player(1)
        set id = 'ogru'
        set bldg = 'otrb'
    elseif owner == 2 then
        set p = Player(0)
        set foe = Player(1)
        set id = 'hfoo'
        set bldg = 'hhou'
    endif
    if ia_scene < 9 then
        set bldg = id
    endif
    set ia_victim = CreateUnit(p, bldg, 0.0, 0.0, 180.0)
    set ia_helper = CreateUnit(p, id, 450.0, 0.0, 180.0)
    call SetUnitState(ia_victim, UNIT_STATE_MAX_LIFE, 5000.0)
    if kind == 1 then
        set s = " returned " + IA_Bool(UnitIgnoreAlarm(ia_helper, true)) + " toggled " + IA_Bool(UnitIgnoreAlarmToggled(ia_helper))
    elseif kind == 2 then
        set s = " returned " + IA_Bool(UnitIgnoreAlarm(ia_victim, true)) + " toggled " + IA_Bool(UnitIgnoreAlarmToggled(ia_victim))
    else
        set s = " toggled " + IA_Bool(UnitIgnoreAlarmToggled(ia_helper))
    endif
    set ia_gun = CreateUnit(foe, 'hmtm', -1000.0, 0.0, 0.0)
    call IssueTargetOrder(ia_gun, "attack", ia_victim)
    call Preload("IA scene " + I2S(ia_scene) + " owner " + I2S(owner) + " kind " + I2S(kind) + s)
endfunction

function IA_Tick takes nothing returns nothing
    if ia_tick == 0 then
        call IA_Begin()
    elseif ia_tick < 8 then
        call Preload("IA " + I2S(ia_scene) + " t " + I2S(ia_tick) + " victim " + I2S(GetUnitCurrentOrder(ia_victim)) + " " + R2S(GetUnitX(ia_victim)) + " life " + R2S(GetWidgetLife(ia_victim)) + " helper " + I2S(GetUnitCurrentOrder(ia_helper)) + " " + R2S(GetUnitX(ia_helper)))
    else
        call RemoveUnit(ia_victim)
        call RemoveUnit(ia_helper)
        call RemoveUnit(ia_gun)
        set ia_scene = ia_scene + 1
        if ia_scene == 18 then
            call PauseTimer(GetExpiredTimer())
            call PreloadGenEnd("ignore-alarm.txt")
        endif
    endif
    set ia_tick = ia_tick + 1
    if ia_tick == 9 then
        set ia_tick = 0
    endif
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
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 1.0, true, function IA_Tick)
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
