//===========================================================================
// PROBE (#3128): which ability an order casts when a unit has two with the same order. Lost Temple without its creeps, in
// the open south-west. Twenty carriers at once, each a Priest of Player 0 given two abilities in the order named,
// 300 from its target; the order is given at 0.5 s and again at 3.0 s at a second target beside the first.
// Rows: scene | first order's answer, the spell whose EFFECT came, mana left | the same for the second order.
// globals
//     unit array so_caster
//     unit array so_first
//     unit array so_second
//     string array so_row
//     string array so_order
//     string array so_cast
//     integer so_used = 0
//     integer so_round = 0
// endglobals
//===========================================================================
function SO_Id takes integer id returns string
    local string all = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    local string low = "abcdefghijklmnopqrstuvwxyz"
    local string s = ""
    local integer i = 0
    local integer c
    loop
        exitwhen i == 4
        set c = id - id / 256 * 256
        set id = id / 256
        if c >= 97 then
            set s = SubString(low, c - 97, c - 96) + s
        elseif c >= 65 then
            set s = SubString(all, c - 65, c - 64) + s
        else
            set s = I2S(c - 48) + s
        endif
        set i = i + 1
    endloop
    return s
endfunction

function SO_Cast takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if GetTriggerUnit() == so_caster[i] then
        set so_cast[i] = so_cast[i] + " " + SO_Id(GetSpellAbilityId())
    endif
endfunction

// side: whose the targets are, 0 own, 1 an enemy's
function SO_Add takes string name, integer carrier, integer a, integer b, string order, real mana, integer side returns nothing
    local integer i = so_used
    local real x = -4750.0 + 700.0 * I2R(i - i / 3 * 3)
    local real y = -2600.0 + 420.0 * I2R(i / 3)
    set so_used = i + 1
    set so_caster[i] = CreateUnit(Player(0), carrier, x, y, 0.0)
    set so_first[i] = CreateUnit(Player(side), 'hfoo', x + 260.0, y, 180.0)
    set so_second[i] = CreateUnit(Player(side), 'hfoo', x + 260.0, y + 120.0, 180.0)
    call SetUnitUserData(so_caster[i], i)
    call UnitAddAbility(so_caster[i], 'Abun')
    call UnitAddAbility(so_first[i], 'Abun')
    call UnitAddAbility(so_second[i], 'Abun')
    if a != 0 then
        call UnitAddAbility(so_caster[i], a)
    endif
    if b != 0 then
        call UnitAddAbility(so_caster[i], b)
    endif
    call SetUnitState(so_caster[i], UNIT_STATE_MANA, mana)
    set so_order[i] = order
    set so_row[i] = name
    set so_cast[i] = ""
endfunction

function SO_Order takes nothing returns nothing
    local integer i = 0
    local unit t
    local boolean ok
    set so_round = so_round + 1
    loop
        exitwhen i == so_used
        if so_round == 2 then
            set so_row[i] = so_row[i] + so_cast[i] + " " + I2S(R2I(GetUnitState(so_caster[i], UNIT_STATE_MANA)))
            set so_cast[i] = ""
            set t = so_second[i]
        else
            set t = so_first[i]
        endif
        if so_order[i] == "stomp" then
            set ok = IssueImmediateOrder(so_caster[i], so_order[i])
        else
            set ok = IssueTargetOrder(so_caster[i], so_order[i], t)
        endif
        if ok then
            set so_row[i] = so_row[i] + " | yes"
        else
            set so_row[i] = so_row[i] + " | no"
        endif
        set i = i + 1
    endloop
    set t = null
endfunction

function SO_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == so_used
        call Preload("PROBE " + so_row[i] + so_cast[i] + " " + I2S(R2I(GetUnitState(so_caster[i], UNIT_STATE_MANA))))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("shared-orders.txt")
endfunction

function SO_Start takes nothing returns nothing
    call SO_Add("both: ACsw Aslo", 'hmpr', 'ACsw', 'Aslo', "slow", 200.0, 1)
    call SO_Add("both: Aslo ACsw", 'hmpr', 'Aslo', 'ACsw', "slow", 200.0, 1)
    call SO_Add("both: ACcs Acrs", 'hmpr', 'ACcs', 'Acrs', "curse", 200.0, 1)
    call SO_Add("both: Acrs ACcs", 'hmpr', 'Acrs', 'ACcs', "curse", 200.0, 1)
    call SO_Add("both: Awrs Awrg", 'hmpr', 'Awrs', 'Awrg', "stomp", 200.0, 1)
    call SO_Add("both: Awrg Awrs", 'hmpr', 'Awrg', 'Awrs', "stomp", 200.0, 1)
    call SO_Add("stomp, mana 100: Awrs Awrg", 'hmpr', 'Awrs', 'Awrg', "stomp", 100.0, 1)
    call SO_Add("mana 60: ACbn (50) AHbn (75)", 'hmpr', 'ACbn', 'AHbn', "banish", 60.0, 1)
    call SO_Add("mana 60: AHbn (75) ACbn (50)", 'hmpr', 'AHbn', 'ACbn', "banish", 60.0, 1)
    call SO_Add("target: Aam2 (friend) Aams (any)", 'hmpr', 'Aam2', 'Aams', "antimagicshell", 200.0, 1)
    call SO_Add("target: Aams (any) Aam2 (friend)", 'hmpr', 'Aams', 'Aam2', "antimagicshell", 200.0, 1)
    call SO_Add("own: Aam2 Aams", 'hmpr', 'Aam2', 'Aams', "antimagicshell", 200.0, 0)
    call SO_Add("own: Aams Aam2", 'hmpr', 'Aams', 'Aam2', "antimagicshell", 200.0, 0)
    call SO_Add("Banshee (Aam2), Aams", 'uban', 'Aams', 0, "antimagicshell", 200.0, 0)
    call SO_Add("Priest (Ainf, no research), ACif", 'hmpr', 'ACif', 0, "innerfire", 200.0, 0)
    call SO_Add("no research: ACif Ainf", 'nw2w', 'ACif', 'Ainf', "innerfire", 200.0, 0)
    call SO_Add("no research: Ainf ACif", 'nw2w', 'Ainf', 'ACif', "innerfire", 200.0, 0)
    call SO_Add("Sorceress (Aslo), ACsw", 'hsor', 'ACsw', 0, "slow", 200.0, 1)
    call SO_Add("switched off: Afae ACff", 'hmpr', 'Afae', 'ACff', "faeriefire", 200.0, 1)
    call SO_Add("switched off: ACff Afae", 'hmpr', 'ACff', 'Afae', "faeriefire", 200.0, 1)
    call TimerStart(CreateTimer(), 0.5, false, function SO_Order)
    call TimerStart(CreateTimer(), 3.0, false, function SO_Order)
    call TimerStart(CreateTimer(), 5.5, false, function SO_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerAbilityAvailable(Player(0), 'Afae', false)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function SO_Cast)
    call TimerStart(CreateTimer(), 1.0, false, function SO_Start)
    set t = null
endfunction
