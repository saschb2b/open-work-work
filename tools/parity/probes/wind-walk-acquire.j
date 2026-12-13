//===========================================================================
// PROBE (issue #875): whether a player's Blademaster under Wind Walk keeps his Attack order and acquires enemies in
// reach. Two 20 s scenes on Lost Temple's open lane, a level 10 Blademaster of player 0 (Wind Walk rank 3) and a
// creep Footman of 50000 life. s1: the Blademaster is ordered to attack the Footman and at 4 s to cast Wind Walk.
// s2: he casts Wind Walk where he stands and at 2 s the Footman appears 150 from him. Logs every order of the
// Blademaster, each cast, and each second his order, whether he carries the buff and how much life the Footman lost.
// `python3 tools/oww.py parity tools/parity/probes/wind-walk-acquire.j --record` splices it into (4)LostTemple.w3m.
// The results are in docs/games/warcraft-3/ai-spell-casting.md, "Thresholds measured in 1.29.2".
//
// globals
//     unit probe_master = null
//     unit probe_foot = null
//     real probe_foot_life = 50000.0
//     integer probe_tick = 0
//     integer probe_scene = 0
// endglobals
//===========================================================================
function Probe_Log takes string s returns nothing
    call Preload("PROBE s" + I2S(probe_scene) + " t=" + I2S(probe_tick) + " " + s)
endfunction

function Probe_Cast takes nothing returns nothing
    if GetTriggerUnit() == probe_master then
        call Probe_Log("cast " + GetObjectName(GetSpellAbilityId()))
    endif
endfunction

function Probe_Order takes nothing returns nothing
    if GetTriggerUnit() == probe_master then
        call Probe_Log("order " + OrderId2String(GetIssuedOrderId()))
    endif
endfunction

function Probe_Foot takes nothing returns nothing
    set probe_foot = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', GetUnitX(probe_master) + 150.0, GetUnitY(probe_master), 180.0)
    call BlzSetUnitMaxHP(probe_foot, 50000)
    call SetWidgetLife(probe_foot, 50000.0)
    set probe_foot_life = 50000.0
endfunction

function Probe_Master takes nothing returns nothing
    set probe_master = CreateUnit(Player(0), 'Obla', -2600.0, -2880.0, 0.0)
    call SetHeroLevel(probe_master, 10, false)
    call SelectHeroSkill(probe_master, 'AOwk')
    call SelectHeroSkill(probe_master, 'AOwk')
    call SelectHeroSkill(probe_master, 'AOwk')
    call SetUnitState(probe_master, UNIT_STATE_MANA, GetUnitState(probe_master, UNIT_STATE_MAX_MANA))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer lost = 0
    set probe_tick = probe_tick + 1
    if probe_foot != null then
        set lost = R2I(probe_foot_life - GetWidgetLife(probe_foot) + 0.5)
        set probe_foot_life = GetWidgetLife(probe_foot)
    endif
    call Probe_Log("s ord=" + OrderId2String(GetUnitCurrentOrder(probe_master)) + " buff=" + I2S(GetUnitAbilityLevel(probe_master, 'BOwk')) + " hit=" + I2S(lost))
    if probe_scene == 1 and probe_tick == 4 then
        call IssueImmediateOrder(probe_master, "windwalk")
    elseif probe_scene == 2 and probe_tick == 2 then
        call Probe_Foot()
    endif
    if probe_tick < 20 then
        return
    endif
    call RemoveUnit(probe_master)
    call RemoveUnit(probe_foot)
    set probe_foot = null
    set probe_tick = 0
    set probe_scene = probe_scene + 1
    if probe_scene > 2 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("wind-walk-acquire.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call Probe_Master()
    call IssueImmediateOrder(probe_master, "windwalk")
endfunction

function Probe_Scene takes nothing returns nothing
    set probe_scene = 1
    call Probe_Master()
    call Probe_Foot()
    call IssueTargetOrder(probe_master, "attack", probe_foot)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call Probe_Event(Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Order)
    call Probe_Event(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Order)
    call Probe_Event(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_Order)
    call TimerStart(CreateTimer(), 3.0, false, function Probe_Scene)
endfunction
