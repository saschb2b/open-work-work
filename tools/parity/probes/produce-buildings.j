// What the AI native SetProduce answers for buildings, and where it sends a worker (#2905). Each case owns only what it
// names. The script asks three times, two seconds apart; a row holds the ordered sites (from the start location), the
// upgrades begun and the answers in order. "farm barracks altar" asks for all three at once. Units: produce-answers.j.
// Run with: python3 tools/oww.py parity produce-buildings --timeout 400 --import Scripts/produce-answers.ai=tools/parity/probes/produce-answers.ai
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

function PA_Mine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'ngol' and IsUnitInRange(GetEnumUnit(), pa_peasant, 1500.0) then
        call IssueTargetOrder(pa_peasant, "harvest", GetEnumUnit())
    endif
endfunction

function PA_Gather takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), null)
    call ForGroup(g, function PA_Mine)
    call DestroyGroup(g)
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
    if e == EVENT_PLAYER_UNIT_UPGRADE_START then
        set pa_seen = pa_seen + " upgrade"
    elseif GetIssuedOrderId() >= 'a000' then
        set pa_seen = pa_seen + " site " + I2S(R2I(GetOrderPointX() - GetStartLocationX(1))) + "," + I2S(R2I(GetOrderPointY() - GetStartLocationY(1)))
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

// Three asks of one case 2 s apart. Each reads the answer of the one before it.
function PA_Ask takes nothing returns nothing
    if pa_asks == 0 then
        set pa_seen = ""
    else
        set pa_seen = pa_seen + " " + GetPlayerName(Player(1))
    endif
    set pa_asks = pa_asks + 1
    if pa_asks < 3 then
        call TimerStart(CreateTimer(), 2.0, false, function PA_Ask)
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
        call PA_Case("farm, peasant idle", 1, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
    elseif pa_n == 2 then
        call PA_Case("farm, two peasants", 1, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Unit('hpea', -300.0, -600.0)
    elseif pa_n == 3 then
        call PA_Case("farm, three peasants", 1, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Unit('hpea', -300.0, -600.0)
        call PA_Unit('hpea', -200.0, -700.0)
    elseif pa_n == 4 then
        call PA_Case("two farms, three peasants", 2, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Unit('hpea', -300.0, -600.0)
        call PA_Unit('hpea', -200.0, -700.0)
    elseif pa_n == 5 then
        call PA_Case("farm barracks altar, peasant idle", 3, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
    elseif pa_n == 6 then
        call PA_Case("farm barracks altar, five peasants", 3, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Unit('hpea', -300.0, -600.0)
        call PA_Unit('hpea', -200.0, -700.0)
        call PA_Unit('hpea', -100.0, -700.0)
        call PA_Unit('hpea', 0.0, -700.0)
    elseif pa_n == 7 then
        call PA_Case("farm, peasant builds", 1, 'hhou', 20000, 4.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Build('hbar')
    elseif pa_n == 8 then
        call PA_Case("farm, one of two builds", 1, 'hhou', 20000, 4.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Unit('hpea', -300.0, -600.0)
        call PA_Build('hbar')
    elseif pa_n == 9 then
        call PA_Case("farm, peasant mines", 1, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call PA_Gather()
    elseif pa_n == 10 then
        call PA_Case("farm, peasant walks", 1, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
        call IssuePointOrder(pa_peasant, "move", GetStartLocationX(1) + 2000.0, GetStartLocationY(1) - 1500.0)
    elseif pa_n == 11 then
        call PA_Case("farm, no worker", 1, 'hhou', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    elseif pa_n == 12 then
        call PA_Case("farm, no hall", 1, 'hhou', 20000, 1.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
    elseif pa_n == 13 then
        call PA_Case("sanctum, peasant idle", 1, 'hars', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
    elseif pa_n == 14 then
        call PA_Case("second hall, peasant idle", 1, 'htow', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        set pa_peasant = PA_Unit('hpea', -400.0, -500.0)
    elseif pa_n == 15 then
        call PA_Case("keep, hall idle", 1, 'hkee', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    elseif pa_n == 16 then
        call PA_Case("keep, hall trains", 1, 'hkee', 20000, 1.0)
        set pa_maker = PA_Unit('htow', 0.0, 0.0)
        call IssueImmediateOrderById(pa_maker, 'hpea')
    elseif pa_n == 17 then
        call PA_Case("keep, no gold", 1, 'hkee', 0, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
    elseif pa_n == 18 then
        call PA_Case("castle, keep without altar", 1, 'hcas', 20000, 1.0)
        call PA_Unit('hkee', 0.0, 0.0)
    elseif pa_n == 19 then
        call PA_Case("castle, keep with altar", 1, 'hcas', 20000, 1.0)
        call PA_Unit('hkee', 0.0, 0.0)
        call PA_Unit('halt', 900.0, -500.0)
    elseif pa_n == 20 then
        call PA_Case("guard tower, mill", 1, 'hgtw', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        call PA_Unit('hlum', 900.0, 100.0)
        call PA_Unit('hwtw', 900.0, -500.0)
    elseif pa_n == 21 then
        call PA_Case("guard tower, no tower", 1, 'hgtw', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        call PA_Unit('hlum', 900.0, 100.0)
    elseif pa_n == 22 then
        call PA_Case("cannon tower, tower upgrades", 1, 'hctw', 20000, 1.0)
        call PA_Unit('htow', 0.0, 0.0)
        call PA_Unit('hlum', 900.0, 100.0)
        call PA_Unit('hbla', 600.0, 700.0)
        set pa_maker = PA_Unit('hwtw', 900.0, -500.0)
        call IssueImmediateOrderById(pa_maker, 'hgtw')
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("produce-buildings.txt")
        return
    endif
    call TimerStart(CreateTimer(), pa_wait, false, function PA_Ask)
    call TimerStart(CreateTimer(), pa_wait + 5.0, false, function PA_Read)
    call TimerStart(CreateTimer(), pa_wait + 5.5, false, function PA_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call PA_Clear(Player(1))
    // The camp beside this start hits the Peasants.
    call PA_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_UPGRADE_START, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(t, function PA_Event)
    call StartMeleeAI(Player(1), "Scripts\\produce-answers.ai")
    call TimerStart(CreateTimer(), 2.0, false, function PA_Next)
endfunction
