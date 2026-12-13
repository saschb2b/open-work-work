//===========================================================================
// PROBE (issue #819): what 1.29.2's creep Blademaster (Neutral Hostile, level 10, Wind Walk rank 3, no AI script) does
// after the Wind Walk he casts under a third of his life mid-fight: whether he attacks again (breaking it) and whether
// he casts it again. One 40 s scene on Lost Temple's open lane: he fights player 0's Footman of 50000 life at 36% of
// his life, at 30% from 6 s on, held there each second. Logs every order of his, each cast, and each second his order,
// whether he carries Wind Walk's buff, how much life the Footman lost in that second and how far he stands from where
// he began. `python3 tools/oww.py parity tools/parity/probes/ai-cast-wind-walk-after.j --record` splices it into
// (4)LostTemple.w3m. The results are in docs/games/warcraft-3/ai-spell-casting.md, "Thresholds measured in 1.29.2".
//
// globals
//     timer probe_clock = CreateTimer()
//     unit probe_master = null
//     unit probe_foot = null
//     real probe_foot_life = 50000.0
//     integer probe_tick = 0
// endglobals
//===========================================================================
function Probe_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(probe_tick) + " " + s)
endfunction

function Probe_Life takes unit u returns string
    return I2S(R2I(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE) + 0.5)) + "%"
endfunction

function Probe_Cast takes nothing returns nothing
    call Probe_Log("cast " + GetObjectName(GetSpellAbilityId()) + " life=" + Probe_Life(GetTriggerUnit()))
endfunction

function Probe_Order takes nothing returns nothing
    if GetTriggerUnit() == probe_master then
        call Probe_Log("order " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function Probe_Tick takes nothing returns nothing
    local real dx
    local real dy
    local integer lost
    set probe_tick = probe_tick + 1
    if probe_tick > 40 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-cast-wind-walk-after.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    if probe_tick >= 6 then
        call SetWidgetLife(probe_master, GetUnitState(probe_master, UNIT_STATE_MAX_LIFE) * 0.30)
    endif
    set dx = GetUnitX(probe_master) + 2600.0
    set dy = GetUnitY(probe_master) + 2880.0
    set lost = R2I(probe_foot_life - GetWidgetLife(probe_foot) + 0.5)
    set probe_foot_life = GetWidgetLife(probe_foot)
    call Probe_Log("s ord=" + OrderId2String(GetUnitCurrentOrder(probe_master)) + " buff=" + I2S(GetUnitAbilityLevel(probe_master, 'BOwk')) + " hit=" + I2S(lost) + " away=" + I2S(R2I(SquareRoot(dx * dx + dy * dy) / 50.0) * 50))
endfunction

function Probe_Scene takes nothing returns nothing
    set probe_master = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Obla', -2600.0, -2880.0, 0.0)
    call UnitAddSleepPerm(probe_master, false)
    call SetHeroLevel(probe_master, 10, false)
    call SelectHeroSkill(probe_master, 'AOwk')
    call SelectHeroSkill(probe_master, 'AOwk')
    call SelectHeroSkill(probe_master, 'AOwk')
    call SetUnitState(probe_master, UNIT_STATE_MANA, GetUnitState(probe_master, UNIT_STATE_MAX_MANA))
    call SetWidgetLife(probe_master, GetUnitState(probe_master, UNIT_STATE_MAX_LIFE) * 0.36)
    set probe_foot = CreateUnit(Player(0), 'hfoo', -2350.0, -2880.0, 180.0)
    call BlzSetUnitMaxHP(probe_foot, 50000)
    call SetWidgetLife(probe_foot, 50000.0)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(probe_clock, 100000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call Probe_Event(n, EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_Order)
    call TimerStart(CreateTimer(), 3.0, false, function Probe_Scene)
endfunction
