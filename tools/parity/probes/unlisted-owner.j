//===========================================================================
// PROBE (#3041): how a Footman of Player 0 treats the units of a player slot nobody plays. Lost Temple lists four slots, the
// run plays slot 0 and perhaps one opponent; slot 3 is listed and empty, slots 6 and 11 are not in the map at all. Every
// 4.5 s a fresh Footman at (-1000, 0) meets a Footman or Farm of one owner 400 east of it:
//   smart, patrol, move, attack   the order at it by script      idle   no order, it stands within its sight
//   heal    a Priest's Heal at it, hurt                          (the last rows)
//   amove   an attack-move past it                               foe    the other one is ours to watch: does it strike?
// "ally" rows first make Player 0 and the owner passive towards each other. A row holds the owner's kind (controller and
// slot state), IsUnitEnemy, the answer, the issued events with their order, the order right after it and 4 s later, and
// whether the target was hurt, or ours, by the other.
//
// globals
//     string array uo_how
//     integer array uo_owner
//     integer array uo_type
//     boolean array uo_ally
//     integer uo_n = 0
//     integer uo_at = -1
//     unit uo_unit = null
//     unit uo_foe = null
//     string uo_row = ""
//     string uo_log = ""
//     boolean uo_hit = false
//     boolean uo_struck = false
//     group uo_old = null
//     trigger uo_hurt = null
// endglobals
//===========================================================================
function UO_Add takes integer owner, integer id, string how, boolean ally returns nothing
    set uo_owner[uo_n] = owner
    set uo_type[uo_n] = id
    set uo_how[uo_n] = how
    set uo_ally[uo_n] = ally
    set uo_n = uo_n + 1
endfunction

function UO_Order takes nothing returns nothing
    if GetTriggerUnit() != uo_unit then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set uo_log = uo_log + " p" + I2S(GetIssuedOrderId())
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set uo_log = uo_log + " t" + I2S(GetIssuedOrderId())
    else
        set uo_log = uo_log + " i" + I2S(GetIssuedOrderId())
    endif
endfunction

function UO_Hurt takes nothing returns nothing
    if GetTriggerUnit() == uo_foe and GetEventDamageSource() == uo_unit then
        set uo_hit = true
    elseif GetTriggerUnit() == uo_unit and GetEventDamageSource() == uo_foe then
        set uo_struck = true
    endif
endfunction

function UO_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function UO_Flag takes string name, boolean b returns string
    if b then
        return " " + name + "=1"
    endif
    return " " + name + "=0"
endfunction

function UO_Next takes nothing returns nothing
    local player p
    local boolean b = false
    local string how
    if uo_at >= 0 then
        call Preload("PROBE " + uo_row + " |" + " cur=" + I2S(GetUnitCurrentOrder(uo_unit)) + UO_Flag("hit", uo_hit) + UO_Flag("struck", uo_struck) + UO_Flag("healed", uo_how[uo_at] == "heal" and GetWidgetLife(uo_foe) > 110.0))
        call SetPlayerAlliance(Player(0), Player(uo_owner[uo_at]), ALLIANCE_PASSIVE, uo_owner[uo_at] == PLAYER_NEUTRAL_PASSIVE)
        call SetPlayerAlliance(Player(uo_owner[uo_at]), Player(0), ALLIANCE_PASSIVE, uo_owner[uo_at] == PLAYER_NEUTRAL_PASSIVE)
    endif
    call GroupEnumUnitsInRange(uo_old, -800.0, 0.0, 2600.0, null)
    call ForGroup(uo_old, function UO_Remove)
    set uo_at = uo_at + 1
    if uo_at >= uo_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("unlisted-owner.txt")
        return
    endif
    set p = Player(uo_owner[uo_at])
    set how = uo_how[uo_at]
    if uo_ally[uo_at] then
        call SetPlayerAlliance(Player(0), p, ALLIANCE_PASSIVE, true)
        call SetPlayerAlliance(p, Player(0), ALLIANCE_PASSIVE, true)
    endif
    set uo_hit = false
    set uo_struck = false
    if how == "heal" then
        set uo_unit = CreateUnit(Player(0), 'hmpr', -1000.0, 0.0, 0.0)
    else
        set uo_unit = CreateUnit(Player(0), 'hfoo', -1000.0, 0.0, 0.0)
    endif
    set uo_foe = CreateUnit(p, uo_type[uo_at], -600.0, 0.0, 180.0)
    if how == "heal" then
        call IssueImmediateOrder(uo_unit, "healoff")
        call SetWidgetLife(uo_foe, 100.0)
    endif
    call TriggerRegisterUnitEvent(uo_hurt, uo_unit, EVENT_UNIT_DAMAGED)
    call TriggerRegisterUnitEvent(uo_hurt, uo_foe, EVENT_UNIT_DAMAGED)
    if how == "foe" then
        call PauseUnit(uo_unit, true)
    else
        call PauseUnit(uo_foe, true)
        if how != "idle" and how != "amove" then
            call SetUnitAcquireRange(uo_unit, 0.0)
        endif
    endif
    set uo_log = ""
    if how == "amove" then
        set b = IssuePointOrder(uo_unit, "attack", 200.0, 0.0)
    elseif how != "idle" and how != "foe" then
        set b = IssueTargetOrder(uo_unit, how, uo_foe)
    endif
    set uo_row = I2S(uo_at) + " p" + I2S(uo_owner[uo_at]) + " " + UnitId2String(uo_type[uo_at]) + " " + how
    if uo_ally[uo_at] then
        set uo_row = uo_row + " ally"
    endif
    set uo_row = uo_row + UO_Flag("user", GetPlayerController(p) == MAP_CONTROL_USER) + UO_Flag("comp", GetPlayerController(p) == MAP_CONTROL_COMPUTER) + UO_Flag("empty", GetPlayerSlotState(p) == PLAYER_SLOT_STATE_EMPTY) + UO_Flag("enemy", IsUnitEnemy(uo_foe, Player(0))) + UO_Flag("ok", b) + uo_log + " cur=" + I2S(GetUnitCurrentOrder(uo_unit))
    set p = null
endfunction

function UO_Listen takes playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, function UO_Order)
endfunction

function UO_Owner takes integer owner returns nothing
    call UO_Add(owner, 'hfoo', "smart", false)
    call UO_Add(owner, 'hhou', "smart", false)
    call UO_Add(owner, 'hfoo', "patrol", false)
    call UO_Add(owner, 'hfoo', "idle", false)
    call UO_Add(owner, 'hfoo', "amove", false)
    call UO_Add(owner, 'hfoo', "foe", false)
    call UO_Add(owner, 'hfoo', "smart", true)
    call UO_Add(owner, 'hfoo', "move", true)
endfunction

function Probe_Start takes nothing returns nothing
    set uo_old = CreateGroup()
    set uo_hurt = CreateTrigger()
    call TriggerAddAction(uo_hurt, function UO_Hurt)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call UO_Listen(EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call UO_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call UO_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
    call UO_Owner(1)
    call UO_Owner(3)
    call UO_Owner(6)
    call UO_Owner(11)
    call UO_Add(1, 'hfoo', "heal", true)
    call UO_Add(6, 'hfoo', "heal", true)
    call UO_Add(6, 'hfoo', "heal", false)
    call TimerStart(CreateTimer(), 4.5, true, function UO_Next)
endfunction
