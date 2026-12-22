//===========================================================================
// PROBE: more about the death event of trees: at which life they die, what a maximum of 0 does, in which order two
// triggers of one tree run, and what the event still reads of a removed tree.
//
// globals
//     integer ran = 0
//     string seen = ""
//     destructable tree = null
//     unit hitter = null
//     integer rows = 0
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function First takes nothing returns nothing
    set ran = ran + 1
    set seen = seen + " first " + I2S(R2I(GetDestructableLife(tree) * 100.0)) + "/" + I2S(R2I(GetDestructableMaxLife(tree)))
    set seen = seen + " type " + B(GetDestructableTypeId(GetTriggerDestructable()) == 'LTlt') + " same " + B(GetTriggerDestructable() == tree)
endfunction

function Second takes nothing returns nothing
    set seen = seen + " second"
endfunction

function Tree takes nothing returns nothing
    local trigger t = CreateTrigger()
    set rows = rows + 1
    set tree = CreateDestructable('LTlt', 150.0 * rows - 1500.0, 400.0, 0.0, 1.0, 0)
    call TriggerRegisterDeathEvent(t, tree)
    call TriggerAddAction(t, function First)
    set ran = 0
    set seen = ""
endfunction

function Row takes string s returns nothing
    call P(s + " ran " + I2S(ran) + " life " + I2S(R2I(GetDestructableLife(tree) * 100.0)) + "/" + I2S(R2I(GetDestructableMaxLife(tree))) + seen)
    set seen = ""
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t
    call PreloadGenClear()
    call PreloadGenStart()
    set hitter = CreateUnit(Player(15), 'hfoo', 0.0, -400.0, 0.0)

    call Tree()
    call SetDestructableLife(tree, 0.40)
    call Row("SetDestructableLife 0.40")
    call Tree()
    call SetDestructableLife(tree, 0.41)
    call Row("SetDestructableLife 0.41")
    call SetDestructableLife(tree, -3.0)
    call Row("SetDestructableLife -3")
    call Tree()
    call SetWidgetLife(tree, 0.40)
    call Row("SetWidgetLife 0.40")
    call Tree()
    call UnitDamageTarget(hitter, tree, 49.7, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call Row("49.7 of 50 damage")
    call Tree()
    call UnitDamageTarget(hitter, tree, 49.5, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call Row("49.5 of 50 damage")

    call Tree()
    call SetDestructableMaxLife(tree, 0.0)
    call Row("SetDestructableMaxLife 0")
    call KillDestructable(tree)
    call Row("then KillDestructable")
    call Tree()
    call SetDestructableMaxLife(tree, 0.0)
    call SetDestructableLife(tree, 0.0)
    call Row("SetDestructableMaxLife 0 then SetDestructableLife 0")
    call Tree()
    call SetDestructableMaxLife(tree, 0.0)
    call RemoveDestructable(tree)
    call Row("SetDestructableMaxLife 0 then RemoveDestructable")
    call Tree()
    call SetDestructableMaxLife(tree, 20.0)
    call Row("SetDestructableMaxLife 20")
    call SetDestructableMaxLife(tree, 200.0)
    call Row("SetDestructableMaxLife 200")
    call SetDestructableLife(tree, 500.0)
    call Row("SetDestructableLife 500")

    call Tree()
    set t = CreateTrigger()
    call TriggerRegisterDeathEvent(t, tree)
    call TriggerAddAction(t, function Second)
    call KillDestructable(tree)
    call Row("two triggers")
    call DestructableRestoreLife(tree, 30.0, true)
    call Row("DestructableRestoreLife 30")
    call RemoveDestructable(tree)
    call Row("RemoveDestructable")
    set t = CreateTrigger()
    call P("registering on the removed one gives null " + B(TriggerRegisterDeathEvent(t, tree) == null))

    call Preload("PROBE done S end")
    call PreloadGenEnd("tree-death-more.txt")
endfunction
