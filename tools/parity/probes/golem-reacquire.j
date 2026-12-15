// #1247. At noon a troll alerts a golem to a Peasant on Hold Position.
// globals
// unit gl_g = null
// unit gl_t = null
// unit gl_p = null
// integer gl_d = 450
// integer gl_acq = 0
// integer gl_cast = 0
// integer gl_swing = 0
// endglobals

function Gl_Acquire takes nothing returns nothing
    if GetTriggerUnit() == gl_g and GetEventTargetUnit() == gl_p then
        set gl_acq = gl_acq + 1
    endif
endfunction

function Gl_Cast takes nothing returns nothing
    if GetTriggerUnit() == gl_g and GetIssuedOrderId() == 852252 and GetOrderTargetUnit() == gl_p then
        set gl_cast = gl_cast + 1
    endif
endfunction

function Gl_Swing takes nothing returns nothing
    if GetAttacker() == gl_g and GetTriggerUnit() == gl_p then
        set gl_swing = gl_swing + 1
    endif
endfunction

function Gl_Peasant takes nothing returns nothing
    set gl_p = CreateUnit(Player(0), 'hpea', -3700. + I2R(gl_d), -1200., 180.)
    call Preload("PROBE " + I2S(gl_d) + " dx " + I2S(R2I(GetUnitX(gl_p) - GetUnitX(gl_g))) + " dy " + I2S(R2I(GetUnitY(gl_p) - GetUnitY(gl_g))))
    call IssueImmediateOrder(gl_p, "holdposition")
endfunction

function Gl_Next takes nothing returns nothing
    local trigger a = CreateTrigger()
    if gl_g != null then
        call Preload("PROBE " + I2S(gl_d) + " acq " + I2S(gl_acq) + " cast " + I2S(gl_cast) + " swing " + I2S(gl_swing))
        call RemoveUnit(gl_g)
        call RemoveUnit(gl_t)
        call RemoveUnit(gl_p)
        set gl_d = gl_d + 25
    endif
    if gl_d > 575 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("golem-reacquire.txt")
        return
    endif
    set gl_acq = 0
    set gl_cast = 0
    set gl_swing = 0
    set gl_t = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', -3600., -1300., 0.)
    set gl_g = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngst', -3700., -1200., 0.)
    call SetUnitAcquireRange(gl_t, 500.)
    call SetUnitAcquireRange(gl_g, 500.)
    call TriggerRegisterUnitEvent(a, gl_g, EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(a, function Gl_Acquire)
    call TimerStart(CreateTimer(), 0.5, false, function Gl_Peasant)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger cast = CreateTrigger()
    local trigger hit = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.)
    call SetTimeOfDayScale(0.)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(cast, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(cast, function Gl_Cast)
    call TriggerRegisterPlayerUnitEvent(hit, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(hit, function Gl_Swing)
    call TimerStart(CreateTimer(), 4.0, true, function Gl_Next)
endfunction
