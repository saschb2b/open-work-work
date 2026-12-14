// Group attack spread: where 12 Footmen given one GroupPointOrder "attack" end up in 1.29.2, against the same block
// given "move". Two blocks of 12 Footmen of Player 0 (3 deep, 4 wide, 72 apart) on Lost Temple's open lane: block a
// (units 0..11) at (-3400, -2880) attack-moved to (-1600, -2880) at 1 s; block b (units 12..23) made at 12 s at the
// same start and moved there by "move". Nobody else is near. Lines: "P <i> <x> <y>" for every unit at 10 s after its
// order. A move's 12 Footmen end in a grid round the point 225 from it on average (group-order-spread.md); 12 ordered
// one by one end packed round it (98). `python3 tools/oww.py parity tools/parity/probes/group-attack-spread.j
// --record` splices it into (4)LostTemple.w3m. See docs/games/warcraft-3/crowd-melee.md.
// globals
// unit array spread_units
// group spread_a = null
// group spread_b = null
// endglobals

function Spread_Block takes integer first, group g returns nothing
    local integer i = 0
    loop
        exitwhen i >= 12
        set spread_units[first + i] = CreateUnit(Player(0), 'hfoo', -3400.0 + (i / 4 - 1) * 72.0, -2880.0 + (ModuloInteger(i, 4) - 1.5) * 72.0, 0.0)
        call GroupAddUnit(g, spread_units[first + i])
        set i = i + 1
    endloop
endfunction

function Spread_Log takes integer first returns nothing
    local integer i = 0
    loop
        exitwhen i >= 12
        call Preload("PROBE " + I2S(first) + " P " + I2S(first + i) + " " + I2S(R2I(GetUnitX(spread_units[first + i]))) + " " + I2S(R2I(GetUnitY(spread_units[first + i]))))
        set i = i + 1
    endloop
endfunction

function Spread_EndB takes nothing returns nothing
    call Spread_Log(12)
    call Preload("PROBE done S end")
    call PreloadGenEnd("group-attack-spread.txt")
endfunction

function Spread_OrderB takes nothing returns nothing
    call GroupPointOrder(spread_b, "move", -1600.0, -2880.0)
    call TimerStart(CreateTimer(), 10.0, false, function Spread_EndB)
endfunction

function Spread_EndA takes nothing returns nothing
    local integer i = 0
    call Spread_Log(0)
    loop
        exitwhen i >= 12
        call RemoveUnit(spread_units[i])
        set i = i + 1
    endloop
    call Spread_Block(12, spread_b)
    call TimerStart(CreateTimer(), 1.0, false, function Spread_OrderB)
endfunction

function Spread_OrderA takes nothing returns nothing
    call GroupPointOrder(spread_a, "attack", -1600.0, -2880.0)
    call TimerStart(CreateTimer(), 10.0, false, function Spread_EndA)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set spread_a = CreateGroup()
    set spread_b = CreateGroup()
    call Spread_Block(0, spread_a)
    call TimerStart(CreateTimer(), 1.0, false, function Spread_OrderA)
endfunction
