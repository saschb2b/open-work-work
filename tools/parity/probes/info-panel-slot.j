//===========================================================================
// PROBE (issues #2894, #2870): what the info panel shows in the place beside the first attack, and for a Hero whose
// attributes are 0. One custom unit after the other is selected for 1.5 s, the text names it. The units come from
// maptool -objects (Guard Towers, Footmen and Paladins with a second attack of 401 - 410, Food Produced, Agld).
//===========================================================================
globals
    unit array who
    string array what
    integer count = 0
    real clock = 0.0
    integer at = -1
    texttag tag = null
endglobals

function Add takes integer id, real x, real y, string name returns nothing
    set who[count] = CreateUnit(Player(0), id, x, y, 270.0)
    set what[count] = name
    call PauseUnit(who[count], true)
    if GetUnitAbilityLevel(who[count], 'Agld') > 0 then
        call SetResourceAmount(who[count], 5000)
    endif
    call Preload("PR " + name + " hero=" + I2S(GetHeroLevel(who[count])) + " str=" + I2S(GetHeroStr(who[count], true)) + " name=" + GetHeroProperName(who[count]) + " gold=" + I2S(GetResourceAmount(who[count])))
    set count = count + 1
endfunction

function Tick takes nothing returns nothing
    local integer i
    set clock = clock + 0.05
    set i = R2I(clock / 1.5) - 1
    if i >= 0 and i != at and i < count then
        call ClearSelection()
        call SelectUnit(who[i], true)
        call SetTextTagText(tag, I2S(i) + " " + what[i], 0.03)
        set at = i
    endif
    if i >= count then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("info-panel-slot.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call Add('h000', -600.0, 300.0, "two attacks and food, building")
    call Add('h001', -360.0, 300.0, "one attack and food, building")
    call Add('h002', -120.0, 300.0, "two attacks and food, unit")
    call Add('h003', 120.0, 300.0, "two attacks and gold, unit")
    call Add('h004', 360.0, 300.0, "two attacks, unit")
    call Add('h005', 600.0, 300.0, "two attacks, gold and food, building")
    call Add('H006', -600.0, 0.0, "Hero without attributes")
    call Add('H007', -360.0, 0.0, "Hero with food")
    call Add('H008', -120.0, 0.0, "Hero with two attacks")
    call Add('H009', 120.0, 0.0, "Hero without attributes, named")
    call Add('H00A', 360.0, 0.0, "Hero with two attacks and food")
    call Add('hfoo', 600.0, 0.0, "Footman")
    set tag = CreateTextTag()
    call SetTextTagPos(tag, -600.0, 450.0, 0.0)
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
