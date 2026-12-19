// #2959: whether damage over time makes the unit hit react. Lost Temple's creeps are removed first. One scene each 8 s in
// the open south-west: a Footman of Player 1 at (-2700, -3000) and its friend 250 north of it; an enemy of Player 0
// 300 east casts or shoots once. 3 s later the enemy is paused 1000 east, out of both units' acquisition range, and the
// Footman and its friend are put back and told to stop. From then on only the buff can make them move.
// "PROBE <scene> then" rows: order and steps east of both 0.5, 2.5 and 4.5 s after the stop, and the damage events since.
// globals
//     unit tr_victim = null
//     unit tr_friend = null
//     unit tr_source = null
//     integer tr_case = 0
//     integer tr_late = 0
//     string tr_name = ""
//     string tr_row = ""
//     string tr_events = ""
//     trigger tr_trigger = null
// endglobals

function TR_Unit takes unit u returns string
    return I2S(GetUnitCurrentOrder(u)) + "," + I2S(10 * R2I((GetUnitX(u) + 2700.0) / 10.0))
endfunction

function TR_Damaged takes nothing returns nothing
    set tr_events = tr_events + " " + R2SW(GetEventDamage(), 1, 1)
endfunction

function TR_Late takes nothing returns nothing
    set tr_late = tr_late + 1
    set tr_row = tr_row + " | " + TR_Unit(tr_victim) + " " + TR_Unit(tr_friend)
    if tr_late < 3 then
        call TimerStart(GetExpiredTimer(), 2.0, false, function TR_Late)
    else
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE " + tr_name + " then" + tr_row + " | events" + tr_events)
    endif
endfunction

function TR_Rest takes unit u, real y returns nothing
    call SetUnitPosition(u, -2700.0, y)
    call IssueImmediateOrder(u, "stop")
endfunction

function TR_Part takes nothing returns nothing
    call PauseUnit(tr_source, true)
    call SetUnitPosition(tr_source, -1700.0, -3000.0)
    call TR_Rest(tr_victim, -3000.0)
    call TR_Rest(tr_friend, -2750.0)
    set tr_events = ""
    set tr_row = ""
    set tr_late = 0
    if tr_name == "a script's hit" then
        call UnitDamageTarget(tr_source, tr_victim, 4.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_POISON, WEAPON_TYPE_WHOKNOWS)
    endif
    call TimerStart(GetExpiredTimer(), 0.5, false, function TR_Late)
endfunction

function TR_Source takes string name, integer id, integer skill returns nothing
    set tr_name = name
    set tr_source = CreateUnit(Player(0), id, -2400.0, -3000.0, 180.0)
    call SetHeroLevel(tr_source, 10, false)
    call SelectHeroSkill(tr_source, skill)
    call SetUnitState(tr_source, UNIT_STATE_MANA, 1000.0)
endfunction

function TR_Case takes integer n returns nothing
    if n == 0 then
        call TR_Source("nothing", 'hfoo', 0)
        call PauseUnit(tr_source, true)
    elseif n == 1 then
        call TR_Source("a script's hit", 'hfoo', 0)
        call PauseUnit(tr_source, true)
    elseif n == 2 then
        call TR_Source("Shadow Strike", 'Ewar', 'AEsh')
        call IssueTargetOrder(tr_source, "shadowstrike", tr_victim)
    elseif n == 3 then
        call TR_Source("Soul Burn", 'Nfir', 'ANso')
        call IssueTargetOrder(tr_source, "soulburn", tr_victim)
    elseif n == 4 then
        call TR_Source("Acid Bomb", 'Nalc', 'ANab')
        call IssueTargetOrder(tr_source, "acidbomb", tr_victim)
    elseif n == 5 then
        call TR_Source("Parasite", 'hsor', 0)
        call UnitAddAbility(tr_source, 'ACpa')
        call IssueTargetOrder(tr_source, "parasite", tr_victim)
    elseif n == 6 then
        call TR_Source("Slow Poison", 'edry', 0)
        call IssueTargetOrder(tr_source, "attack", tr_victim)
    elseif n == 7 then
        call SetPlayerTechResearched(Player(0), 'Rovs', 1)
        call TR_Source("Envenomed Spears", 'owyv', 0)
        call IssueTargetOrder(tr_source, "attack", tr_victim)
    elseif n == 8 then
        call SetPlayerTechResearched(Player(0), 'Rupc', 1)
        call TR_Source("Disease Cloud", 'uabo', 0)
        call IssuePointOrder(tr_source, "move", -2650.0, -3000.0)
    elseif n == 9 then
        call TR_Source("Phoenix Fire", 'hphx', 0)
    elseif n == 10 then
        call TR_Source("Entangling Roots", 'Ekee', 'AEer')
        call IssueTargetOrder(tr_source, "entanglingroots", tr_victim)
    elseif n == 11 then
        call TR_Source("Immolation", 'Edem', 'AEim')
        call IssueImmediateOrder(tr_source, "immolation")
        call IssuePointOrder(tr_source, "move", -2650.0, -3000.0)
    endif
endfunction

function TR_Next takes nothing returns nothing
    call RemoveUnit(tr_victim)
    call RemoveUnit(tr_friend)
    call RemoveUnit(tr_source)
    if tr_case > 11 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("tick-reaction.txt")
        return
    endif
    set tr_victim = CreateUnit(Player(1), 'hfoo', -2700.0, -3000.0, 0.0)
    set tr_friend = CreateUnit(Player(1), 'hfoo', -2700.0, -2750.0, 0.0)
    call TR_Case(tr_case)
    if tr_trigger != null then
        call DestroyTrigger(tr_trigger)
    endif
    set tr_trigger = CreateTrigger()
    call TriggerRegisterUnitEvent(tr_trigger, tr_victim, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(tr_trigger, function TR_Damaged)
    call TimerStart(CreateTimer(), 3.0, false, function TR_Part)
    set tr_case = tr_case + 1
endfunction

function TR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function TR_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 8.0, true, function TR_Next)
endfunction
