// #1114. Splice into (4)LostTemple. Keep the camp for move-shore.j scene 0.
// Rows give time since the move, event, unit type, x and y, then life/visibility/hour
// for the walker, order/range/facing for guards, and damage or spell id for hits and casts.
// globals
// unit walker = null
// timer clock = null
// group camp = null
// integer sample = 0
// endglobals
function Log takes string s returns nothing
    call Preload("PROBE " + R2S(TimerGetElapsed(clock)) + " " + s)
endfunction
function Pos takes unit u returns string
    return I2S(GetUnitTypeId(u)) + " " + I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u)))
endfunction
function Spot takes nothing returns nothing
    local unit u = GetEnumUnit()
    if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
        if UnitIsSleeping(u) then
            call Log("asleep " + Pos(u))
        else
            call Log("guard " + Pos(u) + " " + I2S(GetUnitCurrentOrder(u)) + " " + R2S(GetUnitAcquireRange(u)) + " " + I2S(R2I(GetUnitFacing(u))))
        endif
    endif
    set u = null
endfunction
function Hit takes nothing returns nothing
    call Log("hit " + Pos(GetEventDamageSource()) + " " + R2S(GetEventDamage()))
endfunction
function Swing takes nothing returns nothing
    call Log("swing " + Pos(GetAttacker()))
endfunction
function Cast takes nothing returns nothing
    call Log("spell " + Pos(GetTriggerUnit()) + " " + I2S(GetSpellAbilityId()))
endfunction
function Watch takes nothing returns nothing
    local string seen = "hidden"
    if IsUnitVisible(walker, Player(PLAYER_NEUTRAL_AGGRESSIVE)) then
        set seen = "seen"
    endif
    call Log("walk " + Pos(walker) + " " + R2S(GetWidgetLife(walker)) + " " + seen + " " + R2S(GetFloatGameState(GAME_STATE_TIME_OF_DAY)))
    call ForGroup(camp, function Spot)
    set sample = sample + 1
    if sample >= 81 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("shore-attack.txt")
    endif
endfunction
function Walk takes nothing returns nothing
    local trigger a = CreateTrigger()
    local trigger b = CreateTrigger()
    local trigger c = CreateTrigger()
    set camp = CreateGroup()
    call GroupEnumUnitsInRange(camp, 1600., -7072., 500., null)
    set walker = CreateUnit(Player(0), 'hpea', 1600., -6400., 0.)
    call TriggerRegisterUnitEvent(a, walker, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(a, function Hit)
    call TriggerRegisterPlayerUnitEvent(b, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(b, function Swing)
    call TriggerRegisterPlayerUnitEvent(c, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(c, function Cast)
    set clock = CreateTimer()
    call TimerStart(clock, 100., false, null)
    call IssuePointOrder(walker, "move", 3728., -7024.)
    call Watch()
    call TimerStart(CreateTimer(), 0.1, true, function Watch)
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1., false, function Walk)
endfunction
