// #2173: alternate owners, remove the first Paladin and kill the second during the first cycle.
// Compare the multiset in each group of 15, since the engines draw different random sequences.
// globals
//     integer np_count = 45
// endglobals
function Probe_Start takes nothing returns nothing
    local integer i = 0
    local unit array h
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == np_count
        if i == 6 then
            call RemoveUnit(h[0])
        endif
        if i == 7 then
            call KillUnit(h[1])
        endif
        set h[i] = CreateUnit(Player(ModuloInteger(i,2)), 'Hpal', 100.0*i, 0.0, 0.0)
        call Preload("PROBE name " + I2S(i) + " " + GetHeroProperName(h[i]))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("name-pool.txt")
endfunction
