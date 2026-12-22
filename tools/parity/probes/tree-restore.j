//===========================================================================
// PROBE: what a dead tree's life natives take. DestructableRestoreLife, SetDestructableLife and SetWidgetLife with a
// life at and around the 0.405 a unit dies at, on a tree that lies dead and on one that stands; and a maximum life of 0
// that is raised again. A row is the life and the most life after the call, in hundredths, and the events so far.
//
// globals
//     integer ran = 0
//     destructable tree = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnDeath takes nothing returns nothing
    set ran = ran + 1
endfunction

function Row takes string s returns nothing
    call P(s + ": " + I2S(R2I(GetDestructableLife(tree) * 100.0 + 0.5)) + "/" + I2S(R2I(GetDestructableMaxLife(tree) * 100.0 + 0.5)) + " ran " + I2S(ran))
endfunction

function New takes nothing returns nothing
    local trigger t = CreateTrigger()
    set tree = CreateDestructable('LTlt', 500.0, 500.0, 0.0, 1.0, 0)
    call TriggerRegisterDeathEvent(t, tree)
    call TriggerAddAction(t, function OnDeath)
    set ran = 0
endfunction

function Dead takes nothing returns nothing
    call New()
    call KillDestructable(tree)
    set ran = 0
endfunction

function Restore takes real life returns nothing
    call Dead()
    call DestructableRestoreLife(tree, life, false)
    call Row("DestructableRestoreLife " + R2S(life) + " of the dead")
    call KillDestructable(tree)
    call Row("then KillDestructable")
endfunction

function Late takes nothing returns nothing
    call Restore(0.0)
    call Restore(-5.0)
    call Restore(0.3)
    call Restore(0.41)
    call Restore(10.0)
    call Restore(70.0)
    call Dead()
    call SetDestructableLife(tree, 0.3)
    call Row("SetDestructableLife 0.3 of the dead")
    call SetDestructableLife(tree, 0.41)
    call Row("SetDestructableLife 0.41 of the dead")
    call Dead()
    call SetWidgetLife(tree, 0.3)
    call Row("SetWidgetLife 0.3 of the dead")
    call SetWidgetLife(tree, 0.41)
    call Row("SetWidgetLife 0.41 of the dead")
    call New()
    call SetDestructableMaxLife(tree, 0.0)
    call Row("SetDestructableMaxLife 0")
    call SetDestructableMaxLife(tree, 100.0)
    call Row("SetDestructableMaxLife 100 after it")
    call KillDestructable(tree)
    call Row("then KillDestructable")
    call New()
    call SetDestructableMaxLife(tree, 0.0)
    call SetDestructableLife(tree, 10.0)
    call Row("SetDestructableMaxLife 0, SetDestructableLife 10")
    call DestructableRestoreLife(tree, 10.0, false)
    call Row("then DestructableRestoreLife 10")
    call KillDestructable(tree)
    call Row("then KillDestructable")
    call SetDestructableMaxLife(tree, 100.0)
    call Row("then SetDestructableMaxLife 100")
    call New()
    call SetDestructableMaxLife(tree, 0.5)
    call Row("SetDestructableMaxLife 0.5")
    call SetDestructableMaxLife(tree, 0.3)
    call Row("SetDestructableMaxLife 0.3")
    call KillDestructable(tree)
    call Row("then KillDestructable")
    call New()
    call SetDestructableLife(tree, 20.0)
    call SetDestructableMaxLife(tree, -100.0)
    call Row("a life of 20 of 50, then SetDestructableMaxLife -100")
    call SetDestructableMaxLife(tree, 200.0)
    call Row("SetDestructableMaxLife 200")
    call New()
    call SetDestructableLife(tree, 0.5)
    call SetDestructableMaxLife(tree, 100.0)
    call Row("a life of 0.5 of 50, then SetDestructableMaxLife 100")
    call Preload("PROBE done S end")
    call PreloadGenEnd("tree-restore.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.50, false, function Late)
endfunction
