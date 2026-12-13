// #685. On a flat map, repeat unreachable.j c47..51 with the same geometry translated one tile east,
// then with the start one tile farther west. Record the approach and the first order-free tick separately.
// Each line gives scene, deciseconds, position relative to the square centre, and order. The first five
// scenes are the originals. See docs/games/warcraft-3/move-unreachable-goal.md.
// globals
// unit knight = null
// integer scene = 0
// integer tick = 0
// real h = 0
// real cx = 0
// real gap = 0
// endglobals
function Paint takes boolean open returns nothing
    local real x = -h + 16.
    local real y
    loop
        exitwhen x >= h
        set y = -h + 16.
        loop
            exitwhen y >= h
            call SetTerrainPathable(cx+x, y, PATHING_TYPE_WALKABILITY, open)
            set y = y + 32.
        endloop
        set x = x + 32.
    endloop
endfunction
function Run takes nothing returns nothing
    set tick = tick + 1
    if knight != null then
        if tick == 26 or tick == 50 or (tick > 10 and GetUnitCurrentOrder(knight) == 0) or tick >= 160 then
            call Preload("PROBE " + I2S(scene) + " " + I2S(tick) + " " + I2S(R2I(GetUnitX(knight)-cx)) + " " + I2S(R2I(GetUnitY(knight))) + " " + I2S(GetUnitCurrentOrder(knight)))
        endif
        if (tick > 10 and GetUnitCurrentOrder(knight) == 0) or tick >= 160 then
            call RemoveUnit(knight)
            set knight = null
            call Paint(true)
            set scene = scene + 1
        endif
    elseif scene >= 15 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("squares.txt")
    else
        set tick = 0
        set gap = 816.
        set h = 512. + 128.*ModuloInteger(scene,5)
        if scene >= 10 then
            set cx = 0.
            set gap = 944.
        elseif scene >= 5 then
            set cx = 128.
        endif
        set knight = CreateUnit(Player(0),'hkni',cx-h-gap,0.,0.)
        call Paint(false)
    endif
    if tick == 10 and knight != null then
        call IssuePointOrder(knight,"move",cx,0.)
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.1,true,function Run)
endfunction
