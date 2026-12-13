function InitCustomPlayerSlots takes nothing returns nothing
    call SetPlayerRaceSelectable( Player(1), true )
    // call SetPlayerRaceSelectable( Player(1), false )
endfunction

function config takes nothing returns nothing
    call InitCustomPlayerSlots(  )
    if false then
        call SetPlayerRaceSelectable(Player(1), false)
    endif
    call SetPlayerRaceSelectable(Player(0),false)
endfunction

function main takes nothing returns nothing
    call SetPlayerRaceSelectable(Player(1), false)
endfunction
