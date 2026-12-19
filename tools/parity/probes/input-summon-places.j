// SCENE for input-probe.py (#3110): where summoned units stand, as a player sees them, on Lost Temple. The caster
// stands at the middle of the map and of the picture; s1 is at the wood west of player 1's start.
//   s1   a Paladin uses a Wand of Illusion on a Footman who stands at the wood and faces north; a row
//        tells the offset of the illusion from the Footman
//   s2   a Far Seer facing east calls Spirit Wolves between two woods
//   s3   a Brewmaster facing south casts Storm, Earth, And Fire
//   s4   a Paladin facing east uses a Stone Token
// globals
//     unit sp_caster = null
//     unit sp_target = null
//     real sp_x = 0.0
//     real sp_y = 0.0
// endglobals

function SP_Wood takes real x, real y, integer w, integer h returns nothing
    local integer i = 0
    local integer k
    loop
        exitwhen i == w
        set k = 0
        loop
            exitwhen k == h
            call IP_Tree(x + 128.0 * i, y + 128.0 * k)
            set k = k + 1
        endloop
        set i = i + 1
    endloop
endfunction

function SP_Cut takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function SP_Tell takes nothing returns nothing
    local unit u = GetEnumUnit()
    if GetUnitTypeId(u) == 'hfoo' and u != sp_target then
        call IP_Row("ILLUSION " + R2SW(GetUnitX(u) - sp_x, 1, 0) + " " + R2SW(GetUnitY(u) - sp_y, 1, 0))
    endif
    set u = null
endfunction

function SP_Report takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SP_Tell)
    call DestroyGroup(g)
    call DestroyTimer(GetExpiredTimer())
endfunction

function SP_Cast takes nothing returns nothing
    if ip_stage == 1 then
        call UnitUseItemTarget(sp_caster, UnitAddItemById(sp_caster, 'will'), sp_target)
        call TimerStart(CreateTimer(), 1.5, false, function SP_Report)
    elseif ip_stage == 2 then
        call IssueImmediateOrder(sp_caster, "spiritwolf")
    elseif ip_stage == 3 then
        call IssueImmediateOrder(sp_caster, "elementalfury")
    elseif ip_stage == 4 then
        call UnitUseItem(sp_caster, UnitAddItemById(sp_caster, 'fgrg'))
    endif
    call DestroyTimer(GetExpiredTimer())
endfunction

function Scene_Stage takes nothing returns nothing
    call IP_Clean()
    if ip_stage == 1 then
        set sp_x = GetStartLocationX(0) - 690.0
        set sp_y = GetStartLocationY(0) - 230.0
        set sp_target = IP_Make(Player(0), 'hfoo', sp_x, sp_y, "footman")
        call SetUnitFacingTimed(sp_target, 90.0, 0.0)
        set sp_caster = IP_Make(Player(0), 'Hpal', sp_x + 460.0, sp_y, "paladin")
    elseif ip_stage == 2 then
        set sp_caster = IP_Make(Player(0), 'Ofar', 0.0, 0.0, "farseer")
        call UnitAddAbility(sp_caster, 'AOsf')
        call SP_Wood(-384.0, 192.0, 7, 2)
        call SP_Wood(-384.0, -320.0, 7, 2)
    elseif ip_stage == 3 then
        set sp_caster = IP_Make(Player(0), 'Npbm', 0.0, 0.0, "brewmaster")
        call UnitAddAbility(sp_caster, 'ANef')
    elseif ip_stage == 4 then
        set sp_caster = IP_Make(Player(0), 'Hpal', 0.0, 0.0, "paladin")
    endif
    if ip_stage == 2 or ip_stage == 4 then
        call SetUnitFacingTimed(sp_caster, 0.0, 0.0)
    endif
    call SetUnitState(sp_caster, UNIT_STATE_MANA, 1000.0)
    if ip_stage == 1 then
        call SetCameraPosition(sp_x, sp_y + 60.0)
    else
        call SetCameraPosition(0.0, 0.0)
    endif
    call TimerStart(CreateTimer(), 1.2, false, function SP_Cast)
endfunction

function Probe_Start takes nothing returns nothing
    local rect r = Rect(-1200.0, -1200.0, 1200.0, 1200.0)
    call IP_Clean()
    call EnumDestructablesInRect(r, null, function SP_Cut)
    call RemoveRect(r)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(60.0)
endfunction
