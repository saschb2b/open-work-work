//===========================================================================
// PROBE: how 1.29.2 groups `and` and `or` in one expression without parentheses.
// Each PR line is one expression and its value for every combination of its operands, operand a changing slowest.
// The calls lines name the operands that were evaluated, in order, for the combination in front of them.
// Results: docs/games/warcraft-3/custom-map-script-contracts.md (`or` binds tighter than `and`).
//===========================================================================
globals
    string calls = ""
    integer bits = 0
endglobals

function V takes string name, integer place returns boolean
    local integer i = bits
    loop
        exitwhen place == 0
        set i = i / 2
        set place = place - 1
    endloop
    set calls = calls + name
    return i - (i / 2) * 2 == 1
endfunction

function B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Three takes integer which returns boolean
    if which == 0 then
        return V("a", 2) and V("b", 1) or V("c", 0)
    elseif which == 1 then
        return V("a", 2) or V("b", 1) and V("c", 0)
    elseif which == 2 then
        return not V("a", 2) and V("b", 1) or V("c", 0)
    endif
    return not V("a", 2) or V("b", 1) and V("c", 0)
endfunction

function Four takes integer which returns boolean
    if which == 0 then
        return V("a", 3) and V("b", 2) or V("c", 1) and V("d", 0)
    elseif which == 1 then
        return V("a", 3) or V("b", 2) and V("c", 1) or V("d", 0)
    elseif which == 2 then
        return V("a", 3) and V("b", 2) and V("c", 1) or V("d", 0)
    endif
    return V("a", 3) or V("b", 2) or V("c", 1) and V("d", 0)
endfunction

function Table takes string name, integer which, integer count returns nothing
    local string values = ""
    local string trace = ""
    local boolean b
    set bits = 0
    loop
        exitwhen bits == count
        set calls = ""
        if count == 8 then
            set b = Three(which)
        else
            set b = Four(which)
        endif
        set values = values + B(b)
        set trace = trace + " " + calls
        set bits = bits + 1
    endloop
    call Preload("PR " + name + " = " + values)
    call Preload("PR " + name + " calls" + trace)
endfunction

function main takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Table("a and b or c", 0, 8)
    call Table("a or b and c", 1, 8)
    call Table("not a and b or c", 2, 8)
    call Table("not a or b and c", 3, 8)
    call Table("a and b or c and d", 0, 16)
    call Table("a or b and c or d", 1, 16)
    call Table("a and b and c or d", 2, 16)
    call Table("a or b or c and d", 3, 16)
    call PreloadGenEnd("jass-precedence.txt")
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
endfunction
