//===========================================================================
// PROBE: a tree that its own death trigger restores
//
// globals
//     string seen = ""
//     integer depth = 0
//     destructable tree = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function OnDeath takes nothing returns nothing
    set depth = depth + 1
    set seen = seen + " in " + I2S(R2I(GetDestructableLife(tree)))
    if depth < 5 then
        call DestructableRestoreLife(tree, 50.0, false)
    endif
    set seen = seen + " out " + I2S(R2I(GetDestructableLife(tree)))
    set depth = depth - 1
endfunction

function Late takes nothing returns nothing
    call P("1 s later" + seen)
    call Preload("PROBE done S end")
    call PreloadGenEnd("tree-restored-in-death.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set tree = CreateDestructable('LTlt', 0.0, 400.0, 0.0, 1.0, 0)
    call TriggerRegisterDeathEvent(t, tree)
    call TriggerAddAction(t, function OnDeath)
    call KillDestructable(tree)
    call P("after the call" + seen + " life " + I2S(R2I(GetDestructableLife(tree))))
    set seen = ""
    call TimerStart(CreateTimer(), 1.00, false, function Late)
endfunction
