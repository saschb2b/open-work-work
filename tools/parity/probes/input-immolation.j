// SCENE for input-probe.py (#3156): which buff each kind of Immolation puts on its holder, and the fire it shows. From
// the west: a Fire panda (Apig), an Infernal (ANpi), a Demon Hunter (AEim) and a Salamander (ACim) that were ordered to
// light it, and a Paladin with a Cloak of Flames (AIcf). An enemy Footman who can neither walk nor fight stands beside
// each.
//   s1   as they are
//   s2   every buff removed by UnitRemoveBuffs
//   s3   the buff itself removed by its code
//   s4   the ability taken away
//   s5   as s1; a row each time a Footman's life or its buffs change
//   s6   the same with a second holder of the same kind on the Footman's other side
//   s7   the same with a Demon Hunter there, whatever the first holder is
// A row tells, for a holder: the buffs it has, its buffs by side, and what its Footman has lost and has on it.
// globals
//     unit array im_holder
//     unit array im_foe
//     unit array im_second
//     string array im_was
// endglobals

function IM_Level takes unit u, integer buff, string name returns string
    if GetUnitAbilityLevel(u, buff) > 0 then
        return " " + name
    endif
    return ""
endfunction

function IM_Buffs takes unit u returns string
    return IM_Level(u, 'BEim', "BEim") + IM_Level(u, 'BEia', "BEia") + IM_Level(u, 'BNpi', "BNpi") + IM_Level(u, 'Bpig', "Bpig") + IM_Level(u, 'BIcf', "BIcf")
endfunction

function IM_Report takes string what returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i == 5
        set u = im_holder[i]
        call IP_Row(what + " " + IP_Name(u) + ":" + IM_Buffs(u) + " pos=" + I2S(UnitCountBuffsEx(u, true, false, false, false, false, false, false)) + " neg=" + I2S(UnitCountBuffsEx(u, false, true, false, false, false, false, false)) + " magic=" + I2S(UnitCountBuffsEx(u, true, true, true, false, false, false, false)) + " physical=" + I2S(UnitCountBuffsEx(u, true, true, false, true, false, false, false)) + " dispel=" + I2S(UnitCountBuffsEx(u, true, true, false, false, false, false, true)) + " foe:" + IM_Buffs(im_foe[i]) + " lost=" + R2SW(GetUnitState(im_foe[i], UNIT_STATE_MAX_LIFE) - GetUnitState(im_foe[i], UNIT_STATE_LIFE), 1, 1))
        set i = i + 1
    endloop
    set u = null
endfunction

function IM_Place takes integer i, integer id, string name returns nothing
    local real x = -700.0 + 350.0 * i
    set im_holder[i] = IP_Make(Player(0), id, x, 0.0, name)
    call SetUnitPosition(im_holder[i], x, 0.0)
    set im_foe[i] = IP_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', x + 110.0, 0.0, "footman")
    call SetUnitPosition(im_foe[i], x + 110.0, 0.0)
    call UnitRemoveAbility(im_foe[i], 'Aatk')
    call UnitRemoveAbility(im_foe[i], 'Amov')
endfunction

function IM_Later takes nothing returns nothing
    call IM_Report("later")
    call DestroyTimer(GetExpiredTimer())
endfunction

function IM_Sample takes nothing returns nothing
    local integer i = 0
    local string now
    loop
        exitwhen i == 5
        set now = IM_Buffs(im_foe[i]) + " lost=" + I2S(R2I(GetUnitState(im_foe[i], UNIT_STATE_MAX_LIFE) - GetUnitState(im_foe[i], UNIT_STATE_LIFE) + 0.99) / 10)
        if ip_stage >= 5 and now != im_was[i] then
            set im_was[i] = now
            call IP_Row("beside " + IP_Name(im_holder[i]) + ":" + now)
        endif
        set i = i + 1
    endloop
endfunction

function IM_Act takes nothing returns nothing
    local integer i = 0
    call IM_Report("lit")
    if ip_stage >= 6 then
        loop
            exitwhen i == 5
            call IP_Row("second beside " + IP_Name(im_holder[i]) + ":" + IM_Buffs(im_second[i]) + " mana=" + R2SW(GetUnitState(im_second[i], UNIT_STATE_MANA), 1, 0) + " x=" + R2SW(GetUnitX(im_second[i]) - GetUnitX(im_foe[i]), 1, 0) + " y=" + R2SW(GetUnitY(im_second[i]) - GetUnitY(im_foe[i]), 1, 0))
            set i = i + 1
        endloop
        set i = 0
    endif
    if ip_stage == 2 then
        loop
            exitwhen i == 5
            call UnitRemoveBuffs(im_holder[i], true, true)
            set i = i + 1
        endloop
    elseif ip_stage == 3 then
        call UnitRemoveAbility(im_holder[0], 'Bpig')
        call UnitRemoveAbility(im_holder[1], 'BNpi')
        call UnitRemoveAbility(im_holder[2], 'BEim')
        call UnitRemoveAbility(im_holder[3], 'BEim')
        call UnitRemoveAbility(im_holder[4], 'BIcf')
    elseif ip_stage == 4 then
        call UnitRemoveAbility(im_holder[0], 'Apig')
        call UnitRemoveAbility(im_holder[1], 'ANpi')
        call UnitRemoveAbility(im_holder[2], 'AEim')
        call UnitRemoveAbility(im_holder[3], 'ACim')
        call RemoveItem(UnitItemInSlot(im_holder[4], 0))
    endif
    if ip_stage > 1 and ip_stage < 5 then
        call IM_Report("after")
        call TimerStart(CreateTimer(), 2.5, false, function IM_Later)
    endif
    call DestroyTimer(GetExpiredTimer())
endfunction

function IM_Light takes unit u returns nothing
    call UnitRemoveAbility(u, 'Aatk')
    if GetUnitTypeId(u) == 'Edem' then
        call SelectHeroSkill(u, 'AEim')
    elseif GetUnitTypeId(u) == 'Hpal' then
        call UnitAddItemById(u, 'clfm')
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 200.0)
    call IssueImmediateOrder(u, "immolation")
endfunction

// Beside Footman i, half a second after the first holder.
function IM_Second takes nothing returns nothing
    local integer i = 0
    local integer id
    local unit u
    loop
        exitwhen i == 5
        set id = GetUnitTypeId(im_holder[i])
        if ip_stage == 7 then
            set id = 'Edem'
        endif
        set u = IP_Make(Player(0), id, -700.0 + 350.0 * i + 110.0, -110.0, "second")
        call SetUnitPosition(u, -700.0 + 350.0 * i + 110.0, -110.0)
        call IM_Light(u)
        set im_second[i] = u
        set i = i + 1
    endloop
    set u = null
    call DestroyTimer(GetExpiredTimer())
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    call IP_Clean()
    call IM_Place(0, 'npn1', "panda")
    call IM_Place(1, 'ninf', "infernal")
    call IM_Place(2, 'Edem', "demonhunter")
    call IM_Place(3, 'nslr', "salamander")
    call IM_Place(4, 'Hpal', "paladin")
    loop
        exitwhen i == 5
        call IM_Light(im_holder[i])
        set im_was[i] = ""
        set i = i + 1
    endloop
    if ip_stage >= 6 then
        call TimerStart(CreateTimer(), 0.5, false, function IM_Second)
    endif
    call SetCameraPosition(0.0, 0.0)
    call IM_Report("made")
    call TimerStart(CreateTimer(), 3.5, false, function IM_Act)
endfunction

function IM_Cut takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Probe_Start takes nothing returns nothing
    local rect r = Rect(-1200.0, -1200.0, 1200.0, 1200.0)
    call IP_Clean()
    call EnumDestructablesInRect(r, null, function IM_Cut)
    call RemoveRect(r)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 0.02, true, function IM_Sample)
    call IP_Begin(60.0)
endfunction
