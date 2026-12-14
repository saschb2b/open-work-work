// #1328. When does a Neutral Hostile creep made by CreateUnit at night fall asleep, and does an enemy nearby
// keep it awake? With tod >= 0 the clock is set to tod first (tod < 0 leaves the map's own, 0:00 on a new map).
// A Forest Troll Berserker (`kind`) appears at (0, 0) facing east; at `appear` seconds a paused Peasant of Player 0
// appears `dist` east of it (dist 0: none; appear < 0: just before the creep). Every 0.1 s for 20 s a line gives the tick, whether the creep sleeps,
// its order, its x, the Peasant's life and the time of day. See docs/games/warcraft-3/creep-sleep.md.
// globals
// integer kind = 'nftb'
// real dist = 140.
// real appear = 0.
// real tod = -1.
// unit creep = null
// unit prey = null
// integer tick = 0
// endglobals
function Sample takes nothing returns nothing
    local real life = -1.
    local integer asleep = 0
    if R2I(appear * 10. + 0.5) == tick and dist > 0. then
        set prey = CreateUnit(Player(0), 'hpea', dist, 0., 180.)
        call PauseUnit(prey, true)
    endif
    if prey != null then
        set life = GetWidgetLife(prey)
    endif
    if UnitIsSleeping(creep) then
        set asleep = 1
    endif
    call Preload("PROBE " + I2S(tick) + " " + I2S(asleep) + " " + I2S(GetUnitCurrentOrder(creep)) + " " + R2S(GetUnitX(creep)) + " " + R2S(life) + " " + R2S(GetFloatGameState(GAME_STATE_TIME_OF_DAY)))
    set tick = tick + 1
    if tick > 200 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-sleep.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    if tod >= 0. then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, tod)
    endif
    if appear < 0. then
        set prey = CreateUnit(Player(0), 'hpea', dist, 0., 180.)
        call PauseUnit(prey, true)
    endif
    set creep = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), kind, 0., 0., 0.)
    call Sample()
    call TimerStart(CreateTimer(), 0.1, true, function Sample)
endfunction
