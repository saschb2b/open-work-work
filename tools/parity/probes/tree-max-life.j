//===========================================================================
// PROBE: how SetDestructableMaxLife rounds the maximum and the life a standing tree keeps. A row is the life and the
// most life after the call, in hundredths.
//
// globals
//     destructable tree = null
// endglobals
//===========================================================================
function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Try takes real life, real max returns nothing
    set tree = CreateDestructable('LTlt', 500.0, 500.0, 0.0, 1.0, 0)
    call SetDestructableLife(tree, life)
    call SetDestructableMaxLife(tree, max)
    call P(R2S(life) + " of 50, then " + R2S(max) + ": " + I2S(R2I(GetDestructableLife(tree) * 100.0 + 0.5)) + "/" + I2S(R2I(GetDestructableMaxLife(tree) * 100.0 + 0.5)))
    call RemoveDestructable(tree)
endfunction

function Late takes nothing returns nothing
    call Try(10.0, 12.0)
    call Try(12.0, 12.0)
    call Try(30.5, 50.0)
    call Try(30.5, 100.0)
    call Try(49.7, 25.0)
    call Try(50.0, 10.4)
    call Try(50.0, 10.5)
    call Try(50.0, 10.7)
    call Try(50.0, 11.5)
    call Try(5.0, 10.7)
    call Try(3.0, 25.0)
    call Try(2.0, 25.0)
    call Try(1.0, 25.0)
    call Try(0.6, 1.0)
    call Try(50.0, 0.6)
    call Try(50.0, 1000000.0)
    call Preload("PROBE done S end")
    call PreloadGenEnd("tree-max-life.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.50, false, function Late)
endfunction
