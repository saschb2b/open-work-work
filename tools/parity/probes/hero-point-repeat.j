// Attack the stationary enemy's point once, then every 0.1, 0.3, 0.5 and 1 s.
// Each row gives the interval in ticks, elapsed ticks, offset, order and target life.
// globals
// unit rpHero
// unit rpFoe
// integer rpTick = 60
// integer rpCase = -1
// integer array rpPeriod
// endglobals

function RepeatPoint takes nothing returns nothing
    local integer every
    if rpTick >= 60 then
        if rpCase >= 0 then
            call RemoveUnit(rpHero)
            call RemoveUnit(rpFoe)
        endif
        set rpCase = rpCase + 1
        if rpCase == 5 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("heropointrepeat.txt")
            return
        endif
        set rpTick = 0
        set rpFoe = CreateUnit(Player(1), 'Hpal', -2500., -2880., 180.)
        call IssueImmediateOrder(rpFoe, "holdposition")
        set rpHero = CreateUnit(Player(0), 'Hpal', -3000., -2880., 0.)
    endif
    set every = rpPeriod[rpCase]
    if ModuloInteger(rpTick, 5) == 0 then
        call Preload("PROBE " + I2S(every) + " " + I2S(rpTick) + " " + I2S(R2I(GetUnitX(rpHero)-GetUnitX(rpFoe))) + " " + I2S(R2I(GetUnitY(rpHero)-GetUnitY(rpFoe))) + " " + I2S(GetUnitCurrentOrder(rpHero)) + " " + I2S(R2I(GetWidgetLife(rpFoe))))
    endif
    if ModuloInteger(rpTick, every) == 0 then
        call IssuePointOrder(rpHero, "attack", GetUnitX(rpFoe), GetUnitY(rpFoe))
    endif
    set rpTick = rpTick + 1
endfunction

function Probe_Start takes nothing returns nothing
    set rpPeriod[0] = 60
    set rpPeriod[1] = 1
    set rpPeriod[2] = 3
    set rpPeriod[3] = 5
    set rpPeriod[4] = 10
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.1, true, function RepeatPoint)
endfunction
