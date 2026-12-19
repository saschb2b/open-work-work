// #2995: what an item's ability does when a map gives it to a unit, and Force of Nature beside its creep version. One
// ability every 2 s: five fresh level 10 Paladins of Player 0, each with a tree 140 away, get it by UnitAddAbility and
// its order by id: without a target (none), at a point 100 south (point), on a Footman of their own there (own), on an
// enemy Footman there (enemy) and on themselves (self). 1.5 s later one row, with the answer, the order right after it,
// the number of spell effects and the buff's level on the caster and on the Footman beside it:
//   PROBE <ability> none=<answer>:<order>:<effects>:<caster><Footman> point=... own=... enemy=... self=...
// globals
//     string array iu_name
//     integer array iu_id
//     integer array iu_order
//     integer array iu_buff
//     integer iu_n = 0
//     integer iu_at = 0
//     unit array iu_unit
//     unit array iu_mate
//     integer array iu_fx
//     string array iu_row
//     string array iu_how
//     group iu_old = null
//     destructable array iu_tree
// endglobals

function IU_Add takes string name, integer id, integer order, integer buff returns nothing
    set iu_name[iu_n] = name
    set iu_id[iu_n] = id
    set iu_order[iu_n] = order
    set iu_buff[iu_n] = buff
    set iu_n = iu_n + 1
endfunction

function IU_Effect takes nothing returns nothing
    local integer k = 0
    loop
        exitwhen k > 4
        if GetTriggerUnit() == iu_unit[k] then
            set iu_fx[k] = iu_fx[k] + 1
        endif
        set k = k + 1
    endloop
endfunction

function IU_Remove takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) != 'htow' then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function IU_Answer takes integer k, boolean b returns nothing
    if b then
        set iu_row[k] = "T:"
    else
        set iu_row[k] = "F:"
    endif
    set iu_row[k] = iu_row[k] + I2S(GetUnitCurrentOrder(iu_unit[k]))
endfunction

function IU_Read takes nothing returns nothing
    local integer k = 0
    local string row = "PROBE " + iu_name[iu_at]
    loop
        exitwhen k > 4
        set row = row + " " + iu_how[k] + "=" + iu_row[k] + ":" + I2S(iu_fx[k]) + ":"
        set row = row + I2S(GetUnitAbilityLevel(iu_unit[k], iu_buff[iu_at])) + I2S(GetUnitAbilityLevel(iu_mate[k], iu_buff[iu_at]))
        set k = k + 1
    endloop
    call Preload(row)
    set iu_at = iu_at + 1
    if iu_at >= iu_n then
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-ability-units.txt")
    endif
endfunction

function IU_Next takes nothing returns nothing
    local integer k = 0
    local real x
    local integer o = iu_order[iu_at]
    loop
        exitwhen k > 1
        call GroupEnumUnitsOfPlayer(iu_old, Player(k), null)
        call ForGroup(iu_old, function IU_Remove)
        set k = k + 1
    endloop
    if iu_at >= iu_n then
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set k = 0
    loop
        exitwhen k > 4
        set x = -1600.0 + 700.0 * k
        set iu_unit[k] = CreateUnit(Player(0), 'Hpal', x, 0.0, 270.0)
        set iu_fx[k] = 0
        if k == 3 then
            set iu_mate[k] = CreateUnit(Player(1), 'hfoo', x, -100.0, 90.0)
        else
            set iu_mate[k] = CreateUnit(Player(0), 'hfoo', x, -100.0, 90.0)
        endif
        call RemoveDestructable(iu_tree[k])
        set iu_tree[k] = CreateDestructable('LTlt', x + 100.0, -100.0, 270.0, 1.0, 0)
        call SetHeroLevel(iu_unit[k], 10, false)
        call UnitAddAbility(iu_unit[k], iu_id[iu_at])
        call SetUnitState(iu_unit[k], UNIT_STATE_MANA, GetUnitState(iu_unit[k], UNIT_STATE_MAX_MANA))
        call SetUnitState(iu_unit[k], UNIT_STATE_LIFE, 200.0)
        call SetUnitState(iu_mate[k], UNIT_STATE_LIFE, 200.0)
        set k = k + 1
    endloop
    call IU_Answer(0, IssueImmediateOrderById(iu_unit[0], o))
    call IU_Answer(1, IssuePointOrderById(iu_unit[1], o, GetUnitX(iu_unit[1]), -100.0))
    call IU_Answer(2, IssueTargetOrderById(iu_unit[2], o, iu_mate[2]))
    call IU_Answer(3, IssueTargetOrderById(iu_unit[3], o, iu_mate[3]))
    call IU_Answer(4, IssueTargetOrderById(iu_unit[4], o, iu_unit[4]))
    call TimerStart(CreateTimer(), 1.5, false, function IU_Read)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set iu_old = CreateGroup()
    set iu_how[0] = "none"
    set iu_how[1] = "point"
    set iu_how[2] = "own"
    set iu_how[3] = "enemy"
    set iu_how[4] = "self"
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function IU_Effect)
    call IU_Add("ANse", 'ANse', 852572, 'BNss')
    call IU_Add("AIdi", 'AIdi', 852271, 'BNss')
    call IU_Add("APdi", 'APdi', 852271, 'BNss')
    call IU_Add("AIxs", 'AIxs', OrderId("antimagicshell"), 'Bam2')
    call IU_Add("Aami", 'Aami', OrderId("antimagicshell"), 'Bam2')
    call IU_Add("APwt", 'APwt', OrderId("evileye"), 'BNss')
    call IU_Add("Aspp", 'Aspp', OrderId("spiritlinkaoe"), 'Bspl')
    call IU_Add("AIrl", 'AIrl', 852609, 'BIrl')
    call IU_Add("AEfn", 'AEfn', OrderId("forceofnature"), 'BNss')
    call IU_Add("ACfr", 'ACfr', OrderId("forceofnature"), 'BNss')
    call TimerStart(CreateTimer(), 2.0, true, function IU_Next)
endfunction
