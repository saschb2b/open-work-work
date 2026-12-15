// Regression for #2469. Player 0 has one more row than the other players.
// Both input-live.txt and input-trace.txt must contain HOST followed by end before the done marker.
function Scene_Stage takes nothing returns nothing
    if GetLocalPlayer() == Player(0) then
        call IP_Row("HOST")
    endif
    call IP_Done()
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Begin(30.0)
endfunction
