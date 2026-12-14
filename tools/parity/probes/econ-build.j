// Construction probe on Lost Temple (neutral hostiles removed): build times, power building, requirements, the
// builders' state and cancel refunds for each race from its standard melee start (5000 gold and lumber each).
// Player 0: Peasants build a Farm, a Barracks, a Scout Tower and an Altar; two more Peasants repair the Barracks site;
// a Peasant tries a Guard Tower (hgtw needs a Lumber Mill) and an Arcane Sanctum (needs a Keep). Player 1: a Peon builds
// a Burrow and a War Mill. Player 2: an Acolyte summons a Ziggurat and another a Graveyard. Player 3: a Wisp builds a
// Moon Well, another an Ancient of War. At 10 s Player 2's Graveyard and Player 3's Ancient of War are cancelled.
// Rows: "e" events as in econ-production.j, "r" order returns, "s <t> site=<n> life=.. max=.." each 5 s for every
// site, "u <t> <name> alive hidden order x y" for each builder each 5 s.
// globals
//     timer probe_clock = null
//     unit array probe_site
//     integer probe_ns = 0
//     unit array probe_bu
//     string array probe_bn
//     integer probe_nb = 0
//     integer probe_tick = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_Purse takes integer p returns string
    return "gold=" + I2S(GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD)) + " lumber=" + I2S(GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER)) + " food=" + I2S(GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_FOOD_USED)) + "/" + I2S(GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_FOOD_CAP))
endfunction

function Probe_Ev takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "?"
    local integer p = GetPlayerId(GetTriggerPlayer())
    if e == EVENT_PLAYER_UNIT_TRAIN_START then
        set s = "train-start " + UnitId2String(GetTrainedUnitType())
    elseif e == EVENT_PLAYER_UNIT_TRAIN_CANCEL then
        set s = "train-cancel " + UnitId2String(GetTrainedUnitType())
    elseif e == EVENT_PLAYER_UNIT_TRAIN_FINISH then
        set s = "train-finish " + UnitId2String(GetUnitTypeId(GetTrainedUnit()))
    elseif e == EVENT_PLAYER_UNIT_RESEARCH_START then
        set s = "research-start " + I2S(GetResearched())
    elseif e == EVENT_PLAYER_UNIT_RESEARCH_CANCEL then
        set s = "research-cancel " + I2S(GetResearched())
    elseif e == EVENT_PLAYER_UNIT_RESEARCH_FINISH then
        set s = "research-finish " + I2S(GetResearched())
    elseif e == EVENT_PLAYER_UNIT_UPGRADE_START then
        set s = "upgrade-start " + UnitId2String(GetUnitTypeId(GetTriggerUnit()))
    elseif e == EVENT_PLAYER_UNIT_UPGRADE_CANCEL then
        set s = "upgrade-cancel " + UnitId2String(GetUnitTypeId(GetTriggerUnit()))
    elseif e == EVENT_PLAYER_UNIT_UPGRADE_FINISH then
        set s = "upgrade-finish " + UnitId2String(GetUnitTypeId(GetTriggerUnit()))
    elseif e == EVENT_PLAYER_UNIT_CONSTRUCT_START then
        set s = "construct-start " + UnitId2String(GetUnitTypeId(GetConstructingStructure())) + " life=" + I2S(R2I(GetUnitState(GetConstructingStructure(), UNIT_STATE_LIFE))) + " site=" + I2S(probe_ns)
        set probe_site[probe_ns] = GetConstructingStructure()
        set probe_ns = probe_ns + 1
    elseif e == EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL then
        set s = "construct-cancel " + UnitId2String(GetUnitTypeId(GetCancelledStructure()))
    elseif e == EVENT_PLAYER_UNIT_CONSTRUCT_FINISH then
        set s = "construct-finish " + UnitId2String(GetUnitTypeId(GetConstructedStructure())) + " x=" + I2S(R2I(GetUnitX(GetConstructedStructure())))
    endif
    call Preload("PROBE e " + Probe_T() + " p" + I2S(p) + " " + s + " " + Probe_Purse(p))
endfunction

function Probe_R takes string what, boolean b returns nothing
    call Preload("PROBE r " + Probe_T() + " " + what + " " + Probe_B(b))
endfunction


function Probe_Builder takes integer p, integer id, string name returns unit
    local unit u = CreateUnit(Player(p), id, GetStartLocationX(p), GetStartLocationY(p) - 350.0, 270.0)
    set probe_bu[probe_nb] = u
    set probe_bn[probe_nb] = name
    set probe_nb = probe_nb + 1
    return u
endfunction

function Probe_Build takes integer k, integer id, real dx, real dy returns nothing
    local integer p = GetPlayerId(GetOwningPlayer(probe_bu[k]))
    call Probe_R("build " + probe_bn[k] + " " + UnitId2String(id), IssueBuildOrderById(probe_bu[k], id, GetStartLocationX(p) + dx, GetStartLocationY(p) + dy))
endfunction

function Probe_Look takes nothing returns nothing
    local integer k = 0
    loop
        exitwhen k >= probe_ns
        call Preload("PROBE s " + Probe_T() + " site=" + I2S(k) + " " + UnitId2String(GetUnitTypeId(probe_site[k])) + " life=" + R2SW(GetUnitState(probe_site[k], UNIT_STATE_LIFE), 1, 1) + " max=" + I2S(R2I(GetUnitState(probe_site[k], UNIT_STATE_MAX_LIFE))))
        set k = k + 1
    endloop
    set k = 0
    loop
        exitwhen k >= probe_nb
        call Preload("PROBE u " + Probe_T() + " " + probe_bn[k] + " alive=" + Probe_B(GetWidgetLife(probe_bu[k]) > 0.405) + " hid=" + Probe_B(IsUnitHidden(probe_bu[k])) + " ord=" + OrderId2String(GetUnitCurrentOrder(probe_bu[k])) + " x=" + I2S(R2I(GetUnitX(probe_bu[k]))) + " y=" + I2S(R2I(GetUnitY(probe_bu[k]))))
        set k = k + 1
    endloop
endfunction

function Probe_SiteOf takes integer id, integer p returns unit
    local integer k = 0
    loop
        exitwhen k >= probe_ns
        if GetUnitTypeId(probe_site[k]) == id and GetOwningPlayer(probe_site[k]) == Player(p) then
            return probe_site[k]
        endif
        set k = k + 1
    endloop
    return null
endfunction

function Probe_Tick takes nothing returns nothing
    set probe_tick = probe_tick + 1
    if probe_tick == 1 then
        call Probe_Build(0, 'hhou', 0.0, 900.0)
        call Probe_Build(1, 'hbar', 500.0, 900.0)
        call Probe_Build(2, 'hwtw', -500.0, 900.0)
        call Probe_Build(3, 'halt', 0.0, 1400.0)
        call Probe_Build(6, 'hgtw', 500.0, 1400.0)
        call Probe_Build(6, 'hars', -500.0, 1400.0)
        call Probe_Build(7, 'otrb', 700.0, 0.0)
        call Probe_Build(8, 'ofor', 700.0, 500.0)
        call Probe_Build(9, 'uzig', 400.0, -500.0)
        call Probe_Build(10, 'ugrv', -400.0, -600.0)
        call Probe_Build(11, 'emow', -500.0, -500.0)
        call Probe_Build(12, 'eaom', -500.0, 300.0)
    elseif probe_tick == 3 then
        call Probe_R("help1", IssueTargetOrder(probe_bu[4], "repair", Probe_SiteOf('hbar', 0)))
        call Probe_R("help2", IssueTargetOrder(probe_bu[5], "repair", Probe_SiteOf('hbar', 0)))
    elseif probe_tick == 10 then
        call Probe_R("cancel ugrv", IssueImmediateOrderById(Probe_SiteOf('ugrv', 2), 851976))
        call Probe_R("cancel eaom", IssueImmediateOrderById(Probe_SiteOf('eaom', 3), 851976))
    elseif probe_tick == 120 then
        call Probe_Look()
        call Preload("PROBE done S end")
        call PreloadGenEnd("econ-build.txt")
        call PauseTimer(GetExpiredTimer())
    endif
    if ModuloInteger(probe_tick, 5) == 0 then
        call Probe_Look()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call CreateUnit(Player(0), 'htow', GetStartLocationX(0), GetStartLocationY(0), 270.0)
    call CreateUnit(Player(1), 'ogre', GetStartLocationX(1), GetStartLocationY(1), 270.0)
    call MeleeStartingUnitsUndead(Player(2), GetStartLocationLoc(2), false, false, false)
    call CreateUnit(Player(3), 'etol', GetStartLocationX(3), GetStartLocationY(3), 270.0)
    // 0-6 Peasants, 7-8 Peons, 9-10 Acolytes, 11-12 Wisps
    loop
        exitwhen i > 6
        call Probe_Builder(0, 'hpea', "pea" + I2S(i))
        set i = i + 1
    endloop
    call Probe_Builder(1, 'opeo', "peo0")
    call Probe_Builder(1, 'opeo', "peo1")
    call Probe_Builder(2, 'uaco', "aco0")
    call Probe_Builder(2, 'uaco', "aco1")
    call Probe_Builder(3, 'ewsp', "wsp0")
    call Probe_Builder(3, 'ewsp', "wsp1")
    set i = 0
    loop
        exitwhen i > 3
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Probe_Ev)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
endfunction
