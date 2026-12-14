//===========================================================================
// PROBE (issue #2184): which orders a Neutral Hostile Gargoyle issues around a script's Stone Form and its way back.
// A creep issues "stop" and 851974 as it is made (#982); does it issue them again as it changes form? The Gargoyle is
// made at 0.5 s, ordered `stoneform` at 1 s and `unstoneform` at 4 s, Stone Form researched for Neutral Hostile. Each
// order and spell event is logged with a running number, and a line after each native returns. To 7 s.
// 1.29.2: "stop" and 851974 inside CreateUnit, as here; both orders refused (ok=0), so the morph question stays open
// (#2325).
// `python3 tools/oww.py parity tools/parity/probes/creep-morph-orders.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit cm_u = null
//     integer cm_seq = 0
//     integer cm_tick = 0
// endglobals
//===========================================================================
function CM_Log takes string s returns nothing
    set cm_seq = cm_seq + 1
    call Preload("PROBE garg #" + I2S(cm_seq) + " t=" + I2S(cm_tick) + " " + s)
endfunction

function CM_OrderEvent takes nothing returns nothing
    if GetUnitTypeId(GetTriggerUnit()) == 'ugar' or GetUnitTypeId(GetTriggerUnit()) == 'ugrm' then
        call CM_Log("order " + I2S(GetIssuedOrderId()) + " " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function CM_SpellEvent takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string k = "endcast"
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set k = "channel"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set k = "effect"
    endif
    if GetUnitTypeId(GetTriggerUnit()) == 'ugar' or GetUnitTypeId(GetTriggerUnit()) == 'ugrm' then
        call CM_Log(k + " " + GetObjectName(GetSpellAbilityId()))
    endif
    set e = null
endfunction

function CM_Tick takes nothing returns nothing
    local boolean ok
    set cm_tick = cm_tick + 1
    if cm_tick == 5 then
        set cm_u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ugar', -300.0, -400.0, 270.0)
        call CM_Log("made " + GetObjectName(GetUnitTypeId(cm_u)))
    elseif cm_tick == 10 then
        set ok = IssueImmediateOrder(cm_u, "stoneform")
        call CM_Log("stoneform returned ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " now=" + I2S(GetIssuedOrderId()))
    elseif cm_tick == 40 then
        set ok = IssueImmediateOrder(cm_u, "unstoneform")
        call CM_Log("unstoneform returned ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)))
    endif
    if cm_tick == 20 or cm_tick == 39 or cm_tick == 41 or cm_tick == 50 then
        call CM_Log("state " + GetObjectName(GetUnitTypeId(cm_u)) + " ord=" + I2S(GetUnitCurrentOrder(cm_u)))
    endif
    if cm_tick >= 70 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-morph-orders.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger e = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Rusg', 1)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function CM_OrderEvent)
    call TriggerRegisterPlayerUnitEvent(e, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(e, function CM_SpellEvent)
    call TimerStart(CreateTimer(), 0.1, true, function CM_Tick)
endfunction
