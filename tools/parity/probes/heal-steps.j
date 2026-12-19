//===========================================================================
// PROBE (#3129): when Tranquility's life comes and how large each step is, beside the other heals and Roar. Lost Temple
// without its creeps, in the open south-west, one scene each 9 s: a caster of Player 0 is ordered at 0 s beside a Knight
// at 100 life, whose life is read every 0.02 s.
// Rows: scene, the order's answer | E the spell's EFFECT event, B when Broa is on the Knight, else each rise above 0.25 as
// time:amount (the first 14) | life at 2 s and at 8.5 s.
// globals
//     unit hs_caster = null
//     unit hs_target = null
//     integer hs_at = 0
//     integer hs_steps = 0
//     real hs_life = 0.0
//     real hs_two = 0.0
//     boolean hs_roar = false
//     boolean hs_ok = false
//     string hs_name = ""
//     string hs_log = ""
//     timer hs_clock = null
// endglobals
//===========================================================================
function HS_Time takes nothing returns string
    return R2SW(TimerGetElapsed(hs_clock), 1, 2)
endfunction

function HS_Effect takes nothing returns nothing
    if GetTriggerUnit() == hs_caster then
        set hs_log = hs_log + " E" + HS_Time()
    endif
endfunction

function HS_Poll takes nothing returns nothing
    local real now
    if hs_target == null then
        return
    endif
    set now = GetWidgetLife(hs_target)
    if now - hs_life > 0.25 then
        set hs_steps = hs_steps + 1
        if hs_steps < 15 then
            set hs_log = hs_log + " " + HS_Time() + ":" + R2SW(now - hs_life, 1, 1)
        endif
    endif
    set hs_life = now
    if hs_two == 0.0 and TimerGetElapsed(hs_clock) >= 2.0 then
        set hs_two = now
    endif
    if not hs_roar and GetUnitAbilityLevel(hs_target, 'Broa') > 0 then
        set hs_roar = true
        set hs_log = hs_log + " B" + HS_Time()
    endif
endfunction

function HS_Caster takes string name, integer id, integer skill, real gap returns unit
    set hs_name = name
    set hs_caster = CreateUnit(Player(0), id, -2700.0 + gap, -3000.0, 180.0)
    call UnitAddAbility(hs_caster, 'Abun')
    if IsUnitType(hs_caster, UNIT_TYPE_HERO) then
        call SetHeroLevel(hs_caster, 6, false)
        call SelectHeroSkill(hs_caster, skill)
    elseif skill != 0 then
        call UnitAddAbility(hs_caster, skill)
    endif
    call SetUnitState(hs_caster, UNIT_STATE_MANA, 1000.0)
    return hs_caster
endfunction

function HS_Start takes integer n returns boolean
    local integer owner = 0
    if n == 2 then
        set owner = 2
    endif
    set hs_target = CreateUnit(Player(owner), 'hkni', -2700.0, -3000.0, 0.0)
    call PauseUnit(hs_target, n == 3)
    call SetWidgetLife(hs_target, 100.0)
    set hs_life = GetWidgetLife(hs_target)
    if n == 1 then
        set hs_ok = IssueImmediateOrder(HS_Caster("Tranquility", 'Ekee', 'AEtq', 300.0), "tranquility")
    elseif n == 2 then
        set hs_ok = IssueImmediateOrder(HS_Caster("Tranquility for a passive player", 'Ekee', 'AEtq', 300.0), "tranquility")
    elseif n == 3 then
        set hs_ok = IssueImmediateOrder(HS_Caster("Tranquility on a paused unit", 'Ekee', 'AEtq', 300.0), "tranquility")
    elseif n == 4 then
        set hs_ok = IssueTargetOrder(HS_Caster("Rejuvenation", 'hsor', 'ACrj', 300.0), "rejuvination", hs_target)
    elseif n == 5 then
        set hs_ok = IssuePointOrder(HS_Caster("Healing Spray", 'Nalc', 'ANhs', 300.0), "healingspray", -2700.0, -3000.0)
    elseif n == 6 then
        set hs_ok = IssueTargetOrder(HS_Caster("Healing Wave", 'Oshd', 'AOhw', 300.0), "healingwave", hs_target)
    elseif n == 7 then
        set hs_ok = IssueTargetOrder(HS_Caster("Heal", 'hsor', 'Anhe', 200.0), "heal", hs_target)
    elseif n == 8 then
        set hs_ok = IssueImmediateOrder(HS_Caster("Replenish", 'hsor', 'Arpl', 200.0), "replenishlife")
    elseif n == 9 then
        call HS_Caster("Healing Ward", 'ohwd', 0, 200.0)
    elseif n == 10 then
        set hs_ok = IssueImmediateOrder(HS_Caster("Roar of a Sorceress", 'hsor', 'ACro', 200.0), "roar")
    elseif n == 11 then
        set hs_ok = IssueImmediateOrder(HS_Caster("Roar of a bear, no research", 'edcm', 0, 200.0), "roar")
    elseif n == 12 then
        call SetPlayerTechResearched(Player(0), 'Redc', 2)
        call SetPlayerTechResearched(Player(0), 'Reeb', 1)
        set hs_ok = IssueImmediateOrder(HS_Caster("Roar of a bear, researched", 'edcm', 0, 200.0), "roar")
    elseif n == 13 then
        set hs_ok = IssueImmediateOrder(HS_Caster("Roar of a Druid", 'edoc', 0, 200.0), "roar")
    else
        call RemoveUnit(hs_target)
        set hs_target = null
        return false
    endif
    return true
endfunction

function HS_Next takes nothing returns nothing
    if hs_at > 0 then
        if hs_ok then
            set hs_name = hs_name + " ok"
        else
            set hs_name = hs_name + " no"
        endif
        call Preload("PROBE " + hs_name + " |" + hs_log + " | " + R2SW(hs_two, 1, 1) + " " + R2SW(GetWidgetLife(hs_target), 1, 1))
        call RemoveUnit(hs_target)
        call RemoveUnit(hs_caster)
    endif
    set hs_at = hs_at + 1
    set hs_log = ""
    set hs_steps = 0
    set hs_two = 0.0
    set hs_roar = false
    set hs_ok = false
    call TimerStart(hs_clock, 100.0, false, null)
    if not HS_Start(hs_at) then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("heal-steps.txt")
    endif
endfunction

function HS_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, true)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function HS_Remove)
    call DestroyGroup(g)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function HS_Effect)
    set hs_clock = CreateTimer()
    call TimerStart(CreateTimer(), 0.02, true, function HS_Poll)
    call TimerStart(CreateTimer(), 9.0, true, function HS_Next)
endfunction
