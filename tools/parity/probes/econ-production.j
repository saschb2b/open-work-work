// Production probe: train, research, upgrade, construct, repair and their cancels for Player 0 (Human) on Lost Temple,
// plus training without food for Player 1. Neutral hostiles removed. Player 0 has 20000 gold and lumber, 6 Farms.
// Rows: "e <t> <event> <type> gold=<n> lumber=<n>" for each train/research/upgrade/construct event, "r <t> <what>"
// for order returns, "g <t> <player> gold=.. lumber=.." on every resource change (0.05 s poll), "h <t> <name> life=.."
// for the repaired and power-built sites each second, "b <name> x y" for created buildings.
// globals
//     timer probe_clock = null
//     integer array probe_g
//     integer array probe_w
//     unit probe_bar = null
//     unit probe_th1 = null
//     unit probe_th2 = null
//     unit probe_bla = null
//     unit probe_lum = null
//     unit probe_farm = null
//     unit probe_site2 = null
//     unit probe_p1bar = null
//     unit array probe_pea
//     integer probe_step = 0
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
        set s = "construct-start " + UnitId2String(GetUnitTypeId(GetConstructingStructure())) + " life=" + I2S(R2I(GetUnitState(GetConstructingStructure(), UNIT_STATE_LIFE)))
        if probe_site2 == null and GetUnitTypeId(GetConstructingStructure()) == 'hhou' and GetUnitX(GetConstructingStructure()) > 1000.0 then
            set probe_site2 = GetConstructingStructure()
        endif
    elseif e == EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL then
        set s = "construct-cancel " + UnitId2String(GetUnitTypeId(GetCancelledStructure()))
    elseif e == EVENT_PLAYER_UNIT_CONSTRUCT_FINISH then
        set s = "construct-finish " + UnitId2String(GetUnitTypeId(GetConstructedStructure())) + " x=" + I2S(R2I(GetUnitX(GetConstructedStructure())))
    endif
    call Preload("PROBE e " + Probe_T() + " p" + I2S(p) + " " + s + " " + Probe_Purse(p))
endfunction

function Probe_Poll takes nothing returns nothing
    local integer p = 0
    local integer g
    local integer w
    loop
        exitwhen p > 1
        set g = GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD)
        set w = GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER)
        if g != probe_g[p] or w != probe_w[p] then
            call Preload("PROBE g " + Probe_T() + " p" + I2S(p) + " dg=" + I2S(g - probe_g[p]) + " dw=" + I2S(w - probe_w[p]) + " " + Probe_Purse(p))
            set probe_g[p] = g
            set probe_w[p] = w
        endif
        set p = p + 1
    endloop
endfunction

function Probe_R takes string what, boolean b returns nothing
    call Preload("PROBE r " + Probe_T() + " " + what + " " + Probe_B(b))
endfunction

function Probe_Bld takes player p, integer id, real x, real y, string name returns unit
    local unit u = CreateUnit(p, id, x, y, 270.0)
    call Preload("PROBE b " + name + " x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
    return u
endfunction

function Probe_Life takes unit u, string name returns nothing
    call Preload("PROBE h " + Probe_T() + " " + name + " life=" + R2SW(GetUnitState(u, UNIT_STATE_LIFE), 1, 1) + "/" + I2S(R2I(GetUnitState(u, UNIT_STATE_MAX_LIFE))) + " order=" + I2S(GetUnitCurrentOrder(u)))
endfunction

function Probe_Step takes nothing returns nothing
    set probe_step = probe_step + 1
    if probe_step == 1 then
        // 1 s
        call Probe_R("train hfoo 1", IssueImmediateOrderById(probe_bar, 'hfoo'))
        call Probe_R("train hfoo 2", IssueImmediateOrderById(probe_bar, 'hfoo'))
        call Probe_R("train hfoo 3", IssueImmediateOrderById(probe_bar, 'hfoo'))
        call Probe_R("train hkni", IssueImmediateOrderById(probe_bar, 'hkni'))
        call Probe_R("train hrif", IssueImmediateOrderById(probe_bar, 'hrif'))
        call Probe_R("train hpea", IssueImmediateOrderById(probe_th1, 'hpea'))
        call Probe_R("research Rhme", IssueImmediateOrderById(probe_bla, 'Rhme'))
        call Probe_R("research Rhar", IssueImmediateOrderById(probe_bla, 'Rhar'))
        call Probe_R("research Rhlh", IssueImmediateOrderById(probe_lum, 'Rhlh'))
        call Probe_R("upgrade hkee", IssueImmediateOrderById(probe_th2, 'hkee'))
        call Probe_R("build hhou single", IssueBuildOrderById(probe_pea[0], 'hhou', 640.0, -1664.0))
        call Probe_R("build hhou pair", IssueBuildOrderById(probe_pea[1], 'hhou', 1280.0, -1664.0))
        call Probe_R("build hgtw nomill", IssueBuildOrderById(probe_pea[3], 'hwtw', 1920.0, -1664.0))
        call Probe_R("build hcas", IssueBuildOrderById(probe_pea[4], 'hars', 0.0, -2304.0))
        call SetUnitState(probe_farm, UNIT_STATE_LIFE, GetUnitState(probe_farm, UNIT_STATE_MAX_LIFE) * 0.5)
        call Probe_R("repair farm", IssueTargetOrder(probe_pea[2], "repair", probe_farm))
        call Probe_R("p1 train hfoo nofood", IssueImmediateOrderById(probe_p1bar, 'hfoo'))
        call TimerStart(GetExpiredTimer(), 2.0, false, function Probe_Step)
    elseif probe_step == 2 then
        // 3 s: the pair's helper joins the site
        if probe_site2 != null then
            call Probe_R("help site2", IssueTargetOrder(probe_pea[5], "repair", probe_site2))
        else
            call Probe_R("help site2 nosite", false)
        endif
        call TimerStart(GetExpiredTimer(), 3.0, false, function Probe_Step)
    elseif probe_step == 3 then
        // 6 s: cancel the last queued footman, the lumber research
        call Probe_R("cancel bar", IssueImmediateOrderById(probe_bar, 851976))
        call Probe_R("cancel lum", IssueImmediateOrderById(probe_lum, 851976))
        call TimerStart(GetExpiredTimer(), 14.0, false, function Probe_Step)
    elseif probe_step == 4 then
        // 20 s: cancel the keep upgrade, give Player 1 a Farm
        call Probe_R("cancel th2", IssueImmediateOrderById(probe_th2, 851976))
        call Probe_Bld(Player(1), 'hhou', -1920.0, 1536.0, "p1farm")
        call TimerStart(GetExpiredTimer(), 100.0, false, function Probe_Step)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("econ-production.txt")
    endif
endfunction

function Probe_Second takes nothing returns nothing
    call Probe_Life(probe_farm, "farm")
    if probe_site2 != null then
        call Probe_Life(probe_site2, "site2")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger t = CreateTrigger()
    local player p = Player(0)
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
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    set probe_g[0] = 20000
    set probe_w[0] = 20000
    set probe_g[1] = 1000
    set probe_w[1] = 1000
    set probe_th1 = Probe_Bld(p, 'htow', 1280.0, -6848.0, "th1")
    set probe_th2 = Probe_Bld(p, 'htow', -1280.0, -2560.0, "th2")
    set probe_bar = Probe_Bld(p, 'hbar', 0.0, -3200.0, "bar")
    set probe_bla = Probe_Bld(p, 'hbla', 768.0, -3200.0, "bla")
    set probe_lum = Probe_Bld(p, 'hlum', 1536.0, -3200.0, "lum")
    set probe_farm = Probe_Bld(p, 'hhou', -640.0, -1664.0, "farm")
    loop
        exitwhen i >= 5
        call Probe_Bld(p, 'hhou', 2304.0 + 256.0 * i, -3840.0, "farm" + I2S(i))
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= 6
        set probe_pea[i] = CreateUnit(p, 'hpea', -640.0 + 640.0 * ModuloInteger(i, 3), -1300.0 - 600.0 * (i / 3), 270.0)
        set i = i + 1
    endloop
    set probe_p1bar = Probe_Bld(Player(1), 'hbar', -1920.0, 2304.0, "p1bar")
    set i = 0
    loop
        exitwhen i > 1
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_TRAIN_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_TRAIN_CANCEL, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_RESEARCH_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_RESEARCH_CANCEL, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_RESEARCH_FINISH, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_UPGRADE_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_UPGRADE_CANCEL, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_UPGRADE_FINISH, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function Probe_Ev)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.05, true, function Probe_Poll)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Second)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Step)
endfunction
