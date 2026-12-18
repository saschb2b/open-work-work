// What a Town Hall takes while it upgrades to a Keep, from scripted orders and from the AI natives (#2886).
// Run with: python3 tools/oww.py parity upgrading-hall --import Scripts/upgrading-hall.ai=tools/parity/probes/upgrading-hall.ai
// globals
//     unit probe_hall = null
//     unit probe_idle = null
//     unit probe_ai = null
//     unit probe_site = null
//     unit probe_altar = null
//     unit probe_hero = null
// endglobals

function Probe_Order takes unit u, integer id, string what returns nothing
    if IssueImmediateOrderById(u, id) then
        call Preload("PROBE " + what + " accepted")
    else
        call Preload("PROBE " + what + " rejected")
    endif
endfunction

function Probe_Revive takes unit u, string what returns nothing
    if IssueTargetOrder(u, "revive", probe_hero) then
        call Preload("PROBE " + what + " accepted")
    else
        call Preload("PROBE " + what + " rejected")
    endif
endfunction

function Probe_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string p = "PROBE player " + I2S(GetPlayerId(GetTriggerPlayer()))
    if e == EVENT_PLAYER_UNIT_TRAIN_START then
        call Preload(p + " train start")
    elseif e == EVENT_PLAYER_UNIT_RESEARCH_START then
        call Preload(p + " research start")
    elseif e == EVENT_PLAYER_UNIT_UPGRADE_START then
        call Preload(p + " upgrade start")
    elseif e == EVENT_PLAYER_UNIT_UPGRADE_FINISH then
        call Preload(p + " upgrade finish")
    endif
endfunction

function Probe_Site takes nothing returns nothing
    if GetUnitTypeId(GetConstructingStructure()) == 'halt' then
        set probe_altar = GetConstructingStructure()
    else
        set probe_site = GetConstructingStructure()
    endif
endfunction

function Probe_End takes nothing returns nothing
    call Preload("PROBE ai " + GetPlayerName(Player(1)))
    if probe_site != null then
        call Preload("PROBE mill begun")
    endif
    if probe_altar != null then
        call Preload("PROBE altar begun")
    endif
    call Probe_Order(probe_site, 'Rhlh', "unfinished mill research")
    call Probe_Order(CreateUnit(Player(0), 'hlum', GetStartLocationX(0) - 900.0, GetStartLocationY(0), 270.0), 'Rhlh', "finished mill research")
    call Probe_Revive(probe_altar, "unfinished altar revive")
    call Probe_Revive(CreateUnit(Player(0), 'halt', GetStartLocationX(0), GetStartLocationY(0) + 1500.0, 270.0), "finished altar revive")
    call Preload("PROBE done S end")
    call PreloadGenEnd("upgrading-hall.txt")
endfunction

function Probe_Finish takes nothing returns nothing
    call Preload("PROBE ai " + GetPlayerName(Player(1)))
    call UnitSetUpgradeProgress(probe_hall, 100)
    call UnitSetUpgradeProgress(probe_ai, 100)
    call Probe_Order(probe_hall, 'Rhpm', "keep research")
    call TimerStart(CreateTimer(), 12.0, false, function Probe_End)
endfunction

// A Peasant begins a building which takes far longer than the probe.
function Probe_Build takes integer id, real top returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    local unit worker = CreateUnit(Player(0), 'hpea', x - 400.0, y + top - 300.0, 270.0)
    local integer k = 0
    loop
        exitwhen k >= 100
        exitwhen IssueBuildOrderById(worker, id, x - 960.0 + 192.0 * ModuloInteger(k, 10), y + top - 192.0 * (k / 10))
        set k = k + 1
    endloop
endfunction

function Probe_Orders takes nothing returns nothing
    call KillUnit(probe_hero)
    call Probe_Build('hlum', 960.0)
    call Probe_Build('halt', 576.0)
    call Probe_Order(probe_hall, 'hkee', "hall upgrade")
    call Probe_Order(probe_hall, 'Rhpm', "upgrading hall research")
    call Probe_Order(probe_hall, 'hpea', "upgrading hall train")
    call Probe_Order(probe_hall, 'hkee', "upgrading hall upgrade")
    call Probe_Order(probe_idle, 'hpea', "idle hall train")
    call Probe_Order(probe_idle, 'hkee', "training hall upgrade")
    call StartMeleeAI(Player(1), "Scripts\\upgrading-hall.ai")
    call TimerStart(CreateTimer(), 5.0, false, function Probe_Finish)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i > 1
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 20000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 20000)
        // Backpack needs an Arcane Vault.
        call CreateUnit(Player(i), 'hvlt', GetStartLocationX(i) + 700.0, GetStartLocationY(i), 270.0)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_TRAIN_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_RESEARCH_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_UPGRADE_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_UPGRADE_FINISH, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Probe_Event)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function Probe_Site)
    set probe_hall = CreateUnit(Player(0), 'htow', x, y, 270.0)
    set probe_idle = CreateUnit(Player(0), 'htow', x, y - 900.0, 270.0)
    set probe_hero = CreateUnit(Player(0), 'Hpal', x, y + 700.0, 270.0)
    set probe_ai = CreateUnit(Player(1), 'htow', GetStartLocationX(1), GetStartLocationY(1), 270.0)
    call TimerStart(CreateTimer(), 2.0, false, function Probe_Orders)
endfunction
