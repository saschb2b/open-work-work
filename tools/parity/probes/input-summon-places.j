// SCENE for input-probe.py (#3110): where summoned units stand, as a player sees them, at the middle of Lost Temple.
// The caster stands in the middle of the picture unless told otherwise.
//   s1   a Paladin uses a Wand of Illusion on the Footman in the middle, who faces south in a clearing of a wood that is
//        open to the south
//   s2   a Far Seer facing east calls Spirit Wolves between two woods
//   s3   a Brewmaster facing south casts Storm, Earth, And Fire
//   s4   a Paladin facing east uses a Stone Token
// globals
//     unit sp_caster = null
//     unit sp_target = null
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

// The wood of summon-spots.j's wand-trees.
function SP_Clearing takes nothing returns nothing
    local integer i = -5
    local integer k
    loop
        exitwhen i > 5
        set k = -5
        loop
            exitwhen k > 5
            if (IAbsBJ(i) > 1 or IAbsBJ(k) > 1) and not (k < 0 and IAbsBJ(i) < 2) then
                call IP_Tree(128.0 * i, 128.0 * k)
            endif
            set k = k + 1
        endloop
        set i = i + 1
    endloop
endfunction

function SP_Cut takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function SP_Cast takes nothing returns nothing
    if ip_stage == 1 then
        call UnitUseItemTarget(sp_caster, UnitAddItemById(sp_caster, 'will'), sp_target)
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
        set sp_target = IP_Make(Player(0), 'hfoo', 0.0, 0.0, "footman")
        set sp_caster = IP_Make(Player(0), 'Hpal', 0.0, -420.0, "paladin")
        call SP_Clearing()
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
        call SetCameraPosition(0.0, -160.0)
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
