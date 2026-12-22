//===========================================================================
// PROBE: the gold of a Gold Mine under an Entangled one, and of a Haunted one made where that was (#3306). A row each:
//   STEP under GOLD ent GOLD h GOLD     GetResourceAmount of the covered mine, the Entangled one and the Haunted one
// A mine of 5000 is entangled, the script sets and adds gold on either, the tree dies, a second tree entangles the mine
// again, and all of it is removed in the frame that makes the Haunted Gold Mine. That one is removed in the frame that
// makes the next (again), and the last stands on a Gold Mine of 4000 the script made (on-mine).
// `python3 tools/oww.py parity tools/parity/probes/covered-mine-gold.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit cm_under = null
//     unit cm_tree = null
//     unit cm_ent = null
//     unit cm_h = null
//     real cm_x = 0.0
//     real cm_y = 0.0
// endglobals
//===========================================================================
function CM_Row takes string s returns nothing
    call Preload("PROBE " + s + " under " + I2S(GetResourceAmount(cm_under)) + " ent " + I2S(GetResourceAmount(cm_ent)) + " h " + I2S(GetResourceAmount(cm_h)))
endfunction

function CM_Find takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' and GetWidgetLife(GetEnumUnit()) > 0.405 then
        set cm_ent = GetEnumUnit()
    endif
endfunction

function CM_Entangle takes nothing returns nothing
    local group g = CreateGroup()
    set cm_tree = CreateUnit(Player(0), 'etol', cm_x, cm_y + 640.0, 270.0)
    call IssueTargetOrder(cm_tree, "entangleinstant", cm_under)
    call TriggerSleepAction(6.0)
    call GroupEnumUnitsInRange(g, cm_x, cm_y, 1000.0, null)
    call ForGroup(g, function CM_Find)
    call DestroyGroup(g)
    set g = null
endfunction

function CM_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CM_Run takes nothing returns nothing
    local group g = CreateGroup()
    set cm_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set cm_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    set cm_under = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', cm_x, cm_y, 270.0)
    call SetResourceAmount(cm_under, 5000)
    call CM_Entangle()
    call CM_Row("entangled")
    call SetResourceAmount(cm_under, 4321)
    call CM_Row("set-under")
    call SetResourceAmount(cm_ent, 3333)
    call CM_Row("set-ent")
    call AddResourceAmount(cm_under, 100)
    call CM_Row("add-under")
    call AddResourceAmount(cm_ent, 10)
    call CM_Row("add-ent")
    call KillUnit(cm_tree)
    call CM_Row("tree-dies")
    call TriggerSleepAction(3.0)
    call CM_Row("tree-dead")
    call RemoveUnit(cm_tree)
    call TriggerSleepAction(1.0)
    set cm_ent = null
    call CM_Entangle()
    call CM_Row("again")
    call RemoveUnit(cm_under)
    call RemoveUnit(cm_tree)
    call RemoveUnit(cm_ent)
    set cm_h = CreateBlightedGoldmine(Player(0), cm_x, cm_y, 270.0)
    call SetResourceAmount(cm_h, 2500)
    set cm_under = null
    set cm_ent = null
    call CM_Row("haunted")
    call TriggerSleepAction(1.0)
    call CM_Row("haunted-later")
    call RemoveUnit(cm_h)
    set cm_h = CreateBlightedGoldmine(Player(0), cm_x, cm_y, 270.0)
    call CM_Row("haunted-again")
    call TriggerSleepAction(1.0)
    call CM_Row("again-later")
    call GroupEnumUnitsInRange(g, cm_x, cm_y, 1000.0, null)
    call ForGroup(g, function CM_Clear)
    call DestroyGroup(g)
    set g = null
    call TriggerSleepAction(1.0)
    set cm_under = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', cm_x, cm_y, 270.0)
    call SetResourceAmount(cm_under, 4000)
    set cm_h = CreateBlightedGoldmine(Player(0), cm_x, cm_y, 270.0)
    call CM_Row("on-mine")
    call SetResourceAmount(cm_under, 3000)
    call CM_Row("on-mine-under")
    call SetResourceAmount(cm_h, 2000)
    call CM_Row("on-mine-h")
    call RemoveUnit(cm_h)
    call TriggerSleepAction(1.0)
    call CM_Row("on-mine-removed")
    call Preload("PROBE done S end")
    call PreloadGenEnd("covered-mine-gold.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CM_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CM_Run)
endfunction
