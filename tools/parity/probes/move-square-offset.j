// #685. On a flat map, repeat unreachable.j c47..51 with the same geometry translated one tile east,
// then with the start one tile farther west. Record the approach and the first order-free tick separately.
// Each line gives scene, deciseconds, position relative to the square centre, order and facing in degrees.
// Set scene=14 and stride=-1 for reverse order, or remaining=1 for a fresh first order at any scene.
// With fixedLayout, leave the same square in place between orders and vary the approach by gapStep.
// firstTicks > 0 holds the first trial for exactly that many ticks; firstGoal sends its Knight to the square's centre
// (0), to open ground 600 north of its start (1) or to a blocked point 256 north of the centre (2). firstOrders > 1
// gives it that many orders 1 s apart, alternating between the centre and 256 north of it.
// See docs/games/warcraft-3/move-unreachable-goal.md.
// globals
// unit knight = null
// integer scene = 0
// integer stride = 1
// integer remaining = 15
// real shift = 0.
// real facing = 0.
// boolean fixedLayout = false
// real gapStep = 0.
// integer trial = 0
// integer skipOrder = -1
// integer idleTicks = 11
// integer firstTicks = 0
// integer firstGoal = 0
// integer firstOrders = 1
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
    local boolean done
    set tick = tick + 1
    if knight != null then
        set done = tick > 10 and GetUnitCurrentOrder(knight) == 0 and (scene != skipOrder or tick >= idleTicks)
        if firstTicks > 0 and trial == 0 then
            set done = tick >= firstTicks
        endif
        if (tick >= 10 and tick <= 13) or tick == 26 or tick == 50 or done or tick >= 160 then
            call Preload("PROBE " + I2S(scene) + " " + I2S(tick) + " " + R2S(GetUnitX(knight)-cx) + " " + R2S(GetUnitY(knight)) + " " + I2S(GetUnitCurrentOrder(knight)) + " " + R2S(GetUnitFacing(knight)))
        endif
        if done or tick >= 160 then
            call RemoveUnit(knight)
            set knight = null
            if not fixedLayout then
                call Paint(true)
                set scene = scene + stride
            endif
            set trial = trial + 1
            set remaining = remaining - 1
        endif
    elseif remaining == 0 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("squares.txt")
    else
        set tick = 0
        set gap = 816.
        set cx = shift
        set h = 512. + 128.*ModuloInteger(scene,5)
        if scene >= 10 then
            set gap = 944.
        elseif scene >= 5 then
            set cx = shift + 128.
        endif
        set knight = CreateUnit(Player(0),'hkni',cx-h-gap-gapStep*trial,0.,facing)
        if not fixedLayout or trial == 0 then
            call Paint(false)
        endif
    endif
    if trial == 0 and knight != null and tick > 10 and ModuloInteger(tick, 10) == 0 and tick / 10 <= firstOrders then
        call IssuePointOrder(knight,"move",cx,256.*ModuloInteger(tick / 10 - 1, 2))
    endif
    if tick == 10 and knight != null and scene != skipOrder then
        if trial == 0 and firstGoal == 1 then
            call IssuePointOrder(knight,"move",GetUnitX(knight),600.)
        elseif trial == 0 and firstGoal == 2 then
            call IssuePointOrder(knight,"move",cx,256.)
        else
            call IssuePointOrder(knight,"move",cx,0.)
        endif
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.1,true,function Run)
endfunction
