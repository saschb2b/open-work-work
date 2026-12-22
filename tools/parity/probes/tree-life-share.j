//===========================================================================
// PROBE: a tree's life after its maximum changes, and what the life natives do to a dead one. Each row: the calls,
// then life and maximum in hundredths, how often its death ran, and whether a second kill still counts.
//
// globals
//     integer ran = 0
//     destructable tree = null
//     integer column = 0
// endglobals
//===========================================================================
function OnDeath takes nothing returns nothing
    set ran = ran + 1
endfunction

function New takes nothing returns nothing
    local trigger t = CreateTrigger()
    set column = column + 1
    set tree = CreateDestructable('LTlt', -640.0 + column * 128.0, 640.0, 0.0, 1.0, 0)
    call TriggerRegisterDeathEvent(t, tree)
    call TriggerAddAction(t, function OnDeath)
    set ran = 0
endfunction

function Row takes string s returns nothing
    call Preload("PROBE " + s + ": " + I2S(R2I(GetDestructableLife(tree) * 100.0)) + "/" + I2S(R2I(GetDestructableMaxLife(tree) * 100.0)) + " ran " + I2S(ran))
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call New()
    call Row("new")
    call SetDestructableLife(tree, 25.0)
    call Row("SetDestructableLife 25")
    call SetDestructableMaxLife(tree, 20.0)
    call Row("SetDestructableMaxLife 20")
    call SetDestructableMaxLife(tree, 200.0)
    call Row("SetDestructableMaxLife 200")
    call SetDestructableMaxLife(tree, -5.0)
    call Row("SetDestructableMaxLife -5")
    call SetDestructableMaxLife(tree, 100.0)
    call Row("SetDestructableMaxLife 100")
    call SetDestructableLife(tree, 30.0)
    call Row("SetDestructableLife 30")
    call New()
    call SetDestructableLife(tree, 1.0)
    call SetDestructableMaxLife(tree, 10.0)
    call Row("a life of 1 of 50, then SetDestructableMaxLife 10")
    call KillDestructable(tree)
    call Row("then KillDestructable")
    call New()
    call KillDestructable(tree)
    call Row("KillDestructable")
    call SetDestructableMaxLife(tree, 100.0)
    call Row("SetDestructableMaxLife 100 of the dead")
    call SetDestructableLife(tree, 30.0)
    call Row("SetDestructableLife 30 of the dead")
    call KillDestructable(tree)
    call Row("KillDestructable again")
    call SetWidgetLife(tree, 30.0)
    call Row("SetWidgetLife 30 of the dead")
    call KillDestructable(tree)
    call Row("KillDestructable a third time")
    call DestructableRestoreLife(tree, 0.0, false)
    call Row("DestructableRestoreLife 0")
    call DestructableRestoreLife(tree, 0.3, false)
    call Row("DestructableRestoreLife 0.3")
    call KillDestructable(tree)
    call Row("then KillDestructable")
    call DestructableRestoreLife(tree, 500.0, false)
    call Row("DestructableRestoreLife 500")
    call KillDestructable(tree)
    call Row("KillDestructable at last")
    call New()
    call SetDestructableLife(tree, 25.0)
    call DestructableRestoreLife(tree, 10.0, false)
    call Row("DestructableRestoreLife 10 of the living")
    call Preload("PROBE done S end")
    call PreloadGenEnd("tree-life-share.txt")
endfunction
