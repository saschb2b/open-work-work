//===========================================================================
// PROBE (issue #2764): how a killed creep leaves the map. Every unit dies at 3.0 s of the game time the text shows.
// Back row: Footmen with the Object Editor's Death Type 0 to 3, then Death Time 0.3 with type 0, 8 with type 0 and 0.3
// with type 3. Middle row: stock creeps and summons. Front row: SetUnitExploded, RemoveUnit inside the death event and
// 0.5 s after it, a timed life that runs out, a paused unit. h000 to h006 come from maptool -objects -new hfoo.
//===========================================================================
globals
    unit array who
    string array what
    boolean array gone
    integer count = 0
    real clock = 0.0
    boolean killed = false
    texttag tag = null
endglobals

function Add takes integer id, real x, real y, string name returns nothing
    set who[count] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), id, x, y, 270.0)
    set what[count] = name
    call SetUnitX(who[count], x)
    call SetUnitY(who[count], y)
    call SetUnitInvulnerable(who[count], false)
    set count = count + 1
endfunction

function OnDeath takes nothing returns nothing
    if GetTriggerUnit() == who[16] then
        call RemoveUnit(GetTriggerUnit())
    endif
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    set clock = clock + 0.05
    call SetTextTagText(tag, R2S(clock), 0.03)
    if clock >= 3.0 and not killed then
        set killed = true
        loop
            exitwhen i >= count
            if i != 18 then
                call KillUnit(who[i])
            endif
            set i = i + 1
        endloop
    endif
    if clock >= 3.5 and not gone[17] then
        call RemoveUnit(who[17])
    endif
    set i = 0
    loop
        exitwhen i >= count
        if not gone[i] and GetUnitTypeId(who[i]) == 0 then
            set gone[i] = true
            call Preload("PR gone " + what[i] + " at " + R2S(clock))
        endif
        set i = i + 1
    endloop
    if clock >= 20.0 then
        call PauseTimer(GetExpiredTimer())
        set i = 0
        loop
            exitwhen i >= count
            if not gone[i] then
                call Preload("PR stays " + what[i])
            endif
            set i = i + 1
        endloop
        call PreloadGenEnd("creep-death.txt")
    endif
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function OnDeath)
    call Add('h000', -600.0, 300.0, "type 0")
    call Add('h001', -400.0, 300.0, "type 1")
    call Add('h002', -200.0, 300.0, "type 2")
    call Add('h003', 0.0, 300.0, "type 3")
    call Add('h004', 200.0, 300.0, "type 0 time 0.3")
    call Add('h005', 400.0, 300.0, "type 0 time 8")
    call Add('h006', 600.0, 300.0, "type 3 time 0.3")
    call Add('ngrk', -600.0, 50.0, "Mud Golem")
    call Add('hwat', -400.0, 50.0, "Water Elemental")
    call Add('nban', -200.0, 50.0, "Bandit")
    call Add('nwlt', 0.0, 50.0, "Timber Wolf")
    call Add('uske', 200.0, 50.0, "Skeleton Warrior")
    call Add('nfps', 400.0, 50.0, "Polar Furbolg Shaman")
    call Add('efon', 600.0, 50.0, "Treant")
    call Add('hfoo', -600.0, -200.0, "exploded Footman")
    call Add('ogru', -400.0, -200.0, "exploded Grunt")
    call Add('hfoo', -200.0, -200.0, "removed in the death event")
    call Add('hfoo', 0.0, -200.0, "removed 0.5 s after")
    call Add('hfoo', 200.0, -200.0, "timed life")
    call Add('hfoo', 400.0, -200.0, "paused")
    call SetUnitExploded(who[14], true)
    call SetUnitExploded(who[15], true)
    call UnitApplyTimedLife(who[18], 'BTLF', 3.0)
    call PauseUnit(who[19], true)
    set tag = CreateTextTag()
    call SetTextTagPos(tag, -850.0, 450.0, 0.0)
    call SetTextTagVisibility(tag, true)
    call SetCameraPosition(0.0, 50.0)
    call TimerStart(CreateTimer(), 0.05, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(1), RACE_PREF_ORC)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(1), 1)
    call InitGenericPlayerSlots()
endfunction
