//===========================================================================
// PROBE (issue #2919): which armor icon the info panel shows for each armor type, with and without an armor upgrade.
// One unit after the other is selected for 1 s; the text names it. h000 - h007 are Footmen whose upgrades used (upgr)
// are empty, h008 - h00F Footmen that keep theirs, each group with the armor types (udty) small, medium, large, fort,
// normal, hero, divine, none. e000 is a Wisp of armor type none, u000 an Acolyte of type divine, o000 a Peon of type
// hero. Four copies of the map: the stock icons, and war3mapSkin.txt [CustomSkin] replacing only the
// InfoPanelIconArmor<Type> keys, only the InfoPanelIconArmor<Type>Neutral keys, or both.
// docs/games/warcraft-3/economy-and-unit-presentation.md has the commands.
//===========================================================================
globals
    unit array who
    string array what
    integer count = 0
    real clock = 0.0
    integer at = -1
    texttag tag = null
endglobals

function Add takes integer id, string name returns nothing
    set who[count] = CreateUnit(Player(0), id, -700.0 + 120.0 * ModuloInteger(count, 12), 300.0 - 250.0 * (count / 12), 270.0)
    set what[count] = name
    call PauseUnit(who[count], true)
    set count = count + 1
endfunction

function Kind takes integer i returns string
    if i == 0 then
        return "small"
    elseif i == 1 then
        return "medium"
    elseif i == 2 then
        return "large"
    elseif i == 3 then
        return "fort"
    elseif i == 4 then
        return "normal"
    elseif i == 5 then
        return "hero"
    elseif i == 6 then
        return "divine"
    endif
    return "none"
endfunction

function Tick takes nothing returns nothing
    local integer i
    set clock = clock + 0.05
    set i = R2I(clock) - 1
    if i >= 0 and i != at and i < count then
        call ClearSelection()
        call SelectUnit(who[i], true)
        call SetTextTagText(tag, I2S(i) + " " + what[i], 0.03)
        set at = i
        if i == 0 then
            call PreloadGenEnd("step-ready.txt")
        endif
    endif
    if i >= count then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("armor-icon.txt")
    endif
endfunction

function main takes nothing returns nothing
    local integer i = 0
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    loop
        exitwhen i > 7
        call Add('h000' + i, Kind(i) + ", no upgrade")
        set i = i + 1
    endloop
    call Add('h008', "small, armor upgrade")
    call Add('h009', "medium, armor upgrade")
    set i = 2
    loop
        exitwhen i > 7
        call Add('h00A' + i - 2, Kind(i) + ", armor upgrade")
        set i = i + 1
    endloop
    call Add('e000', "Wisp made none")
    call Add('u000', "Acolyte made divine")
    call Add('o000', "Peon made hero")
    call Add('hmpr', "Priest")
    call Add('hpea', "Peasant")
    call Add('Hpal', "Paladin")
    call Add('ewsp', "Wisp")
    call Add('nshe', "Sheep")
    set tag = CreateTextTag()
    call SetTextTagPos(tag, -600.0, 450.0, 0.0)
    call SetTextTagVisibility(tag, true)
    call SetCameraPosition(0.0, 50.0)
    call TimerStart(CreateTimer(), 0.05, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
