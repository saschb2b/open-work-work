//===========================================================================
// PROBE (#3083): a Mortar Team (minimum range 250) whose target walks into its dead zone. Lost Temple without its
// creeps, in the open south-west, one scene each 13 s: the Mortar Team of Player 0 starts at (-3200, -3000), a Footman of
// Player 1 without its weapon 600 east of it walks to a point beside it at once, and off again after 7 s.
// Rows: scene | a swing at it (A), a hit on it (H), one at or on the other enemy (a, h), each with its time and the
// distance between the two units, and i, p or t with its time for each order the Mortar Team was issued | its steps east in
// tens and its order each second.
// globals
//     unit dz_unit = null
//     unit dz_target = null
//     unit dz_other = null
//     integer dz_at = 0
//     integer dz_sec = 0
//     integer dz_order = -1
//     string dz_name = ""
//     string dz_log = ""
//     string dz_row = ""
//     timer dz_clock = null
// endglobals
//===========================================================================
function DZ_Note takes string mark, unit u returns nothing
    local real dx = GetUnitX(u) - GetUnitX(dz_unit)
    local real dy = GetUnitY(u) - GetUnitY(dz_unit)
    set dz_log = dz_log + " " + mark + R2SW(TimerGetElapsed(dz_clock), 1, 2) + "/" + I2S(R2I(SquareRoot(dx * dx + dy * dy)))
endfunction

function DZ_Hit takes nothing returns nothing
    if GetEventDamage() <= 0.0 then
        return
    elseif GetTriggerUnit() == dz_target then
        call DZ_Note("H", dz_target)
    elseif GetTriggerUnit() == dz_other then
        call DZ_Note("h", dz_other)
    endif
endfunction

function DZ_Swing takes nothing returns nothing
    if GetTriggerUnit() == dz_target then
        call DZ_Note("A", dz_target)
    elseif GetTriggerUnit() == dz_other then
        call DZ_Note("a", dz_other)
    endif
endfunction

function DZ_Issued takes nothing returns nothing
    if GetTriggerUnit() != dz_unit then
        return
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set dz_log = dz_log + " p" + R2SW(TimerGetElapsed(dz_clock), 1, 2)
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set dz_log = dz_log + " t" + R2SW(TimerGetElapsed(dz_clock), 1, 2)
    else
        set dz_log = dz_log + " i" + R2SW(TimerGetElapsed(dz_clock), 1, 2)
    endif
endfunction

function DZ_Watch takes unit u returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function DZ_Hit)
    set t = null
endfunction

function DZ_Set takes string name, real dx, real dy returns nothing
    set dz_name = name
    set dz_unit = CreateUnit(Player(0), 'hmtm', -3200.0, -3000.0, 0.0)
    set dz_target = CreateUnit(Player(1), 'hfoo', -2600.0, -3000.0, 180.0)
    call UnitAddAbility(dz_target, 'Abun')
    call SetUnitState(dz_target, UNIT_STATE_LIFE, 5000.0)
    call SetWidgetLife(dz_target, 420.0)
    call DZ_Watch(dz_target)
    call IssuePointOrder(dz_target, "move", -3200.0 + dx, -3000.0 + dy)
endfunction

function DZ_Other takes real dx returns nothing
    set dz_other = CreateUnit(Player(1), 'hfoo', -3200.0 + dx, -3000.0, 180.0)
    call PauseUnit(dz_other, true)
    call DZ_Watch(dz_other)
endfunction

function DZ_Scene takes integer n returns boolean
    if n == 1 then
        call DZ_Set("attack-move, comes into its way", 110.0, 0.0)
        call IssuePointOrder(dz_unit, "attack", -1200.0, -3000.0)
    elseif n == 2 then
        call DZ_Set("attack-move, comes beside its way", 110.0, 160.0)
        call IssuePointOrder(dz_unit, "attack", -1200.0, -3000.0)
    elseif n == 3 then
        call DZ_Set("attack-move, comes beside its way, one at 1400", 110.0, 160.0)
        call DZ_Other(1400.0)
        call IssuePointOrder(dz_unit, "attack", -1200.0, -3000.0)
    elseif n == 4 then
        call DZ_Set("patrol, comes beside its way", 110.0, 160.0)
        call IssuePointOrder(dz_unit, "patrol", -1200.0, -3000.0)
    elseif n == 5 then
        call DZ_Set("attack on it", 110.0, 0.0)
        call IssueTargetOrder(dz_unit, "attack", dz_target)
    elseif n == 6 then
        call DZ_Set("idle", 110.0, 0.0)
    elseif n == 7 then
        call DZ_Set("idle, one at 900", 110.0, 0.0)
        call DZ_Other(900.0)
    elseif n == 8 then
        call DZ_Set("holds its position, one at 900", 110.0, 0.0)
        call DZ_Other(900.0)
        call IssueImmediateOrder(dz_unit, "holdposition")
    else
        return false
    endif
    return true
endfunction

function DZ_Sample takes nothing returns nothing
    local integer o = GetUnitCurrentOrder(dz_unit)
    set dz_row = dz_row + " " + I2S(R2I((GetUnitX(dz_unit) + 3200.0) / 10.0))
    if o != dz_order then
        set dz_row = dz_row + "/" + I2S(o)
        set dz_order = o
    endif
endfunction

function DZ_Second takes nothing returns nothing
    if dz_at > 0 then
        call DZ_Sample()
    endif
    set dz_sec = dz_sec + 1
    if dz_at > 0 and dz_sec == 7 then
        call IssuePointOrder(dz_target, "move", -2500.0, -2700.0)
    endif
    if dz_at > 0 and dz_sec < 13 then
        return
    endif
    if dz_at > 0 then
        call Preload("PROBE " + dz_name + " |" + dz_log + " |" + dz_row)
        call RemoveUnit(dz_unit)
        call RemoveUnit(dz_target)
        call RemoveUnit(dz_other)
    endif
    set dz_other = null
    set dz_at = dz_at + 1
    set dz_sec = 0
    set dz_order = -1
    set dz_log = ""
    set dz_row = ""
    call TimerStart(dz_clock, 100.0, false, null)
    if not DZ_Scene(dz_at) then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("dead-zone.txt")
        return
    endif
    call DZ_Sample()
endfunction

function DZ_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function DZ_Issued)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function DZ_Swing)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function DZ_Remove)
    call DestroyGroup(g)
    set dz_clock = CreateTimer()
    call TimerStart(CreateTimer(), 1.0, true, function DZ_Second)
endfunction
