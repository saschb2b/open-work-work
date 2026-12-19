// What the AI natives SetProduce and SetUpgrade answer for units, Heroes and researches, and what they start (#2905).
// Each case owns only what it names. The script asks three times, a second apart; a row holds the train, revive and
// research events and the answers in order. Buildings: produce-buildings.j.
// Run with: python3 tools/oww.py parity produce-answers --timeout 400 --import Scripts/produce-answers.ai=tools/parity/probes/produce-answers.ai
// globals
//     integer pa_n = 0
//     integer pa_asks = 0
//     string pa_name = ""
//     string pa_seen = ""
//     integer pa_cmd = 0
//     integer pa_id = 0
//     real pa_wait = 0.0
//     unit pa_maker = null
//     unit pa_peasant = null
// endglobals

function PA_Unit takes integer id, real dx, real dy returns unit
    return CreateUnit(Player(1), id, GetStartLocationX(1) + dx, GetStartLocationY(1) + dy, 270.0)
endfunction

// The first free site of a small grid beside the base; the Peasant walks there before the first ask.
function PA_Build takes integer id returns nothing
    local integer k = 0
    loop
        exitwhen k >= 30
        exitwhen IssueBuildOrderById(pa_peasant, id, GetStartLocationX(1) - 900.0 + 64.0 * ModuloInteger(k, 6), GetStartLocationY(1) - 640.0 - 64.0 * (k / 6))
        set k = k + 1
    endloop
endfunction

function PA_Clear takes player p returns nothing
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

function PA_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    if e == EVENT_PLAYER_UNIT_TRAIN_START then
        set pa_seen = pa_seen + " train"
    elseif e == EVENT_PLAYER_HERO_REVIVE_START then
        set pa_seen = pa_seen + " revive"
    elseif e == EVENT_PLAYER_UNIT_RESEARCH_START then
        set pa_seen = pa_seen + " research"
    endif
endfunction

function PA_Case takes string name, integer cmd, integer id, integer gold, real wait returns nothing
    set pa_name = name
    set pa_cmd = cmd
    set pa_id = id
    set pa_wait = wait
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, gold)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 20000)
endfunction

// Three asks of one case 1 s apart. Each reads the answer of the one before it.
function PA_Ask takes nothing returns nothing
    if pa_asks == 0 then
        set pa_seen = ""
    else
        set pa_seen = pa_seen + " " + GetPlayerName(Player(1))
    endif
    set pa_asks = pa_asks + 1
    if pa_asks < 3 then
        call TimerStart(CreateTimer(), 1.0, false, function PA_Ask)
    endif
    call SetPlayerName(Player(1), "no answer")
    call CommandAI(Player(1), pa_cmd, pa_id)
endfunction

function PA_Read takes nothing returns nothing
    call Preload("PROBE " + pa_name + ":" + pa_seen + " " + GetPlayerName(Player(1)))
    call PA_Clear(Player(1))
endfunction

function PA_Next takes nothing returns nothing
    set pa_n = pa_n + 1
    set pa_asks = 0
    if pa_n == 1 then
        call PA_Case("footman, barracks idle", 1, 'hfoo', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('hbar', 900.0, -500.0)
    elseif pa_n == 2 then
        call PA_Case("footman, barracks trains", 1, 'hfoo', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('hbar', 900.0, -500.0)
        call IssueImmediateOrderById(pa_maker, 'hfoo')
    elseif pa_n == 3 then
        call PA_Case("footman, one barracks of two trains", 1, 'hfoo', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('hbar', 900.0, -500.0)
        call PA_Unit('hbar', 900.0, 100.0)
        call IssueImmediateOrderById(pa_maker, 'hfoo')
    elseif pa_n == 4 then
        call PA_Case("two footmen, two barracks", 2, 'hfoo', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('hbar', 900.0, -500.0)
        call PA_Unit('hbar', 900.0, 100.0)
    elseif pa_n == 5 then
        call PA_Case("two footmen, one barracks", 2, 'hfoo', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('hbar', 900.0, -500.0)
    elseif pa_n == 6 then
        call PA_Case("footman, no gold", 1, 'hfoo', 0, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('hbar', 900.0, -500.0)
    elseif pa_n == 7 then
        call PA_Case("knight, barracks idle", 1, 'hkni', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('hbar', 900.0, -500.0)
    elseif pa_n == 8 then
        call PA_Case("footman, barracks unfinished", 1, 'hfoo', 20000, 4.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Build('hbar')
    elseif pa_n == 9 then
        call PA_Case("footman, no barracks", 1, 'hfoo', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    elseif pa_n == 10 then
        call PA_Case("peasant, hall upgrades", 1, 'hpea', 20000, 1.0)
        set pa_maker = PA_Unit('htow', 0.0, 0.0)
        call IssueImmediateOrderById(pa_maker, 'hkee')
    elseif pa_n == 11 then
        call PA_Case("no such unit", 1, 'zzzz', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    elseif pa_n == 12 then
        call PA_Case("hero, altar idle", 1, 'Hpal', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('halt', 900.0, -500.0)
    elseif pa_n == 13 then
        call PA_Case("hero, new heroes off", 5, 'Hpal', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('halt', 900.0, -500.0)
    elseif pa_n == 14 then
        call PA_Case("hero, altar trains another", 1, 'Hpal', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('halt', 900.0, -500.0)
        call IssueImmediateOrderById(pa_maker, 'Hamg')
    elseif pa_n == 15 then
        call PA_Case("hero, one lives", 1, 'Hpal', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('halt', 900.0, -500.0)
        call PA_Unit('Hpal', 0.0, 900.0)
    elseif pa_n == 16 then
        call PA_Case("hero, altar unfinished", 1, 'Hpal', 20000, 4.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Build('halt')
    elseif pa_n == 17 then
        call PA_Case("hero, no altar", 1, 'Hpal', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    elseif pa_n == 18 then
        call PA_Case("dead hero, altar idle", 1, 'Hpal', 20000, 12.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('halt', 900.0, -500.0)
        call KillUnit(PA_Unit('Hpal', 0.0, 900.0))
    elseif pa_n == 19 then
        call PA_Case("dead hero, altar trains", 1, 'Hpal', 20000, 12.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_maker = PA_Unit('halt', 900.0, -500.0)
        call IssueImmediateOrderById(pa_maker, 'Hamg')
        call KillUnit(PA_Unit('Hpal', 0.0, 900.0))
    elseif pa_n == 20 then
        call PA_Case("dead hero, no altar", 1, 'Hpal', 20000, 12.0)
        call PA_Unit('htow', 0.0, 0.0)
        call KillUnit(PA_Unit('Hpal', 0.0, 900.0))
    elseif pa_n == 21 then
        call PA_Case("backpack, hall idle", 4, 'Rhpm', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    elseif pa_n == 22 then
        call PA_Case("backpack, hall trains", 4, 'Rhpm', 20000, 1.0)
        set pa_maker = PA_Unit('htow', 0.0, 0.0)
        call IssueImmediateOrderById(pa_maker, 'hpea')
    elseif pa_n == 23 then
        call PA_Case("swords, smith idle", 4, 'Rhme', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        call PA_Unit('hbla', 900.0, -500.0)
    elseif pa_n == 24 then
        call PA_Case("swords, no smith", 4, 'Rhme', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("produce-answers.txt")
        return
    endif
    call TimerStart(CreateTimer(), pa_wait, false, function PA_Ask)
    call TimerStart(CreateTimer(), pa_wait + 3.0, false, function PA_Read)
    call TimerStart(CreateTimer(), pa_wait + 3.5, false, function PA_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call PA_Clear(Player(1))
    // The camp beside this start hits the Peasants.
    call PA_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_TRAIN_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_HERO_REVIVE_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_RESEARCH_START, null)
    call TriggerAddAction(t, function PA_Event)
    call StartMeleeAI(Player(1), "Scripts\\produce-answers.ai")
    call TimerStart(CreateTimer(), 2.0, false, function PA_Next)
endfunction
