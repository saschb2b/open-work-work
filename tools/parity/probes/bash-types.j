// Combat math: what Bash's bonus damage meets in 1.29.2 (#1711). Level-5 Mountain Kings with Bash 3 (40 %, +25)
// attack their own paused target (100000 life) for 45 s, four per group:
//   f0   Footman, armor 0 (Heavy)          f10  Footman, armor 10 (Heavy)
//   rif  Rifleman, armor 0 (Medium)        pal  Paladin, armor 0 (Hero)
//   dry  Dryad, armor 0 (Unarmored, spell immune)
// A bash is the first of two damage events at the same time; what it reads shows whether armor, the attack type's
// DamageBonus cell or spell immunity apply to it. Lines:
//   a <t> <group> <i>                  a swing starts
//   h <t> <group> <i> <damage>         a damage event on the group's target
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/bash-types.j
// globals
//     unit array bty_att
//     string array bty_grp
//     integer array bty_num
//     integer bty_n = 0
//     timer bty_clock = null
//     trigger bty_hit = null
// endglobals

function BTY_Idx takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= bty_n
        if bty_att[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function BTY_OnHit takes nothing returns nothing
    local integer i = BTY_Idx(GetEventDamageSource())
    local unit t = GetTriggerUnit()
    if i >= 0 then
        call Preload("PROBE h " + R2S(TimerGetElapsed(bty_clock)) + " " + bty_grp[i] + " " + I2S(bty_num[i]) + " " + R2SW(GetEventDamage(), 1, 3))
    endif
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_MAX_LIFE))
    set t = null
endfunction

function BTY_OnSwing takes nothing returns nothing
    local integer i = BTY_Idx(GetAttacker())
    if i >= 0 then
        call Preload("PROBE a " + R2S(TimerGetElapsed(bty_clock)) + " " + bty_grp[i] + " " + I2S(bty_num[i]))
    endif
endfunction

function BTY_Pair takes integer tid, string grp, integer row, integer k, real armor returns nothing
    local real x = -4300.0 + 420.0 * (row * 4 + k)
    local unit a = CreateUnit(Player(0), 'Hmkg', x, -2500.0, 270.0)
    local unit t = CreateUnit(Player(1), tid, x, -2620.0, 90.0)
    call BlzSetUnitMaxHP(t, 100000)
    call SetUnitState(t, UNIT_STATE_LIFE, 100000.0)
    call BlzSetUnitArmor(t, armor)
    call TriggerRegisterUnitEvent(bty_hit, t, EVENT_UNIT_DAMAGED)
    call PauseUnit(t, true)
    call SetHeroLevel(a, 5, false)
    call SelectHeroSkill(a, 'AHbh')
    call SelectHeroSkill(a, 'AHbh')
    call SelectHeroSkill(a, 'AHbh')
    set bty_att[bty_n] = a
    set bty_grp[bty_n] = grp
    set bty_num[bty_n] = k
    set bty_n = bty_n + 1
    call IssueTargetOrder(a, "attack", t)
    set a = null
    set t = null
endfunction

function BTY_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("bash-types.txt")
endfunction

function BTY_Go takes nothing returns nothing
    local integer k = 0
    local trigger tr = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function BTY_OnSwing)
    set bty_hit = CreateTrigger()
    call TriggerAddAction(bty_hit, function BTY_OnHit)
    set bty_clock = CreateTimer()
    call TimerStart(bty_clock, 1000.0, false, null)
    loop
        exitwhen k >= 4
        call BTY_Pair('hfoo', "f0", 0, k, 0.0)
        call BTY_Pair('hfoo', "f10", 1, k, 10.0)
        call BTY_Pair('hrif', "rif", 2, k, 0.0)
        call BTY_Pair('Hpal', "pal", 3, k, 0.0)
        call BTY_Pair('edry', "dry", 4, k, 0.0)
        set k = k + 1
    endloop
    call TimerStart(CreateTimer(), 45.0, false, function BTY_End)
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
    call TimerStart(CreateTimer(), 1.0, false, function BTY_Go)
endfunction
