// On which of a computer's passes each producer gets its next order (#2342). The script looks every two seconds, and
// the second a training, research or upgrade is due on is often a pass: 1.29.2 ends it up to 5 ms before or after that
// pass, as its clock's steps fall (docs/games/warcraft-3/tick-clock.md). One row per order, and the second it was given.
// Run with: python3 tools/oww.py parity production-ticks --timeout 900 --import Scripts/production-ticks.ai=tools/parity/probes/production-ticks.ai
// globals
//     timer pt_clock = null
//     integer pt_turn = 0
//     string array pt_name
//     integer array pt_count
//     integer pt_names = 0
// endglobals

function PT_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

// Numbers each kind's orders, so a row is found again when another one is missing.
function PT_Row takes string name returns nothing
    local integer i = 0
    loop
        exitwhen i == pt_names or pt_name[i] == name
        set i = i + 1
    endloop
    if i == pt_names then
        set pt_name[i] = name
        set pt_names = pt_names + 1
    endif
    set pt_count[i] = pt_count[i] + 1
    call Preload("PROBE " + name + " " + I2S(pt_count[i]) + ": " + I2S(R2I(pt_turn * 50.0 + TimerGetElapsed(pt_clock) + 0.5)))
endfunction

function PT_Train takes nothing returns nothing
    local integer id = GetTrainedUnitType()
    if id == 'hfoo' then
        call PT_Row("Footman")
    elseif id == 'hrif' then
        call PT_Row("Rifleman")
    else
        call PT_Row("Hero")
    endif
endfunction

function PT_Research takes nothing returns nothing
    call PT_Row("Research")
endfunction

function PT_Upgrade takes nothing returns nothing
    call PT_Row("Hall")
endfunction

function PT_Turn takes nothing returns nothing
    set pt_turn = pt_turn + 1
endfunction

function PT_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("production-ticks.txt")
endfunction

function PT_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call PT_Clear(Player(1))
    call PT_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 900000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 900000)
    call CreateUnit(Player(1), 'htow', x, y, 270.0)
    call CreateUnit(Player(1), 'hbla', x + 900.0, y + 500.0, 270.0)
    call CreateUnit(Player(1), 'halt', x + 900.0, y + 900.0, 270.0)
    call CreateUnit(Player(1), 'hbar', x + 900.0, y, 270.0)
    call CreateUnit(Player(1), 'hbar', x + 900.0, y - 500.0, 270.0)
    loop
        exitwhen i == 14
        call CreateUnit(Player(1), 'hhou', x - 700.0 + 192.0 * ModuloInteger(i, 7), y - 900.0 - 192.0 * (i / 7), 270.0)
        set i = i + 1
    endloop
    call PT_On(EVENT_PLAYER_UNIT_TRAIN_START, function PT_Train)
    call PT_On(EVENT_PLAYER_UNIT_RESEARCH_START, function PT_Research)
    call PT_On(EVENT_PLAYER_UNIT_UPGRADE_START, function PT_Upgrade)
    set pt_clock = CreateTimer()
    call TimerStart(pt_clock, 50.0, true, function PT_Turn)
    call StartMeleeAI(Player(1), "Scripts\\production-ticks.ai")
    call TimerStart(CreateTimer(), 285.5, false, function PT_End)
endfunction
