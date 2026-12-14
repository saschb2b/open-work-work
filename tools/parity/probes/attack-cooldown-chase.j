// #1149. Does a melee attacker chase during its weapon cooldown? A Neutral Hostile Rock Golem (collision 32, range 100,
// RngBuff 250, cooldown 1.35, damage point 0.3, backswing 0.3) attacks a paused Peasant (collision 16) on a flat map.
// At its first hit the Peasant is put `edge` beyond the Golem's collision edge, straight away from it, and stays there.
// `kind` swaps the attacker, for example 'nftb' (a ranged troll of collision 32, range 500, RngBuff 250, cooldown 1.6),
// and `startX` is where it is created.
// Each line gives seconds since the hit, the Golem's position, its order and the edge distance.
// See docs/games/warcraft-3/attack-damage.md.
// globals
// unit golem = null
// unit victim = null
// integer kind = 'ngst'
// real edge = 200.
// real startX = 140.
// real hitAt = -1.
// integer tick = 0
// timer clock = null
// endglobals
function Edge takes nothing returns real
    local real dx = GetUnitX(victim) - GetUnitX(golem)
    local real dy = GetUnitY(victim) - GetUnitY(golem)
    return SquareRoot(dx * dx + dy * dy) - 48.
endfunction
function Log takes string s returns nothing
    call Preload("PROBE " + R2S(TimerGetElapsed(clock) - hitAt) + " " + s + " " + R2S(GetUnitX(golem)) + " " + R2S(GetUnitY(golem)) + " " + I2S(GetUnitCurrentOrder(golem)) + " " + R2S(Edge()))
endfunction
function Hit takes nothing returns nothing
    local real dx
    local real dy
    local real d
    if hitAt < 0. then
        set hitAt = TimerGetElapsed(clock)
        set dx = GetUnitX(victim) - GetUnitX(golem)
        set dy = GetUnitY(victim) - GetUnitY(golem)
        set d = SquareRoot(dx * dx + dy * dy)
        call SetUnitX(victim, GetUnitX(golem) + dx / d * (edge + 48.))
        call SetUnitY(victim, GetUnitY(golem) + dy / d * (edge + 48.))
        call SetWidgetLife(victim, 220.)
    endif
    call Log("hit")
endfunction
function Swing takes nothing returns nothing
    call Log("swing")
endfunction
function Tick takes nothing returns nothing
    set tick = tick + 1
    call SetWidgetLife(victim, 220.)
    if hitAt >= 0. then
        call Log("at")
        if TimerGetElapsed(clock) - hitAt > 2.5 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("cooldown-chase.txt")
        endif
    elseif tick > 200 then
        call Preload("PROBE never hit")
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("cooldown-chase.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    local trigger a = CreateTrigger()
    local trigger b = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set clock = CreateTimer()
    call TimerStart(clock, 1000., false, null)
    set victim = CreateUnit(Player(0), 'hpea', 0., 0., 0.)
    call PauseUnit(victim, true)
    set golem = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), kind, startX, 0., 180.)
    call TriggerRegisterUnitEvent(a, victim, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(a, function Hit)
    call TriggerRegisterUnitEvent(b, victim, EVENT_UNIT_ATTACKED)
    call TriggerAddAction(b, function Swing)
    call TimerStart(CreateTimer(), 0.05, true, function Tick)
endfunction
