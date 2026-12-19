// SCENE for input-probe.py (#3109): how large art on a scaled unit is, and where it sits.
// Two rows of four units of Player 0 stand before the camera; chat line sN. "Footman art" is AddSpecialEffectTarget
// with the Footman's own model, whose size and facing are easy to read.
//   s1  Footman + ACav (Devotion Aura's ring) with SetUnitScale 0.5, 1, 2, and 2 given a second after the ring /
//       Ogre Lord (modelScale 1.7) + ACav, the same after SetUnitScale 1, Footman + ACav with SetUnitScale(2, 1, 1),
//       Peasant (1) + ACav with 1.5
//   s2  Footman art on a Footman's origin, overhead, left hand and weapon / the same on Footmen twice as large
//   s3  Footman art overhead, its own scale 0.5: on a Footman of 1, of 2, of 2 set after the art, and on an
//       Ogre Lord / on a tree of scale 1, a tree of scale 2, a Farm of scale 2 and an item
//   s4  Inner Fire (overhead), Bloodlust (hands), Curse (overhead), Slow (origin) on Footmen / twice as large ones
//   s5  Footman art on the origin and the ring of ACav on a flying Gryphon Rider of 1 and of 2, a Mountain King before
//       and in Avatar; s6: the art of s5 is destroyed and the units get SetUnitScale 1
//   s7  BlzSetSpecialEffectScale 3 on Footman art: overhead at once, overhead a second later, on the left hand, and
//       0.5 overhead on a Footman of 2 / on the ground at once, on the ground a second later, none on the ground, and
//       overhead with the unit scaled to 2 after it
//   s8  Footman art on sockets the model may lack: an item's origin, a tree's origin, a Farm's weapon, a Wisp's left
//       hand / a Footman's "nosuch"; on the origin and overhead of Footmen who walk right when it is destroyed
//   s9  how a socket is named, a treasure chest on Footmen twice as large: "hand,left", "hand left", "left hand",
//       "left,hand" / "hand,right", "hand right", "right hand", "hand"
//   s10 the same on "foot,left", "foot left", "chest", "head" / "weapon", "left", "weapon,right", "hand,left,alternate"
//   s11 a treasure chest on Farms: "origin", "overhead", "weapon", "hand,left" / "chest", "head", "foot,right", "nosuch"
// globals
//     real es_x = 0.0
//     real es_y = 0.0
//     unit array es_u
//     effect array es_e
// endglobals

function ES_X takes integer slot returns real
    return es_x - 690.0 + 460.0 * ModuloInteger(slot, 4)
endfunction

function ES_Y takes integer slot returns real
    return es_y + 290.0 - 520.0 * (slot / 4)
endfunction

function ES_Put takes integer slot, integer id, integer abil, real scale returns unit
    local unit u = IP_Make(Player(0), id, ES_X(slot), ES_Y(slot), "u" + I2S(slot))
    call UnitRemoveAbility(u, 'Aatk')
    if scale > 0.0 then
        call SetUnitScale(u, scale, scale, scale)
    endif
    if abil != 0 then
        call UnitAddAbility(u, abil)
    endif
    set es_u[slot] = u
    return u
endfunction

function ES_Art takes integer slot, widget target, string where returns effect
    set es_e[slot] = AddSpecialEffectTarget("units\\human\\Footman\\Footman.mdl", target, where)
    return es_e[slot]
endfunction

function ES_Socket takes integer slot returns string
    if ModuloInteger(slot, 4) == 0 then
        return "origin"
    elseif ModuloInteger(slot, 4) == 1 then
        return "overhead"
    elseif ModuloInteger(slot, 4) == 2 then
        return "hand,left"
    endif
    return "weapon"
endfunction

function ES_Word takes integer n returns string
    if n == 0 then
        return "hand,left"
    elseif n == 1 then
        return "hand left"
    elseif n == 2 then
        return "left hand"
    elseif n == 3 then
        return "left,hand"
    elseif n == 4 then
        return "hand,right"
    elseif n == 5 then
        return "hand right"
    elseif n == 6 then
        return "right hand"
    elseif n == 7 then
        return "hand"
    elseif n == 8 then
        return "foot,left"
    elseif n == 9 then
        return "foot left"
    elseif n == 10 then
        return "chest"
    elseif n == 11 then
        return "head"
    elseif n == 12 then
        return "weapon"
    elseif n == 13 then
        return "left"
    elseif n == 14 then
        return "weapon,right"
    elseif n == 15 then
        return "hand,left,alternate"
    elseif n == 16 then
        return "origin"
    elseif n == 17 then
        return "overhead"
    elseif n == 18 then
        return "weapon"
    elseif n == 19 then
        return "hand,left"
    elseif n == 20 then
        return "chest"
    elseif n == 21 then
        return "head"
    elseif n == 22 then
        return "foot,right"
    endif
    return "nosuch"
endfunction

function ES_Chests takes integer id, integer first returns nothing
    local integer i = 0
    loop
        exitwhen i == 8
        set es_e[i] = AddSpecialEffectTarget("Objects\\InventoryItems\\TreasureChest\\treasurechest.mdl", ES_Put(i, id, 0, 2.0), ES_Word(first + i))
        set i = i + 1
    endloop
endfunction

function ES_Cast takes integer id, integer skill, string order, integer target returns nothing
    local unit u = IP_Make(Player(0), id, GetUnitX(es_u[target]) + 190.0, GetUnitY(es_u[target]) + 120.0, "caster")
    call UnitRemoveAbility(u, 'Aatk')
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(0), 'Rost', 2)
    call SetPlayerTechResearched(Player(0), 'Rune', 2)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call SetUnitState(u, UNIT_STATE_MANA, 500.0)
    call UnitAddAbility(u, skill)
    call IP_Row("CAST " + order + " " + I2S(GetUnitAbilityLevel(u, skill)))
    call IssueTargetOrder(u, order, es_u[target])
    call UnitApplyTimedLife(u, 'BTLF', 2.5)
endfunction

function ES_Later takes nothing returns nothing
    if ip_stage == 1 then
        call SetUnitScale(es_u[3], 2.0, 2.0, 2.0)
    elseif ip_stage == 3 then
        call SetUnitScale(es_u[2], 2.0, 2.0, 2.0)
    elseif ip_stage == 5 then
        call IssueImmediateOrder(es_u[7], "avatar")
    elseif ip_stage == 7 then
        call BlzSetSpecialEffectScale(es_e[1], 3.0)
        call BlzSetSpecialEffectScale(es_e[5], 3.0)
        call SetUnitScale(es_u[7], 2.0, 2.0, 2.0)
    elseif ip_stage == 8 then
        call IssuePointOrder(es_u[5], "move", ES_X(5) + 400.0, ES_Y(5))
        call IssuePointOrder(es_u[6], "move", ES_X(6) + 400.0, ES_Y(6))
        call DestroyEffect(es_e[5])
        call DestroyEffect(es_e[6])
    endif
    call DestroyTimer(GetExpiredTimer())
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local integer i = 0
    local destructable tree
    set ip_keep = n == 5
    if n == 1 then
        call ES_Put(0, 'hfoo', 'ACav', 0.5)
        call ES_Put(1, 'hfoo', 'ACav', 1.0)
        call ES_Put(2, 'hfoo', 'ACav', 2.0)
        call ES_Put(3, 'hfoo', 'ACav', 0.0)
        call ES_Put(4, 'nogl', 'ACav', 0.0)
        call ES_Put(5, 'nogl', 'ACav', 1.0)
        call SetUnitScale(ES_Put(6, 'hfoo', 'ACav', 0.0), 2.0, 1.0, 1.0)
        call ES_Put(7, 'hpea', 'ACav', 1.5)
    elseif n == 2 then
        loop
            exitwhen i == 8
            call ES_Art(i, ES_Put(i, 'hfoo', 0, 1.0 + I2R(i / 4)), ES_Socket(i))
            set i = i + 1
        endloop
    elseif n == 3 then
        call ES_Put(0, 'hfoo', 0, 1.0)
        call ES_Put(1, 'hfoo', 0, 2.0)
        call ES_Put(2, 'hfoo', 0, 1.0)
        call ES_Put(3, 'nogl', 0, 0.0)
        loop
            exitwhen i == 4
            call BlzSetSpecialEffectScale(ES_Art(i, es_u[i], "overhead"), 0.5)
            set i = i + 1
        endloop
        set tree = CreateDestructable('LTlt', ES_X(4), ES_Y(4), 270.0, 1.0, 0)
        set ip_trees[ip_treec] = tree
        set ip_treec = ip_treec + 1
        call ES_Art(4, tree, "overhead")
        set tree = CreateDestructable('LTlt', ES_X(5), ES_Y(5), 270.0, 2.0, 0)
        set ip_trees[ip_treec] = tree
        set ip_treec = ip_treec + 1
        call ES_Art(5, tree, "overhead")
        call ES_Put(6, 'hhou', 0, 2.0)
        call ES_Art(6, es_u[6], "overhead")
        call ES_Art(7, IP_Item('ratc', ES_X(7), ES_Y(7)), "overhead")
    elseif n == 4 then
        loop
            exitwhen i == 8
            call ES_Put(i, 'hfoo', 0, 1.0 + I2R(i / 4))
            set i = i + 1
        endloop
        call ES_Cast('hmpr', 'Ainf', "innerfire", 0)
        call ES_Cast('hmpr', 'Ainf', "innerfire", 4)
        call ES_Cast('oshm', 'Ablo', "bloodlust", 1)
        call ES_Cast('oshm', 'Ablo', "bloodlust", 5)
        call SetUnitOwner(es_u[2], Player(2), true)
        call SetUnitOwner(es_u[6], Player(2), true)
        call SetUnitOwner(es_u[3], Player(2), true)
        call SetUnitOwner(es_u[7], Player(2), true)
        call ES_Cast('uban', 'Acrs', "curse", 2)
        call ES_Cast('uban', 'Acrs', "curse", 6)
        call ES_Cast('hsor', 'Aslo', "slow", 3)
        call ES_Cast('hsor', 'Aslo', "slow", 7)
    elseif n == 5 then
        call ES_Art(0, ES_Put(0, 'hgry', 0, 1.0), "origin")
        call ES_Art(1, ES_Put(1, 'hgry', 0, 2.0), "origin")
        call ES_Put(2, 'hgry', 'ACav', 1.0)
        call ES_Put(3, 'hgry', 'ACav', 2.0)
        call ES_Art(4, ES_Put(4, 'hfoo', 0, 0.5), "origin")
        call ES_Art(5, ES_Put(5, 'hfoo', 0, 2.0), "origin")
        call ES_Put(6, 'Hmkg', 'ACav', 0.0)
        call ES_Put(7, 'Hmkg', 'ACav', 0.0)
        call SetHeroLevel(es_u[7], 6, false)
        call SelectHeroSkill(es_u[7], 'AHav')
        call SetUnitState(es_u[7], UNIT_STATE_MANA, 500.0)
    elseif n == 6 then
        loop
            exitwhen i == 8
            if es_e[i] != null then
                call DestroyEffect(es_e[i])
            endif
            call SetUnitScale(es_u[i], 1.0, 1.0, 1.0)
            set i = i + 1
        endloop
    elseif n == 7 then
        call BlzSetSpecialEffectScale(ES_Art(0, ES_Put(0, 'hfoo', 0, 1.0), "overhead"), 3.0)
        call ES_Art(1, ES_Put(1, 'hfoo', 0, 1.0), "overhead")
        call BlzSetSpecialEffectScale(ES_Art(2, ES_Put(2, 'hfoo', 0, 1.0), "hand,left"), 3.0)
        call BlzSetSpecialEffectScale(ES_Art(3, ES_Put(3, 'hfoo', 0, 2.0), "overhead"), 0.5)
        set es_e[4] = AddSpecialEffect("units\\human\\Footman\\Footman.mdl", ES_X(4), ES_Y(4))
        call BlzSetSpecialEffectScale(es_e[4], 3.0)
        set es_e[5] = AddSpecialEffect("units\\human\\Footman\\Footman.mdl", ES_X(5), ES_Y(5))
        set es_e[6] = AddSpecialEffect("units\\human\\Footman\\Footman.mdl", ES_X(6), ES_Y(6))
        call BlzSetSpecialEffectScale(ES_Art(7, ES_Put(7, 'hfoo', 0, 1.0), "overhead"), 3.0)
    elseif n == 8 then
        call ES_Art(0, IP_Item('ratc', ES_X(0), ES_Y(0)), "origin")
        set tree = CreateDestructable('LTlt', ES_X(1), ES_Y(1), 270.0, 1.0, 0)
        set ip_trees[ip_treec] = tree
        set ip_treec = ip_treec + 1
        call ES_Art(1, tree, "origin")
        call ES_Art(2, ES_Put(2, 'hhou', 0, 1.0), "weapon")
        call ES_Art(3, ES_Put(3, 'ewsp', 0, 1.0), "hand,left")
        call ES_Art(4, ES_Put(4, 'hfoo', 0, 1.0), "nosuch")
        call ES_Art(5, ES_Put(5, 'hfoo', 0, 1.0), "origin")
        call ES_Art(6, ES_Put(6, 'hfoo', 0, 1.0), "overhead")
    elseif n == 9 then
        call ES_Chests('hfoo', 0)
    elseif n == 10 then
        call ES_Chests('hfoo', 8)
    elseif n == 11 then
        call ES_Chests('hhou', 16)
    endif
    call TimerStart(CreateTimer(), 1.0, false, function ES_Later)
    call SetCameraPosition(es_x, es_y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set es_x = GetStartLocationX(0)
    set es_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(es_x, es_y)
    call IP_Begin(72.0)
endfunction
