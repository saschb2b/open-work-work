// The order events of a unit that is stunned (#3368). One Footman (a Gryphon Rider for the shackles) of Player 0 per
// scene, on a move 1500 east (move), standing (idle), under a trigger's patrol (patrol), at a Farm it attacks (attack) or
// holding its position (hold), stunned 1 s in by one caster of Player 1 and in the last two scenes by a Sorceress's Hurl
// Boulder 1 s later too.
// Each row: the events with hundredths of a second since the caster's order. o p t the Footman's orders with the id (point:
// the offset from where it stands; target: self, caster, farm or other) and the order it reads then, E the caster's
// spell effect, D damage to the Footman. Then the changes of the order it reads, by tenths of a second.
// Run: tools/oww.py parity stun-events --ensure --timeout 600 --stock MAP (a flat map)
//
// globals
//     integer stu_scene = -1
//     integer stu_step = 0
//     timer stu_t = null
//     timer stu_clock = null
//     unit stu_h = null
//     unit stu_c = null
//     unit stu_farm = null
//     string stu_name = ""
//     string stu_log = ""
//     string stu_more = ""
//     integer stu_spell = 0
//     integer stu_busy = 0
//     integer stu_till = 60
//     integer stu_was = 0
//     boolean stu_on = false
//     real stu_x = 0.0
//     real stu_y = 0.0
//     trigger stu_hurt = null
//     unit stu_two = null
// endglobals

function STU_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function STU_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function STU_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("stun-events.txt")
endfunction

function STU_Clock takes nothing returns string
    return "~" + I2S(R2I(TimerGetElapsed(stu_clock) * 100.0 + 0.5))
endfunction

function STU_Id takes integer id returns string
    if OrderId2String(id) != null and OrderId2String(id) != "" then
        return OrderId2String(id)
    endif
    return I2S(id)
endfunction

function STU_Who takes nothing returns string
    if GetOrderTarget() == null then
        return "nobody"
    elseif GetOrderTargetUnit() == stu_h then
        return "self"
    elseif GetOrderTargetUnit() == stu_c then
        return "caster"
    elseif GetOrderTargetUnit() == stu_farm then
        return "farm"
    endif
    return "other"
endfunction

function STU_Note takes string s returns nothing
    if stu_on and GetTriggerUnit() == stu_h then
        set stu_log = stu_log + " " + s + "=" + STU_Id(GetUnitCurrentOrder(stu_h)) + STU_Clock()
    endif
endfunction

function STU_EvN takes nothing returns boolean
    call STU_Note("o:" + STU_Id(GetIssuedOrderId()))
    return false
endfunction

function STU_EvP takes nothing returns boolean
    call STU_Note("p:" + STU_Id(GetIssuedOrderId()) + ":" + I2S(R2I(GetOrderPointX() - GetUnitX(stu_h))) + "," + I2S(R2I(GetOrderPointY() - GetUnitY(stu_h))))
    return false
endfunction

function STU_EvT takes nothing returns boolean
    call STU_Note("t:" + STU_Id(GetIssuedOrderId()) + ":" + STU_Who())
    return false
endfunction

function STU_EvE takes nothing returns boolean
    if stu_on and GetTriggerUnit() == stu_c then
        set stu_log = stu_log + " E" + STU_Clock()
    endif
    return false
endfunction

function STU_EvD takes nothing returns boolean
    call STU_Note("D" + I2S(R2I(GetEventDamage())))
    return false
endfunction

function STU_Listen takes playerunitevent e, code c, integer p returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(p), e, null)
    call TriggerAddCondition(t, Condition(c))
endfunction

function STU_Gone takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function STU_Sweep takes nothing returns nothing
    local group g = CreateGroup()
    local rect r = Rect(-3000.0, -3000.0, 3000.0, 3000.0)
    call GroupEnumUnitsInRect(g, r, null)
    call ForGroup(g, function STU_Gone)
    call RemoveRect(r)
    call DestroyGroup(g)
endfunction

function STU_Caster takes integer id, integer abil, real dx, real dy returns nothing
    set stu_c = CreateUnit(Player(1), id, stu_x + dx, stu_y + dy, 180.0)
    call SetUnitAcquireRange(stu_c, 0.0)
    if IsUnitType(stu_c, UNIT_TYPE_HERO) then
        call SetHeroLevel(stu_c, 6, false)
        call SelectHeroSkill(stu_c, abil)
    else
        call UnitAddAbility(stu_c, abil)
    endif
    call SetUnitState(stu_c, UNIT_STATE_MANA, 400.0)
endfunction

function STU_Name takes string spell, string busy returns nothing
    set stu_name = spell + " " + busy
endfunction

function STU_Stage takes integer spell, integer busy returns nothing
    local integer id = 'hfoo'
    local string what = "idle"
    set stu_spell = spell
    set stu_busy = busy
    set stu_till = 70
    if spell == 3 then
        set id = 'hgry'
    endif
    set stu_farm = null
    set stu_h = CreateUnit(Player(0), id, stu_x, stu_y, 0.0)
    call SetUnitAcquireRange(stu_h, 0.0)
    set stu_hurt = CreateTrigger()
    call TriggerRegisterUnitEvent(stu_hurt, stu_h, EVENT_UNIT_DAMAGED)
    call TriggerAddCondition(stu_hurt, Condition(function STU_EvD))
    if busy == 1 then
        set what = "move"
        call IssuePointOrder(stu_h, "move", stu_x + 1500.0, stu_y)
    elseif busy == 2 then
        set what = "patrol"
        call IssuePointOrder(stu_h, "patrol", stu_x + 1500.0, stu_y)
    elseif busy == 3 then
        set what = "attack"
        set stu_farm = CreateUnit(Player(1), 'hhou', stu_x + 192.0, stu_y, 270.0)
        call IssueTargetOrder(stu_h, "attack", stu_farm)
    elseif busy == 4 then
        set what = "hold"
        call IssueImmediateOrder(stu_h, "holdposition")
    endif
    if spell == 0 then
        call STU_Name("bolt", what)
        call STU_Caster('Hmkg', 'AHtb', 500.0, 400.0)
    elseif spell == 1 then
        call STU_Name("cyclone", what)
        call STU_Caster('hsor', 'ACcy', 400.0, 400.0)
    elseif spell == 2 then
        call STU_Name("sleep", what)
        call STU_Caster('Udre', 'AUsl', 400.0, 400.0)
    elseif spell == 3 then
        call STU_Name("shackles", what)
        call STU_Caster('hsor', 'Amls', 400.0, 300.0)
    elseif spell == 4 then
        call STU_Name("stomp", what)
        call STU_Caster('Otch', 'AOws', 270.0, 100.0)
    elseif spell == 5 then
        call STU_Name("impale", what)
        call STU_Caster('Ucrl', 'AUim', 500.0, 400.0)
    elseif spell == 6 then
        call STU_Name("boulder", what)
        call STU_Caster('hsor', 'ACtb', 500.0, 400.0)
    elseif spell == 7 then
        call STU_Name("inferno", what)
        call STU_Caster('Udre', 'AUin', 500.0, 400.0)
    elseif spell == 8 then
        call STU_Name("rockets", what)
        call STU_Caster('Ntin', 'ANcs', 500.0, 400.0)
    elseif spell == 9 then
        call STU_Name("pause", what)
        call STU_Caster('hsor', 'ACtb', 500.0, 400.0)
    endif
endfunction

function STU_Cast takes nothing returns nothing
    call TimerStart(stu_clock, 100.0, false, null)
    set stu_log = stu_log + " |"
    if stu_spell == 0 then
        call IssueTargetOrder(stu_c, "thunderbolt", stu_h)
    elseif stu_spell == 1 then
        call IssueTargetOrder(stu_c, "cyclone", stu_h)
    elseif stu_spell == 2 then
        call IssueTargetOrder(stu_c, "sleep", stu_h)
    elseif stu_spell == 3 then
        call IssueTargetOrder(stu_c, "magicleash", stu_h)
    elseif stu_spell == 4 then
        call IssueImmediateOrder(stu_c, "stomp")
    elseif stu_spell == 5 then
        call IssueTargetOrder(stu_c, "impale", stu_h)
    elseif stu_spell == 6 then
        call IssueTargetOrder(stu_c, "creepthunderbolt", stu_h)
    elseif stu_spell == 7 then
        call IssuePointOrder(stu_c, "dreadlordinferno", GetUnitX(stu_h) + 40.0, GetUnitY(stu_h) + 40.0)
    elseif stu_spell == 8 then
        call IssuePointOrder(stu_c, "clusterrockets", GetUnitX(stu_h) + 40.0, GetUnitY(stu_h) + 40.0)
    elseif stu_spell == 9 then
        call PauseUnit(stu_h, true)
    endif
endfunction

function STU_Beat takes nothing returns nothing
    local integer now = 0
    set stu_step = stu_step + 1
    if stu_step == 1 then
        call STU_Sweep()
        set stu_scene = stu_scene + 1
        if stu_scene >= 29 then
            call PauseTimer(stu_t)
            call STU_End()
            return
        endif
        set stu_log = ""
        set stu_more = ""
        set stu_x = -1200.0
        set stu_y = 0.0
        set stu_on = true
        call TimerStart(stu_clock, 100.0, false, null)
        if stu_scene < 10 then
            call STU_Stage(stu_scene, 1)
        elseif stu_scene < 20 then
            call STU_Stage(stu_scene - 10, 0)
        elseif stu_scene < 23 then
            call STU_Stage((stu_scene - 20) * 2, 2)
        elseif stu_scene < 26 then
            call STU_Stage((stu_scene - 23) * 2, 3)
        elseif stu_scene == 26 then
            call STU_Stage(0, 4)
        else
            call STU_Stage((stu_scene - 27) * 2, 1)
            set stu_two = CreateUnit(Player(1), 'hsor', stu_x + 400.0, stu_y - 300.0, 180.0)
            call SetUnitAcquireRange(stu_two, 0.0)
            call UnitAddAbility(stu_two, 'ACtb')
            call SetUnitState(stu_two, UNIT_STATE_MANA, 400.0)
            set stu_name = stu_name + " boulder"
        endif
        set stu_was = GetUnitCurrentOrder(stu_h)
        return
    endif
    set now = GetUnitCurrentOrder(stu_h)
    if now != stu_was then
        set stu_was = now
        set stu_more = stu_more + " " + STU_Id(now) + "~" + I2S(stu_step - 10)
    endif
    if stu_step == 10 then
        call STU_Cast()
    endif
    if stu_spell == 9 and stu_step == 40 then
        call PauseUnit(stu_h, false)
    endif
    if stu_step == 20 and stu_two != null then
        set stu_log = stu_log + " |"
        call IssueTargetOrder(stu_two, "creepthunderbolt", stu_h)
        set stu_two = null
    endif
    if stu_step >= stu_till then
        call Preload("PROBE " + I2S(stu_scene) + " " + stu_name + stu_log)
        call Preload("PROBE " + I2S(stu_scene) + " reads" + stu_more + " end life=" + I2S(R2I(GetWidgetLife(stu_h))) + " at=" + I2S(R2I(GetUnitX(stu_h) - stu_x)) + "," + I2S(R2I(GetUnitY(stu_h) - stu_y)))
        set stu_on = false
        call DestroyTrigger(stu_hurt)
        set stu_step = 0
    endif
endfunction

function STU_Run takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call STU_Listen(EVENT_PLAYER_UNIT_ISSUED_ORDER, function STU_EvN, 0)
    call STU_Listen(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function STU_EvP, 0)
    call STU_Listen(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function STU_EvT, 0)
    call STU_Listen(EVENT_PLAYER_UNIT_SPELL_EFFECT, function STU_EvE, 1)
    set stu_clock = CreateTimer()
    set stu_t = CreateTimer()
    call TimerStart(stu_t, 0.1, true, function STU_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function STU_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function STU_Run)
endfunction
