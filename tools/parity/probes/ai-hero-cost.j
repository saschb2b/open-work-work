// Retail 1.29.2 probe: what a melee computer pays for its Hero (docs/games/warcraft-3/player-ai-hero-cost.md).
// Splice into a copy of a melee map's war3map.j: these globals go before endglobals, the functions before main, and
// main calls Probe_Start() instead of InitCustomTriggers()/RunInitializationTriggers(). Player 2 must be a computer
// (war3map.w3i player type 2, map flags 0x20 and 0x40 to keep its race). Results: CustomMapData/hero578.txt.
//
// globals
//     timer probe_clock = null
//     string array probe_lines
//     integer probe_n = 0
//     string probe_file = "hero578.txt"
//     unit probe_hero = null
//     boolean probe_capping = false
//     integer probe_cap_gold = 300
//     integer probe_cap_lumber = 50
// endglobals

//===========================================================================
// PROBE (issue #578): when a computer's first Hero is ordered, and whether a dead level-1 Hero is revived
// while the computer has less than the Hero's training price but more than its revival price.
//===========================================================================
function Probe_B2I takes boolean b returns integer
    if b then
        return 1
    endif
    return 0
endfunction

function Probe_Flush takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= probe_n
        call Preload(probe_lines[i])
        set i = i + 1
    endloop
    call PreloadGenEnd(probe_file)
endfunction

function Probe_Log takes string s returns nothing
    local player p = Player(1)
    local string l = "PROBE t=" + R2S(TimerGetElapsed(probe_clock)) + " " + s + " gold=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)) + " lumber=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)) + " tokens=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_HERO_TOKENS)) + " food=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED))
    if probe_n < 8000 then
        set probe_lines[probe_n] = l
        set probe_n = probe_n + 1
    endif
    call BJDebugMsg(l)
endfunction

function Probe_Cap takes nothing returns nothing
    local player p = Player(1)
    if probe_capping then
        if GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD) > probe_cap_gold then
            call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, probe_cap_gold)
        endif
        if GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER) > probe_cap_lumber then
            call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, probe_cap_lumber)
        endif
    endif
endfunction

function Probe_Uncap takes nothing returns nothing
    set probe_capping = false
    call Probe_Log("uncap")
endfunction

function Probe_Kill takes nothing returns nothing
    call Probe_Log("kill " + GetUnitName(probe_hero) + " level=" + I2S(GetHeroLevel(probe_hero)))
    call KillUnit(probe_hero)
    set probe_capping = true
    call Probe_Log("cap gold=" + I2S(probe_cap_gold) + " lumber=" + I2S(probe_cap_lumber))
    call TimerStart(CreateTimer(), 150.0, false, function Probe_Uncap)
endfunction

function Probe_TrainStart takes nothing returns nothing
    call Probe_Log("train_start " + GetObjectName(GetTrainedUnitType()) + " id=" + I2S(GetTrainedUnitType()))
endfunction

function Probe_TrainFinish takes nothing returns nothing
    local unit u = GetTrainedUnit()
    call Probe_Log("train_finish " + GetUnitName(u))
    if IsUnitType(u, UNIT_TYPE_HERO) and probe_hero == null then
        set probe_hero = u
        call TimerStart(CreateTimer(), 5.0, false, function Probe_Kill)
    endif
endfunction

function Probe_ConstructStart takes nothing returns nothing
    call Probe_Log("construct_start " + GetUnitName(GetConstructingStructure()))
endfunction

function Probe_ConstructFinish takes nothing returns nothing
    call Probe_Log("construct_finish " + GetUnitName(GetConstructedStructure()))
endfunction

function Probe_ReviveStart takes nothing returns nothing
    call Probe_Log("revive_start " + GetUnitName(GetRevivingUnit()) + " level=" + I2S(GetHeroLevel(GetRevivingUnit())))
endfunction

function Probe_ReviveCancel takes nothing returns nothing
    call Probe_Log("revive_cancel " + GetUnitName(GetRevivingUnit()))
endfunction

function Probe_ReviveFinish takes nothing returns nothing
    call Probe_Log("revive_finish " + GetUnitName(GetRevivingUnit()))
endfunction

function Probe_Death takes nothing returns nothing
    if IsUnitType(GetDyingUnit(), UNIT_TYPE_HERO) then
        call Probe_Log("hero_death " + GetUnitName(GetDyingUnit()))
    endif
endfunction

function Probe_Sample takes nothing returns nothing
    call Probe_Log("sample")
endfunction

function Probe_Event takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local player p = Player(1)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call MeleeStartingAI()
    call Probe_Log("init computer=" + I2S(Probe_B2I(GetPlayerController(p) == MAP_CONTROL_COMPUTER)) + " playing=" + I2S(Probe_B2I(GetPlayerSlotState(p) == PLAYER_SLOT_STATE_PLAYING)) + " human=" + I2S(Probe_B2I(GetPlayerRace(p) == RACE_HUMAN)) + " normal=" + I2S(Probe_B2I(GetAIDifficulty(p) == AI_DIFFICULTY_NORMAL)) + " hard=" + I2S(Probe_B2I(GetAIDifficulty(p) == AI_DIFFICULTY_INSANE)) + " easy=" + I2S(Probe_B2I(GetAIDifficulty(p) == AI_DIFFICULTY_NEWBIE)))
    call Probe_Event(EVENT_PLAYER_UNIT_TRAIN_START, function Probe_TrainStart)
    call Probe_Event(EVENT_PLAYER_UNIT_TRAIN_FINISH, function Probe_TrainFinish)
    call Probe_Event(EVENT_PLAYER_UNIT_CONSTRUCT_START, function Probe_ConstructStart)
    call Probe_Event(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function Probe_ConstructFinish)
    call Probe_Event(EVENT_PLAYER_HERO_REVIVE_START, function Probe_ReviveStart)
    call Probe_Event(EVENT_PLAYER_HERO_REVIVE_CANCEL, function Probe_ReviveCancel)
    call Probe_Event(EVENT_PLAYER_HERO_REVIVE_FINISH, function Probe_ReviveFinish)
    call Probe_Event(EVENT_PLAYER_UNIT_DEATH, function Probe_Death)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Cap)
    call TimerStart(CreateTimer(), 10.0, true, function Probe_Sample)
    call TimerStart(CreateTimer(), 15.0, true, function Probe_Flush)
endfunction

