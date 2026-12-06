function config takes nothing returns nothing
endfunction
function main takes nothing returns nothing
call FogMaskEnable(false)
call FogEnable(false)
call CreateUnit(Player(0), 'hfoo', -768.0, 0.0, 0.0)
call CreateUnit(Player(1), 'hfoo', 768.0, 0.0, 0.0)
endfunction
