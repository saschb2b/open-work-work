//===========================================================================
// PROBE (#3065, #1710): where Mass Teleport goes when a script aims it at a unit its list does not simply take. The
// centre creeps are removed. Every 4.5 s a fresh level 10 Paladin of Player 0 at (-1000, 0) gets AHmt and the order at a
// Footman at (-800, 0), at that point, or at itself. "mate" rounds have an own Footman at (-800, 600) as well. A row
// holds the answer, the issued event (t target, p point) and where the Paladin stands 4 s later.
//
// globals
//     string array mt_kind
//     integer array mt_owner
//     boolean array mt_mate
//     integer mt_n = 0
//     integer mt_at = -1
//     unit mt_unit = null
//     string mt_row = ""
//     string mt_log = ""
//     group mt_old = null
// endglobals
//===========================================================================
function MT_Add takes string kind, integer owner, boolean mate returns nothing
    set mt_kind[mt_n] = kind
    set mt_owner[mt_n] = owner
    set mt_mate[mt_n] = mate
    set mt_n = mt_n + 1
endfunction

function MT_Event takes nothing returns nothing
    if GetTriggerUnit() != mt_unit then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set mt_log = mt_log + " p"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set mt_log = mt_log + " t"
    elseif GetSpellTargetUnit() != null then
        set mt_log = mt_log + " effect@" + I2S(GetPlayerId(GetOwningPlayer(GetSpellTargetUnit())))
    else
        set mt_log = mt_log + " effect"
    endif
endfunction

function MT_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MT_Next takes nothing returns nothing
    local unit foe = null
    local boolean b
    if mt_at >= 0 then
        call Preload("PROBE " + mt_row + mt_log + " at=" + I2S(R2I(GetUnitX(mt_unit) / 100.0 + 100.5) - 100) + "," + I2S(R2I(GetUnitY(mt_unit) / 100.0 + 100.5) - 100))
    endif
    call GroupEnumUnitsInRange(mt_old, -800.0, 0.0, 2600.0, null)
    call ForGroup(mt_old, function MT_Remove)
    set mt_at = mt_at + 1
    if mt_at >= mt_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("mass-teleport-aims.txt")
        return
    endif
    set mt_unit = CreateUnit(Player(0), 'Hpal', -1000.0, 0.0, 0.0)
    call SetHeroLevel(mt_unit, 10, false)
    call UnitAddAbility(mt_unit, 'AHmt')
    call SetUnitState(mt_unit, UNIT_STATE_MANA, GetUnitState(mt_unit, UNIT_STATE_MAX_MANA))
    if mt_owner[mt_at] >= 0 then
        set foe = CreateUnit(Player(mt_owner[mt_at]), 'hfoo', -800.0, 0.0, 180.0)
        call PauseUnit(foe, true)
    endif
    if mt_mate[mt_at] then
        call PauseUnit(CreateUnit(Player(0), 'hfoo', -800.0, 600.0, 180.0), true)
    endif
    set mt_log = ""
    if mt_kind[mt_at] == "point" then
        set b = IssuePointOrder(mt_unit, "massteleport", -800.0, 0.0)
    elseif mt_kind[mt_at] == "self" then
        set b = IssueTargetOrder(mt_unit, "massteleport", mt_unit)
    else
        set b = IssueTargetOrder(mt_unit, "massteleport", foe)
    endif
    set mt_row = I2S(mt_at) + " " + mt_kind[mt_at] + " p" + I2S(mt_owner[mt_at])
    if mt_mate[mt_at] then
        set mt_row = mt_row + " mate"
    endif
    if b then
        set mt_row = mt_row + " T"
    else
        set mt_row = mt_row + " F"
    endif
    set foe = null
endfunction

function MT_Listen takes playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, function MT_Event)
endfunction

function Probe_Start takes nothing returns nothing
    set mt_old = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call MT_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call MT_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call MT_Listen(EVENT_PLAYER_UNIT_SPELL_EFFECT)
    call MT_Add("unit", 0, false)
    call MT_Add("unit", 1, false)
    call MT_Add("unit", PLAYER_NEUTRAL_AGGRESSIVE, false)
    call MT_Add("unit", PLAYER_NEUTRAL_PASSIVE, false)
    call MT_Add("point", -1, false)
    call MT_Add("point", 1, false)
    call MT_Add("point", PLAYER_NEUTRAL_AGGRESSIVE, false)
    call MT_Add("point", PLAYER_NEUTRAL_PASSIVE, false)
    call MT_Add("self", PLAYER_NEUTRAL_AGGRESSIVE, false)
    call MT_Add("unit", 1, true)
    call MT_Add("unit", PLAYER_NEUTRAL_AGGRESSIVE, true)
    call MT_Add("unit", PLAYER_NEUTRAL_PASSIVE, true)
    call MT_Add("point", -1, true)
    call MT_Add("point", PLAYER_NEUTRAL_AGGRESSIVE, true)
    call MT_Add("self", -1, true)
    call TimerStart(CreateTimer(), 4.5, true, function MT_Next)
endfunction
