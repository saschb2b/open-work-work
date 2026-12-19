//===========================================================================
// PROBE (#3082, #3083): attack orders that no weapon can carry out. Lost Temple without its creeps, in the open south-west,
// one scene each 7 s: a unit of Player 0 at (-3200, -3000), its target of Player 1 east of it, paused unless said otherwise.
// Rows: scene, the order's answer | each second from 0 to 6: the attacker's steps east (in tens), its current order when it
// changed, i, p or t for each order, point order and target order it was issued | hits on the target, hits on the
// bystander, EVENT_UNIT_ATTACKED on the target.
// globals
//     unit am_unit = null
//     unit am_target = null
//     unit am_other = null
//     integer am_at = 0
//     integer am_sec = 0
//     integer am_order = -1
//     integer am_hits = 0
//     integer am_side = 0
//     integer am_swings = 0
//     boolean am_ok = false
//     string am_name = ""
//     string am_row = ""
//     trigger am_hit = null
//     trigger am_swing = null
// endglobals
//===========================================================================
function AM_Hit takes nothing returns nothing
    if GetTriggerUnit() == am_target then
        set am_hits = am_hits + 1
    else
        set am_side = am_side + 1
    endif
endfunction

function AM_Swing takes nothing returns nothing
    if GetTriggerUnit() == am_target then
        set am_swings = am_swings + 1
    endif
endfunction

function AM_Set takes string name, integer attacker, integer target, real gap returns nothing
    set am_name = name
    set am_unit = CreateUnit(Player(0), attacker, -3200.0, -3000.0, 0.0)
    set am_target = CreateUnit(Player(1), target, -3200.0 + gap, -3000.0, 180.0)
    call PauseUnit(am_target, true)
    call SetUnitState(am_target, UNIT_STATE_LIFE, 5000.0)
endfunction

function AM_Beside takes real x, real y returns nothing
    set am_other = CreateUnit(Player(1), 'hfoo', x, y, 180.0)
    call PauseUnit(am_other, true)
endfunction

function AM_Attack takes string order returns nothing
    set am_ok = IssueTargetOrder(am_unit, order, am_target)
endfunction

// The target, without its weapon, walks to 110 in front of the unit and stays there.
function AM_Comes takes nothing returns nothing
    call PauseUnit(am_target, false)
    call UnitAddAbility(am_target, 'Abun')
    call IssuePointOrder(am_target, "move", -3090.0, -3000.0)
endfunction

function AM_Issued takes nothing returns nothing
    if GetTriggerUnit() != am_unit then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set am_row = am_row + " p"
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set am_row = am_row + " t"
    else
        set am_row = am_row + " i"
    endif
endfunction

function AM_Scene takes integer n returns boolean
    if n == 1 then
        call AM_Set("Mortar, too near", 'hmtm', 'hfoo', 110.0)
        call AM_Attack("attack")
    elseif n == 2 then
        call AM_Set("Mortar, too near, the target walks off after 2 s", 'hmtm', 'hfoo', 110.0)
        call AM_Attack("attack")
    elseif n == 3 then
        call AM_Set("Mortar, idle, one too near", 'hmtm', 'hfoo', 110.0)
    elseif n == 4 then
        call AM_Set("Mortar, idle, one too near and one at 600", 'hmtm', 'hfoo', 110.0)
        call AM_Beside(-2600.0, -3000.0)
    elseif n == 5 then
        call AM_Set("Mortar, attack-move past one too near", 'hmtm', 'hfoo', 110.0)
        set am_ok = IssuePointOrder(am_unit, "attack", -2000.0, -3000.0)
    elseif n == 6 then
        call AM_Set("Mortar, holds its position, one too near", 'hmtm', 'hfoo', 110.0)
        set am_ok = IssueImmediateOrder(am_unit, "holdposition")
    elseif n == 7 then
        call AM_Set("Mortar, the target comes to it", 'hmtm', 'hfoo', 600.0)
        call PauseUnit(am_target, false)
        call IssueTargetOrder(am_target, "attack", am_unit)
        call AM_Attack("attack")
    elseif n == 8 then
        call AM_Set("Mortar, idle, the target comes to it", 'hmtm', 'hfoo', 600.0)
        call PauseUnit(am_target, false)
        call IssueTargetOrder(am_target, "attack", am_unit)
    elseif n == 9 then
        call AM_Set("Mortar, smart, too near", 'hmtm', 'hfoo', 110.0)
        call AM_Attack("smart")
    elseif n == 10 then
        call AM_Set("Mortar, attackonce, too near", 'hmtm', 'hfoo', 110.0)
        call AM_Attack("attackonce")
    elseif n == 11 then
        call AM_Set("Demolisher, too near", 'ocat', 'hfoo', 110.0)
        call AM_Attack("attack")
    elseif n == 12 then
        call AM_Set("Meat Wagon, too near", 'umtw', 'hfoo', 110.0)
        call AM_Attack("attack")
    elseif n == 13 then
        call AM_Set("Mortar, a Farm too near", 'hmtm', 'hhou', 200.0)
        call AM_Attack("attack")
    elseif n == 14 then
        call AM_Set("Footman at a Gryphon Rider", 'hfoo', 'hgry', 600.0)
        call AM_Attack("attack")
    elseif n == 15 then
        call AM_Set("Footman at a Gryphon Rider, attackonce", 'hfoo', 'hgry', 600.0)
        call AM_Attack("attackonce")
    elseif n == 16 then
        call AM_Set("Footman at a Gryphon Rider, smart", 'hfoo', 'hgry', 600.0)
        call AM_Attack("smart")
    elseif n == 17 then
        call AM_Set("Footman at a Gryphon Rider beside a Footman", 'hfoo', 'hgry', 900.0)
        call AM_Beside(-2600.0, -2900.0)
        call AM_Attack("attack")
    elseif n == 18 then
        call AM_Set("Footman at a Gryphon Rider that flies off", 'hfoo', 'hgry', 400.0)
        call PauseUnit(am_target, false)
        call UnitAddAbility(am_target, 'Abun')
        call IssuePointOrder(am_target, "move", -2800.0, -1800.0)
        call AM_Attack("attack")
    elseif n == 19 then
        call AM_Set("Siege Engine at a Footman", 'hmtt', 'hfoo', 600.0)
        call AM_Attack("attack")
    elseif n == 20 then
        call AM_Set("Mortar at a Gryphon Rider", 'hmtm', 'hgry', 600.0)
        call AM_Attack("attack")
    elseif n == 21 then
        call AM_Set("Footman at an invulnerable Footman", 'hfoo', 'hfoo', 600.0)
        call SetUnitInvulnerable(am_target, true)
        call AM_Attack("attack")
    elseif n == 22 then
        call AM_Set("Footman at an own Gryphon Rider", 'hfoo', 'hgry', 600.0)
        call SetUnitOwner(am_target, Player(0), true)
        call AM_Attack("attack")
    elseif n == 23 then
        call AM_Set("Footman at a flying Gryphon Rider brought down", 'hfoo', 'hgry', 600.0)
        call AM_Attack("attack")
        call UnitAddAbility(am_target, 'Beng')
    elseif n == 24 then
        call AM_Set("Peasant at a Gryphon Rider", 'hpea', 'hgry', 600.0)
        call AM_Attack("attack")
    elseif n == 25 then
        call AM_Set("Guard Tower at a Footman out of range", 'hgtw', 'hfoo', 1400.0)
        call AM_Attack("attack")
    elseif n == 26 then
        call AM_Set("Footman holding at a Gryphon Rider", 'hfoo', 'hgry', 600.0)
        call IssueImmediateOrder(am_unit, "holdposition")
        call AM_Attack("attack")
    elseif n == 27 then
        call AM_Set("Mortar, an unarmed Footman comes to it", 'hmtm', 'hfoo', 600.0)
        call AM_Comes()
        call AM_Attack("attack")
    elseif n == 28 then
        call AM_Set("Mortar, idle, an unarmed Footman comes to it", 'hmtm', 'hfoo', 600.0)
        call AM_Comes()
    elseif n == 29 then
        call AM_Set("Mortar, attack-move, an unarmed Footman comes to it", 'hmtm', 'hfoo', 600.0)
        call AM_Comes()
        set am_ok = IssuePointOrder(am_unit, "attack", -1200.0, -3000.0)
    elseif n == 30 then
        call AM_Set("Mortar, too near, one at 600", 'hmtm', 'hfoo', 110.0)
        call AM_Beside(-2600.0, -3000.0)
        call AM_Attack("attack")
    elseif n == 31 then
        call AM_Set("Sorceress at a Spell Breaker", 'hsor', 'hspt', 400.0)
        call AM_Attack("attack")
    elseif n == 32 then
        call AM_Set("Mortar, an own Footman too near", 'hmtm', 'hfoo', 110.0)
        call SetUnitOwner(am_target, Player(0), true)
        call AM_Attack("attack")
    elseif n == 33 then
        call AM_Set("Mortar, an unarmed Footman comes to it, one at 900", 'hmtm', 'hfoo', 600.0)
        call AM_Beside(-2300.0, -3000.0)
        call AM_Comes()
        call AM_Attack("attack")
    else
        return false
    endif
    return true
endfunction

function AM_Sample takes nothing returns nothing
    local integer o = GetUnitCurrentOrder(am_unit)
    set am_row = am_row + " " + I2S(R2I((GetUnitX(am_unit) + 3200.0) / 10.0))
    if o != am_order then
        set am_row = am_row + "/" + I2S(o)
        set am_order = o
    endif
endfunction

function AM_Second takes nothing returns nothing
    local boolean more
    if am_at > 0 then
        call AM_Sample()
    endif
    set am_sec = am_sec + 1
    if am_at == 2 and am_sec == 2 then
        call PauseUnit(am_target, false)
        call UnitAddAbility(am_target, 'Abun')
        call IssuePointOrder(am_target, "move", -2500.0, -3000.0)
    endif
    if am_at > 0 and am_sec < 7 then
        return
    endif
    if am_at > 0 then
        if am_ok then
            set am_name = am_name + " ok"
        else
            set am_name = am_name + " no"
        endif
        call Preload("PROBE " + am_name + " |" + am_row + " | " + I2S(am_hits) + " " + I2S(am_side) + " " + I2S(am_swings))
        call RemoveUnit(am_unit)
        call RemoveUnit(am_target)
        call RemoveUnit(am_other)
        call DestroyTrigger(am_hit)
        call DestroyTrigger(am_swing)
    endif
    set am_other = null
    set am_at = am_at + 1
    set am_sec = 0
    set am_order = -1
    set am_hits = 0
    set am_side = 0
    set am_swings = 0
    set am_ok = false
    set am_row = ""
    set more = AM_Scene(am_at)
    if not more then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-misfit.txt")
        return
    endif
    set am_hit = CreateTrigger()
    call TriggerRegisterUnitEvent(am_hit, am_target, EVENT_UNIT_DAMAGED)
    if am_other != null then
        call TriggerRegisterUnitEvent(am_hit, am_other, EVENT_UNIT_DAMAGED)
    endif
    call TriggerAddAction(am_hit, function AM_Hit)
    set am_swing = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(am_swing, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(am_swing, function AM_Swing)
    call AM_Sample()
endfunction

function AM_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function AM_Issued)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function AM_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 1.0, true, function AM_Second)
endfunction
