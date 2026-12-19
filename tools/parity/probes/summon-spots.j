//===========================================================================
// PROBE (#3110): where the units a spell or an item makes stand, and which way they face. One case after the other at
// the same place on open ground, 2.2 s each or the case's own time: the old one is cleared away, the caster and what
// surrounds it are made, 0.4 s later it casts, and 0.6 s before the end one row tells every new unit's type with its
// offset from the unit it was made beside (the caster, for the wand its target, for a point the point) and its facing.
//   kind 0 an order without a target, 1 at a point 300 east, 2 an item without a target, 3 an item at a Footman or
//   another target of its own, 4 a Lava Spawn that fights a Footman until it splits; its row comes with the split
//   around: 0 nothing, 1 trees on every side, 160 and more away but for a gap 320 wide in the south, 2 eight Footmen
//   of its own in a ring 128 away, 3 two Farms, 192 north and south, 4 a Footman 200 ahead, 5 a wood without a gap
//   ahead, 64 to 512 away (the unit faces east or north)
//   PROBE <case> <type>:<dx>,<dy>,<facing> ...
// globals
//     string array ss_name
//     integer array ss_kind
//     integer array ss_caster
//     integer array ss_what
//     string array ss_order
//     integer array ss_target
//     real array ss_face
//     real array ss_side
//     integer array ss_around
//     real array ss_time
//     integer ss_n = 0
//     integer ss_at = -1
//     unit ss_unit = null
//     unit ss_ref = null
//     real ss_rx = 0.0
//     real ss_ry = 0.0
//     group ss_old = null
//     destructable array ss_tree
//     integer ss_trees = 0
//     string ss_row = ""
//     real ss_x = 0.0
//     real ss_y = 0.0
// endglobals
//===========================================================================
function SS_Add takes string name, integer kind, integer caster, integer what, string order, integer target, real face, real side, integer around returns nothing
    set ss_name[ss_n] = name
    set ss_kind[ss_n] = kind
    set ss_caster[ss_n] = caster
    set ss_what[ss_n] = what
    set ss_order[ss_n] = order
    set ss_target[ss_n] = target
    set ss_face[ss_n] = face
    set ss_side[ss_n] = side
    set ss_around[ss_n] = around
    set ss_time[ss_n] = 2.2
    set ss_n = ss_n + 1
endfunction

function SS_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SS_KillTree takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function SS_Remember takes nothing returns nothing
    call GroupAddUnit(ss_old, GetEnumUnit())
endfunction

function SS_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SS_Remove)
    call DestroyGroup(g)
    loop
        exitwhen ss_trees == 0
        set ss_trees = ss_trees - 1
        call RemoveDestructable(ss_tree[ss_trees])
    endloop
endfunction

function SS_Tree takes real x, real y returns nothing
    set ss_tree[ss_trees] = CreateDestructable('LTlt', x, y, 270.0, 1.0, 0)
    set ss_trees = ss_trees + 1
endfunction

function SS_Around takes integer how, real x, real y, real face returns nothing
    local integer i = -5
    local integer k = -5
    if how == 1 then
        loop
            exitwhen i > 5
            set k = -5
            loop
                exitwhen k > 5
                if (IAbsBJ(i) > 1 or IAbsBJ(k) > 1) and not (k < 0 and IAbsBJ(i) < 2) then
                    call SS_Tree(x + 128.0 * i, y + 128.0 * k)
                endif
                set k = k + 1
            endloop
            set i = i + 1
        endloop
    elseif how == 2 then
        set i = 0
        loop
            exitwhen i == 8
            call PauseUnit(CreateUnit(Player(0), 'hfoo', x + 128.0 * Cos(i * bj_PI / 4.0), y + 128.0 * Sin(i * bj_PI / 4.0), 0.0), true)
            set i = i + 1
        endloop
    elseif how == 3 then
        call CreateUnit(Player(0), 'hhou', x, y + 192.0, 270.0)
        call CreateUnit(Player(0), 'hhou', x, y - 192.0, 270.0)
    elseif how == 4 then
        call PauseUnit(CreateUnit(Player(0), 'hfoo', x + 200.0 * Cos(face * bj_DEGTORAD), y + 200.0 * Sin(face * bj_DEGTORAD), 0.0), true)
    elseif how == 5 then
        loop
            exitwhen i > 5
            set k = 2
            loop
                exitwhen k > 7
                if face == 0.0 then
                    call SS_Tree(x + 64.0 * k, y + 64.0 * i)
                else
                    call SS_Tree(x + 64.0 * i, y + 64.0 * k)
                endif
                set k = k + 1
            endloop
            set i = i + 1
        endloop
    endif
endfunction

// To the whole unit: 1.29.2 cuts a position to a quarter of one, so 200 reads 199.8 there.
function SS_Whole takes real v returns string
    return I2S(R2I(v + 10000.5) - 10000)
endfunction

function SS_Tell takes nothing returns nothing
    local unit u = GetEnumUnit()
    if not IsUnitInGroup(u, ss_old) then
        set ss_row = ss_row + " " + SubString(UnitId2String(GetUnitTypeId(u)), 0, 12) + ":" + SS_Whole(GetUnitX(u) - ss_rx) + "," + SS_Whole(GetUnitY(u) - ss_ry) + "," + SS_Whole(GetUnitFacing(u))
    endif
    set u = null
endfunction

function SS_Report takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    local integer n = 0
    set ss_row = "PROBE " + ss_name[ss_at]
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SS_Tell)
    call DestroyGroup(g)
    if ss_ref != null then
        set ss_row = ss_row + " beside " + SS_Whole(ss_rx - ss_x) + "," + SS_Whole(ss_ry - ss_y)
    endif
    loop
        exitwhen i == ss_trees
        if GetDestructableLife(ss_tree[i]) <= 0.0 then
            set n = n + 1
        endif
        set i = i + 1
    endloop
    if n > 0 then
        set ss_row = ss_row + " felled " + I2S(n)
    endif
    call Preload(ss_row)
    call DestroyTimer(GetExpiredTimer())
endfunction

// A split adds a second Lava Spawn; the Footman they fight is healed until then.
function SS_Watch takes nothing returns nothing
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    set ss_row = "PROBE " + ss_name[ss_at]
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SS_Tell)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        if GetOwningPlayer(u) == Player(1) then
            call SetUnitState(u, UNIT_STATE_LIFE, 400.0)
        elseif not IsUnitInGroup(u, ss_old) then
            set n = n + 1
        endif
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    if n > 1 then
        call Preload(ss_row)
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function SS_Cast takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = ss_at
    local item it
    local boolean ok = false
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SS_Remember)
    call DestroyGroup(g)
    if ss_ref != null then
        set ss_rx = GetUnitX(ss_ref)
        set ss_ry = GetUnitY(ss_ref)
    endif
    if ss_kind[i] == 0 or ss_kind[i] == 4 then
        set ok = IssueImmediateOrder(ss_unit, ss_order[i])
    elseif ss_kind[i] == 1 then
        set ok = IssuePointOrder(ss_unit, ss_order[i], ss_rx, ss_ry)
    else
        set it = UnitAddItemById(ss_unit, ss_what[i])
        if ss_kind[i] == 2 then
            set ok = UnitUseItem(ss_unit, it)
        else
            set ok = UnitUseItemTarget(ss_unit, it, ss_ref)
        endif
    endif
    if not ok then
        call Preload("PROBE " + ss_name[i] + " refused")
    endif
    if ss_kind[i] == 4 then
        call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
        call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
        call PauseUnit(CreateUnit(Player(1), 'hfoo', ss_rx + 300.0, ss_ry, 180.0), true)
        call TimerStart(CreateTimer(), 0.05, true, function SS_Watch)
    else
        call TimerStart(CreateTimer(), ss_time[i] - 1.0, false, function SS_Report)
    endif
    call DestroyTimer(GetExpiredTimer())
endfunction

function SS_Next takes nothing returns nothing
    local integer i
    call SS_Clear()
    set ss_at = ss_at + 1
    set i = ss_at
    call DestroyTimer(GetExpiredTimer())
    if i == ss_n then
        call Preload("PROBE done S end")
        call PreloadGenEnd("summon-spots.txt")
        return
    endif
    call GroupClear(ss_old)
    if ss_kind[i] == 3 then
        set ss_ref = CreateUnit(Player(0), ss_target[i], ss_x, ss_y, ss_face[i])
        call PauseUnit(ss_ref, true)
        set ss_unit = CreateUnit(Player(0), ss_caster[i], ss_x + 420.0 * Cos(ss_side[i] * bj_DEGTORAD), ss_y + 420.0 * Sin(ss_side[i] * bj_DEGTORAD), ss_side[i] + 180.0)
    else
        set ss_unit = CreateUnit(Player(0), ss_caster[i], ss_x, ss_y, ss_face[i])
        set ss_ref = ss_unit
        if ss_kind[i] == 1 then
            set ss_ref = null
            set ss_rx = GetUnitX(ss_unit) + 300.0 * Cos(ss_side[i] * bj_DEGTORAD)
            set ss_ry = GetUnitY(ss_unit) + 300.0 * Sin(ss_side[i] * bj_DEGTORAD)
        endif
    endif
    call SS_Around(ss_around[i], ss_x, ss_y, ss_face[i])
    if ss_kind[i] < 2 or ss_kind[i] == 4 then
        call UnitAddAbility(ss_unit, ss_what[i])
    endif
    if IsUnitType(ss_unit, UNIT_TYPE_HERO) then
        call SetHeroLevel(ss_unit, 10, false)
    endif
    call SetUnitState(ss_unit, UNIT_STATE_MANA, 1000.0)
    call TimerStart(CreateTimer(), 0.4, false, function SS_Cast)
    call TimerStart(CreateTimer(), ss_time[i], false, function SS_Next)
endfunction

// Every unit and tree within 900 of the place goes; a row tells how many of its cells stay unwalkable.
function SS_Ground takes nothing returns nothing
    local rect r = Rect(ss_x - 900.0, ss_y - 900.0, ss_x + 900.0, ss_y + 900.0)
    local integer i = -28
    local integer k
    local integer bad = 0
    call EnumDestructablesInRect(r, null, function SS_KillTree)
    loop
        exitwhen i > 28
        set k = -28
        loop
            exitwhen k > 28
            if IsTerrainPathable(ss_x + 32.0 * i, ss_y + 32.0 * k, PATHING_TYPE_WALKABILITY) then
                set bad = bad + 1
            endif
            set k = k + 1
        endloop
        set i = i + 1
    endloop
    call Preload("PROBE ground " + R2S(ss_x) + " " + R2S(ss_y) + " unwalkable " + I2S(bad))
    call RemoveRect(r)
endfunction

function SS_Wands takes nothing returns nothing
    call SS_Add("wand-face0", 3, 'Hpal', 'will', "", 'hfoo', 0.0, 180.0, 0)
    call SS_Add("wand-face90", 3, 'Hpal', 'will', "", 'hfoo', 90.0, 180.0, 0)
    call SS_Add("wand-face215", 3, 'Hpal', 'will', "", 'hfoo', 215.0, 180.0, 0)
    call SS_Add("wand-from-north", 3, 'Hpal', 'will', "", 'hfoo', 0.0, 90.0, 0)
    call SS_Add("wand-from-east", 3, 'Hpal', 'will', "", 'hfoo', 0.0, 0.0, 0)
    call SS_Add("wand-peasant", 3, 'Hpal', 'will', "", 'hpea', 0.0, 180.0, 0)
    call SS_Add("wand-siege-engine", 3, 'Hpal', 'will', "", 'hmtt', 0.0, 180.0, 0)
    call SS_Add("wand-gryphon", 3, 'Hpal', 'will', "", 'hgry', 0.0, 180.0, 0)
    call SS_Add("wand-hero", 3, 'Hpal', 'will', "", 'Hmkg', 90.0, 180.0, 0)
    call SS_Add("wand-trees", 3, 'Hpal', 'will', "", 'hfoo', 0.0, 270.0, 1)
    call SS_Add("wand-trees-face90", 3, 'Hpal', 'will', "", 'hfoo', 90.0, 270.0, 1)
    call SS_Add("wand-footmen", 3, 'Hpal', 'will', "", 'hfoo', 0.0, 180.0, 2)
    call SS_Add("wand-farms", 3, 'Hpal', 'will', "", 'hfoo', 90.0, 180.0, 3)
    call SS_Add("wand-taken", 3, 'Hpal', 'will', "", 'hfoo', 0.0, 180.0, 4)
    call SS_Add("wand-wood", 3, 'Hpal', 'will', "", 'hfoo', 0.0, 180.0, 5)
    call SS_Add("wand-wood-face90", 3, 'Hpal', 'will', "", 'hfoo', 90.0, 180.0, 5)
endfunction

function SS_Spell takes string name, integer caster, integer abil, string order returns nothing
    call SS_Add(name + "-face90", 0, caster, abil, order, 0, 90.0, 0.0, 0)
    call SS_Add(name + "-face215", 0, caster, abil, order, 0, 215.0, 0.0, 0)
endfunction

function SS_Item takes string name, integer id returns nothing
    call SS_Add(name + "-face90", 2, 'Hpal', id, "", 0, 90.0, 0.0, 0)
endfunction

// The point is 300 from the caster, who faces north, at the angle side.
function SS_Point takes string name, integer abil, string order, real side, integer around, real time returns nothing
    call SS_Add(name, 1, 'Hpal', abil, order, 0, 90.0, side, around)
    set ss_time[ss_n - 1] = time
endfunction

function SS_Points takes nothing returns nothing
    call SS_Point("portal", 'ANdp', "darkportal", 0.0, 0, 8.0)
    call SS_Point("portal-north", 'ANdp', "darkportal", 90.0, 0, 8.0)
    call SS_Point("serpent-ward", 'AOsw', "ward", 0.0, 0, 3.0)
    call SS_Point("sentry-ward", 'Aeye', "evileye", 0.0, 0, 3.0)
    call SS_Point("treants", 'AEfn', "forceofnature", 0.0, 1, 3.5)
    call SS_Point("inferno", 'ANin', "inferno", 0.0, 0, 4.0)
    call SS_Point("inferno-north", 'ANin', "inferno", 90.0, 0, 4.0)
    call SS_Point("dreadlord", 'AUin', "dreadlordinferno", 0.0, 0, 4.0)
    call SS_Point("dreadlord-north", 'AUin', "dreadlordinferno", 90.0, 0, 4.0)
    call SS_Point("factory", 'ANsy', "summonfactory", 0.0, 0, 4.0)
    call SS_Point("tornado", 'ANto', "tornado", 0.0, 0, 3.0)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set ss_old = CreateGroup()
    set ss_x = 0.0
    set ss_y = 0.0
    call SS_Clear()
    call SS_Ground()
    call SS_Wands()
    call SS_Spell("wolves", 'Hpal', 'AOsf', "spiritwolf")
    call SS_Spell("bear", 'Hpal', 'ANsg', "summongrizzly")
    call SS_Spell("quilbeast", 'Hpal', 'ANsq', "summonquillbeast")
    call SS_Spell("hawk", 'Hpal', 'ANsw', "summonwareagle")
    call SS_Spell("owl", 'Hpal', 'AEst', "scout")
    call SS_Spell("phoenix", 'Hpal', 'AHpx', "summonphoenix")
    call SS_Spell("elemental", 'Hpal', 'AHwe', "waterelemental")
    call SS_Spell("avatar", 'Hpal', 'AEsv', "spiritofvengeance")
    call SS_Spell("split", 'Npbm', 'ANef', "elementalfury")
    set ss_time[ss_n - 1] = 5.0
    set ss_time[ss_n - 2] = 5.0
    call SS_Item("drake", 'fgrd')
    call SS_Item("hound", 'fgfh')
    call SS_Item("book", 'fgsk')
    call SS_Item("critter", 'mcri')
    call SS_Add("wolves-trees", 0, 'Hpal', 'AOsf', "spiritwolf", 0, 90.0, 0.0, 1)
    call SS_Add("wolves-wood", 0, 'Hpal', 'AOsf', "spiritwolf", 0, 0.0, 0.0, 5)
    call SS_Add("drake-wood", 2, 'Hpal', 'fgrd', "", 0, 0.0, 0.0, 5)
    call SS_Add("wolves-footmen", 0, 'Hpal', 'AOsf', "spiritwolf", 0, 90.0, 0.0, 2)
    call SS_Add("bear-trees", 0, 'Hpal', 'ANsg', "summongrizzly", 0, 90.0, 0.0, 1)
    call SS_Add("bear-farms", 0, 'Hpal', 'ANsg', "summongrizzly", 0, 90.0, 0.0, 3)
    call SS_Add("phoenix-trees", 0, 'Hpal', 'AHpx', "summonphoenix", 0, 90.0, 0.0, 1)
    call SS_Add("drake-trees", 2, 'Hpal', 'fgrd', "", 0, 90.0, 0.0, 1)
    call SS_Add("book-trees", 2, 'Hpal', 'fgsk', "", 0, 90.0, 0.0, 1)
    call SS_Add("critter-trees", 2, 'Hpal', 'mcri', "", 0, 90.0, 0.0, 1)
    call SS_Add("split-trees", 0, 'Npbm', 'ANef', "elementalfury", 0, 90.0, 0.0, 1)
    set ss_time[ss_n - 1] = 5.0
    call SS_Add("lava-split", 4, 'Hpal', 'ANlm', "lavamonster", 0, 0.0, 0.0, 0)
    set ss_time[ss_n - 1] = 70.0
    call SS_Points()
    call TimerStart(CreateTimer(), 0.5, false, function SS_Next)
endfunction
