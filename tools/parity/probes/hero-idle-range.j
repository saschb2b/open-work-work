// #2336. Mountain King facing east or north, Footman 300 north facing south.
// Cases 0/1 keep default acquisition, 2/3 request zero, 4/5 request 51.
// Rows give case, 20 ms tick, then x/y offsets, facing, order and acquisition for each unit.
// globals
// unit irHero
// unit irFoot
// integer irCase = -1
// integer irTick = 26
// endglobals

function IdleRow takes unit u returns string
    return I2S(R2I(GetUnitX(u)+3000.))+" "+I2S(R2I(GetUnitY(u)+2880.))+" "+I2S(R2I(GetUnitFacing(u)))+" "+I2S(GetUnitCurrentOrder(u))+" "+I2S(R2I(GetUnitAcquireRange(u)))
endfunction

function IdleTick takes nothing returns nothing
    local real r = 0.
    if irTick > 25 then
        if irCase >= 0 then
            call RemoveUnit(irHero)
            call RemoveUnit(irFoot)
        endif
        set irCase = irCase + 1
        if irCase == 6 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("heroidlerange.txt")
            return
        endif
        set irTick = 0
        if irCase >= 4 then
            set r = 51.
        endif
        set irHero = CreateUnit(Player(0), 'Hmkg', -3000., -2880., 90.*ModuloInteger(irCase,2))
        if irCase >= 2 then
            call SetUnitAcquireRange(irHero, r)
        endif
        set irFoot = CreateUnit(Player(1), 'hfoo', -3000., -2580., 270.)
        if irCase >= 2 then
            call SetUnitAcquireRange(irFoot, r)
        endif
    endif
    call Preload("PROBE "+I2S(irCase)+" "+I2S(irTick)+" "+IdleRow(irHero)+" "+IdleRow(irFoot))
    set irTick = irTick + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.02, true, function IdleTick)
endfunction
