// #1228. A Footman stands inside a U of paused Neutral Passive Footmen that opens away from its goal: a wall of
// `wall` units 32 apart, `ahead` in front of it, and `side` units 32 apart down each end. At 1 s it is ordered 2000
// ahead. Each line gives deciseconds, position, order and facing; the run ends when it is past the wall or at 20 s.
// SetUnitX/Y puts each blocker exactly, since CreateUnit would push overlapping ones apart.
// See docs/games/warcraft-3/unit-placement-cells.md.
// globals
// unit mover = null
// integer wall = 21
// integer side = 8
// real ahead = 100.
// integer tick = 0
// endglobals
function Block takes real x, real y returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', x, y, 270.)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call PauseUnit(u, true)
    set u = null
endfunction
function Run takes nothing returns nothing
    local boolean done
    set tick = tick + 1
    set done = GetUnitY(mover) > ahead + 40. or tick >= 200
    if ModuloInteger(tick, 5) == 0 or done then
        call Preload("PROBE " + I2S(tick) + " " + R2S(GetUnitX(mover)) + " " + R2S(GetUnitY(mover)) + " " + I2S(GetUnitCurrentOrder(mover)) + " " + R2S(GetUnitFacing(mover)))
    endif
    if tick == 10 then
        call IssuePointOrder(mover, "move", 0., 2000.)
    endif
    if done then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("upocket.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    local integer i = 0
    local real half = 16. * (wall - 1)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= wall
        call Block(-half + 32. * i, ahead)
        set i = i + 1
    endloop
    set i = 1
    loop
        exitwhen i > side
        call Block(-half, ahead - 32. * i)
        call Block(half, ahead - 32. * i)
        set i = i + 1
    endloop
    set mover = CreateUnit(Player(0), 'hfoo', 0., 0., 90.)
    call TimerStart(CreateTimer(), 0.1, true, function Run)
endfunction
