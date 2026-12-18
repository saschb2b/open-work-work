//===========================================================================
// PROBE (issue #2764): how a killed creep leaves the map. Every unit dies at 3.0 s of the game time the text shows.
// Back row: SetUnitExploded on units of each kind. Front row: a revived Hero, two resurrected Footmen, a living one,
// and units whose own ability blows them up.
//===========================================================================
globals
    unit array who
    string array what
    boolean array gone
    integer count = 0
    real clock = 0.0
    boolean killed = false
    texttag tag = null
    unit healer = null
    boolean back = false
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
    call Preload("PR death event at " + R2S(clock) + " type " + I2S(GetUnitTypeId(GetTriggerUnit())))
endfunction

function Tick takes nothing returns nothing
    local integer i = 0
    set clock = clock + 0.05
    call SetTextTagText(tag, R2S(clock), 0.03)
    if clock >= 3.0 and not killed then
        set killed = true
        loop
            exitwhen i >= count
            if i == 11 then
                call IssuePointOrder(who[i], "detonate", 300.0, 0.0)
            elseif i == 12 then
                call IssueTargetOrder(who[i], "selfdestruct", who[13])
            elseif i != 10 and i != 13 then
                call KillUnit(who[i])
            endif
            set i = i + 1
        endloop
    endif
    if clock >= 8.0 and not back then
        set back = true
        call ReviveHero(who[7], -600.0, 0.0, false)
        call IssueImmediateOrder(healer, "resurrection")
    endif
    set i = 0
    loop
        exitwhen i >= count
        if i < count and not gone[i] and GetUnitTypeId(who[i]) == 0 then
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
        call PreloadGenEnd("explode-and-revive.txt")
    endif
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function OnDeath)
    call Add('Hpal', -600.0, 300.0, "exploded Paladin")
    call Add('hwat', -400.0, 300.0, "exploded Water Elemental")
    call Add('ewsp', -200.0, 300.0, "exploded Wisp")
    call Add('uske', 0.0, 300.0, "exploded Skeleton")
    call Add('hhou', 200.0, 300.0, "exploded Farm")
    call Add('hphx', 400.0, 300.0, "exploded Phoenix")
    call Add('ngsp', 600.0, 300.0, "exploded Sapper")
    call Add('Hpal', -600.0, 0.0, "revived Paladin")
    call Add('hfoo', -300.0, 0.0, "resurrected Footman")
    call Add('hfoo', -200.0, 60.0, "resurrected Footman 2")
    call Add('hfoo', 100.0, 0.0, "living Footman")
    call Add('ewsp', 300.0, 0.0, "detonated Wisp")
    call Add('ngsp', 500.0, 0.0, "Sapper self-destruct")
    call Add('ogru', 560.0, 0.0, "Grunt by the Sapper")
    set i = 0
    loop
        exitwhen i > 6
        call SetUnitExploded(who[i], true)
        set i = i + 1
    endloop
    set healer = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'Hpal', -300.0, -300.0, 90.0)
    call SetHeroLevel(healer, 10, false)
    call SelectHeroSkill(healer, 'AHre')
    call SetUnitState(healer, UNIT_STATE_MANA, 500.0)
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
