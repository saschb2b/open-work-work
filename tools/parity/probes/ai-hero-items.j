// Retail 1.29.2 probe: which carried items a computer Hero uses, and when (docs/games/warcraft-3/player-ai.md,
// "Heroes Use Their Items"). Splice into a copy of a melee map's war3map.j: these globals go before endglobals, the
// functions before main, and main calls Probe_Start() instead of InitCustomTriggers()/RunInitializationTriggers().
// Player 2 must be a computer (war3map.w3i player type 2, map flags 0x20 and 0x40 to keep its race). Results:
// CustomMapData/items580A.txt. Measured on (2)PlunderIsle.w3m with player 2 a Human computer, six runs:
//   A  sres spro shas sror pnvu pinv     B  pams stel wlsd will whwd wneg     C  phea pman shea pspd shas pinv
//   D  pghe pgma ssan sreg prvt wcyc     (Probe_Init below has A; the Hero's Scroll of Town Portal takes a slot)
//   E  no item, F  phea pnvu stel pinv shas: Probe_Quiet starts a 20 s timer on Probe_Ambush instead of Probe_Fight,
//      and Probe_Ambush puts four Ogre Warriors beside the Hero at 20% of its life, three times 50 s apart.
//
// globals
//     timer probe_clock = null
//     string array probe_lines
//     integer probe_n = 0
//     string probe_file = "items580A.txt"
//     unit probe_hero = null
//     string probe_phase = "start"
//     integer array probe_items
//     integer probe_round = 0
// endglobals

function Probe_Init takes nothing returns nothing
    set probe_items[0] = 'sres'
    set probe_items[1] = 'spro'
    set probe_items[2] = 'shas'
    set probe_items[3] = 'sror'
    set probe_items[4] = 'pnvu'
    set probe_items[5] = 'pinv'
endfunction

//===========================================================================
// PROBE (issue #580): which carried items a computer Hero uses, and when. When its first Hero is trained the Hero is
// given six items (probe_items) and three spells follow: quiet (half life, no enemy near, 40 s), fight (four Ogre
// Warriors of Player 1 beside it at full life, 60 s), flight (the Hero at 15% life with the enemies still there,
// 60 s). Logs every item use with the Hero's life and the enemies near it, and the Hero's pack every 10 s.
//===========================================================================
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
    if probe_n < 8000 then
        set probe_lines[probe_n] = "PROBE t=" + R2S(TimerGetElapsed(probe_clock)) + " phase=" + probe_phase + " " + s
        set probe_n = probe_n + 1
    endif
endfunction

function Probe_IsEnemy takes nothing returns boolean
    return GetOwningPlayer(GetFilterUnit()) == Player(0) and GetWidgetLife(GetFilterUnit()) > 0.405
endfunction

function Probe_Enemies takes nothing returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsInRange(g, GetUnitX(probe_hero), GetUnitY(probe_hero), 800.0, Condition(function Probe_IsEnemy))
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        set n = n + 1
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    return n
endfunction

function Probe_HeroState takes nothing returns string
    return "life=" + I2S(R2I(GetWidgetLife(probe_hero))) + "/" + I2S(R2I(GetUnitState(probe_hero, UNIT_STATE_MAX_LIFE))) + " mana=" + I2S(R2I(GetUnitState(probe_hero, UNIT_STATE_MANA))) + " enemies=" + I2S(Probe_Enemies()) + " x=" + I2S(R2I(GetUnitX(probe_hero))) + " y=" + I2S(R2I(GetUnitY(probe_hero)))
endfunction

function Probe_Pack takes nothing returns string
    local integer i = 0
    local string s = ""
    local item it
    loop
        exitwhen i >= 6
        set it = UnitItemInSlot(probe_hero, i)
        if it == null then
            set s = s + " -"
        else
            set s = s + " " + GetItemName(it) + "(" + I2S(GetItemCharges(it)) + ")"
        endif
        set i = i + 1
    endloop
    return s
endfunction

function Probe_UseItem takes nothing returns nothing
    call Probe_Log("use " + GetUnitName(GetTriggerUnit()) + " item=" + GetItemName(GetManipulatedItem()) + " hero " + Probe_HeroState())
endfunction

function Probe_Sample takes nothing returns nothing
    if probe_hero != null then
        call Probe_Log("sample " + Probe_HeroState() + " pack=" + Probe_Pack())
    endif
endfunction

function Probe_Flight takes nothing returns nothing
    set probe_phase = "flight"
    call SetWidgetLife(probe_hero, GetUnitState(probe_hero, UNIT_STATE_MAX_LIFE) * 0.15)
    call Probe_Log("start " + Probe_HeroState())
endfunction

function Probe_Fight takes nothing returns nothing
    local integer i = 0
    set probe_phase = "fight"
    call SetWidgetLife(probe_hero, GetUnitState(probe_hero, UNIT_STATE_MAX_LIFE))
    loop
        exitwhen i >= 4
        call CreateUnit(Player(0), 'nogr', GetUnitX(probe_hero) + 200.0, GetUnitY(probe_hero) + 64.0 * I2R(i), 180.0)
        set i = i + 1
    endloop
    call Probe_Log("start " + Probe_HeroState())
    call TimerStart(CreateTimer(), 60.0, false, function Probe_Flight)
endfunction

function Probe_Quiet takes nothing returns nothing
    local integer i = 0
    set probe_phase = "quiet"
    loop
        exitwhen i >= 6
        call UnitAddItemById(probe_hero, probe_items[i])
        set i = i + 1
    endloop
    call SetWidgetLife(probe_hero, GetUnitState(probe_hero, UNIT_STATE_MAX_LIFE) * 0.5)
    call Probe_Log("start " + Probe_HeroState() + " pack=" + Probe_Pack())
    call TimerStart(CreateTimer(), 40.0, false, function Probe_Fight)
endfunction

function Probe_TrainFinish takes nothing returns nothing
    local unit u = GetTrainedUnit()
    if IsUnitType(u, UNIT_TYPE_HERO) and probe_hero == null then
        set probe_hero = u
        call Probe_Log("hero " + GetUnitName(u))
        call TimerStart(CreateTimer(), 3.0, false, function Probe_Quiet)
    endif
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call MeleeStartingAI()
    call Probe_Init()
    call Probe_Log("init")
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_TRAIN_FINISH, function Probe_TrainFinish)
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_USE_ITEM, function Probe_UseItem)
    call TimerStart(CreateTimer(), 10.0, true, function Probe_Sample)
    call TimerStart(CreateTimer(), 15.0, true, function Probe_Flush)
endfunction

// Runs E and F: the ambush that replaces the fight and the flight (it goes before Probe_Quiet, which starts it).
function Probe_Ambush takes nothing returns nothing
    local integer i = 0
    set probe_round = probe_round + 1
    set probe_phase = "flight" + I2S(probe_round)
    loop
        exitwhen i >= 4
        call CreateUnit(Player(0), 'nogl', GetUnitX(probe_hero) + 160.0, GetUnitY(probe_hero) + 64.0 * I2R(i - 2), 180.0)
        set i = i + 1
    endloop
    call SetWidgetLife(probe_hero, GetUnitState(probe_hero, UNIT_STATE_MAX_LIFE) * 0.2)
    call Probe_Log("start " + Probe_HeroState() + " pack=" + Probe_Pack())
    if probe_round < 3 then
        call TimerStart(CreateTimer(), 50.0, false, function Probe_Ambush)
    endif
endfunction

