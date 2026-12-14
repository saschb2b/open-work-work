// Combat math: proc rates over many swings in 1.29.2. Ten level-5 Mountain Kings with Bash 3 (40 %, +25), ten
// level-5 Blademasters with Critical Strike 3 (15 %, x4), each attacking its own paused enemy Footman (100000 life,
// armor 0); ten Footmen attacking ten level-5 Demon Hunters with Evasion 3 (30 %), five paused, five not (on hold
// position). 45 s. Lines:
//   a <t> <group> <i>                  a swing starts
//   h <t> <group> <i> <damage>         a damage event, source in the group (Demon Hunters: the Footman's hit on it)
// group: mk, bm, ev (paused Demon Hunter), evf (unpaused). Count bashes as 25-damage events or hits above 48,
// crits as hits above 100, evasions as swings without a hit.
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/combat-procs.j
// globals
//     unit array cpr_att
//     string array cpr_grp
//     integer array cpr_num
//     integer cpr_n = 0
//     timer cpr_clock = null
//     trigger cpr_hit = null
// endglobals

function CPR_Idx takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= cpr_n
        if cpr_att[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function CPR_OnHit takes nothing returns nothing
    local integer i = CPR_Idx(GetEventDamageSource())
    local unit t = GetTriggerUnit()
    if i >= 0 then
        call Preload("PROBE h " + R2S(TimerGetElapsed(cpr_clock)) + " " + cpr_grp[i] + " " + I2S(cpr_num[i]) + " " + R2S(GetEventDamage()))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function CPR_OnSwing takes nothing returns nothing
    local integer i = CPR_Idx(GetAttacker())
    if i >= 0 then
        call Preload("PROBE a " + R2S(TimerGetElapsed(cpr_clock)) + " " + cpr_grp[i] + " " + I2S(cpr_num[i]))
    endif
endfunction

function CPR_Hero takes unit u, integer skill returns nothing
    call SetHeroLevel(u, 5, false)
    call SelectHeroSkill(u, skill)
    call SelectHeroSkill(u, skill)
    call SelectHeroSkill(u, skill)
endfunction

function CPR_Pair takes integer aid, integer tid, string grp, integer k, real y, integer skill, boolean paused returns nothing
    local real x = -4300.0 + 420.0 * k
    local unit a = CreateUnit(Player(0), aid, x, y, 270.0)
    local unit t = CreateUnit(Player(1), tid, x, y - 120.0, 90.0)
    call BlzSetUnitMaxHP(t, 100000)
    call SetUnitState(t, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(t, 0.0)
    call TriggerRegisterUnitEvent(cpr_hit, t, EVENT_UNIT_DAMAGED)
    if tid == 'Edem' then
        call CPR_Hero(t, 'AEev')
        call BlzSetUnitMaxHP(a, 100000)
        call SetUnitState(a, UNIT_STATE_LIFE, 100000.0)
        call TriggerRegisterUnitEvent(cpr_hit, a, EVENT_UNIT_DAMAGED)
        if paused then
            call PauseUnit(t, true)
        else
            call IssueImmediateOrder(t, "holdposition")
        endif
    else
        call PauseUnit(t, true)
    endif
    if skill != 0 then
        call CPR_Hero(a, skill)
    endif
    set cpr_att[cpr_n] = a
    set cpr_grp[cpr_n] = grp
    set cpr_num[cpr_n] = k
    set cpr_n = cpr_n + 1
    call IssueTargetOrder(a, "attack", t)
    set a = null
    set t = null
endfunction

function CPR_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("combat-procs.txt")
endfunction

function CPR_Go takes nothing returns nothing
    local integer k = 0
    local trigger tr = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(tr, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function CPR_OnSwing)
    set cpr_hit = CreateTrigger()
    call TriggerAddAction(cpr_hit, function CPR_OnHit)
    set cpr_clock = CreateTimer()
    call TimerStart(cpr_clock, 1000.0, false, null)
    loop
        exitwhen k >= 10
        call CPR_Pair('Hmkg', 'hfoo', "mk", k, -2500.0, 'AHbh', true)
        call CPR_Pair('Obla', 'hfoo', "bm", k, -2900.0, 'AOcr', true)
        if k < 5 then
            call CPR_Pair('hfoo', 'Edem', "ev", k, -3300.0, 0, true)
        else
            call CPR_Pair('hfoo', 'Edem', "evf", k, -3300.0, 0, false)
        endif
        set k = k + 1
    endloop
    call TimerStart(CreateTimer(), 45.0, false, function CPR_End)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function CPR_Go)
endfunction
