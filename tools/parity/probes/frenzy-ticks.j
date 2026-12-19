//===========================================================================
// PROBE (#3115): when and how Unholy Frenzy hurts its carrier, and who is named for it.
// Needs open flat ground of 7000 by 5000 around the middle: run it on an empty map (docs/retail-measurement.md, "A probe
// map") with --stock. Twelve cells at once; an enemy Sorceress with ACuf casts at 0 s.
// Rows: scene, seconds from the cast to the buff | each damage event as seconds after the buff = amount and source
// (c the caster, t the target itself, 0 nobody, ? other), at most ten | number of events, last one's time, when the buff
// ended | life lost | the killer and the time of death, if it died.
// globals
//     unit array ft_target
//     unit array ft_caster
//     string array ft_name
//     string array ft_log
//     string array ft_dead
//     integer array ft_count
//     real array ft_on
//     real array ft_off
//     real array ft_lasthit
//     real array ft_life
//     string ft_shell = ""
//     timer ft_clock = null
// endglobals
//===========================================================================
function FT_Now takes nothing returns real
    return TimerGetElapsed(ft_clock)
endfunction

function FT_Cell takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i > 11 or u == ft_target[i]
        set i = i + 1
    endloop
    return i
endfunction

function FT_Who takes unit s, integer i returns string
    if s == null then
        return "0"
    elseif s == ft_caster[i] then
        return "c"
    elseif s == ft_target[i] then
        return "t"
    endif
    return "?"
endfunction

function FT_Hit takes nothing returns nothing
    local integer i = FT_Cell(GetTriggerUnit())
    if ft_on[i] == 0.0 then
        return
    endif
    set ft_count[i] = ft_count[i] + 1
    set ft_lasthit[i] = FT_Now() - ft_on[i]
    if ft_count[i] <= 10 then
        set ft_log[i] = ft_log[i] + " " + R2SW(ft_lasthit[i], 1, 2) + "=" + R2SW(GetEventDamage(), 1, 2) + FT_Who(GetEventDamageSource(), i)
    endif
endfunction

function FT_Death takes nothing returns nothing
    local integer i = FT_Cell(GetTriggerUnit())
    set ft_dead[i] = " | killer " + FT_Who(GetKillingUnit(), i) + " at " + R2SW(FT_Now() - ft_on[i], 1, 2)
endfunction

function FT_Poll takes nothing returns nothing
    local integer i = 0
    if ft_shell == "" and GetUnitAbilityLevel(ft_target[4], 'Bam2') > 0 then
        set ft_shell = ", shell on at " + R2SW(FT_Now() - ft_on[4], 1, 2)
    endif
    loop
        exitwhen i > 11
        if ft_on[i] == 0.0 and GetUnitAbilityLevel(ft_target[i], 'BUhf') > 0 then
            set ft_on[i] = FT_Now()
            set ft_life[i] = GetWidgetLife(ft_target[i])
        elseif ft_on[i] > 0.0 and ft_off[i] == 0.0 and GetUnitAbilityLevel(ft_target[i], 'BUhf') == 0 then
            set ft_off[i] = FT_Now()
        endif
        set i = i + 1
    endloop
endfunction

function FT_Scene takes integer i, string name, integer id, integer owner returns nothing
    local trigger t = CreateTrigger()
    local real x = -3000.0 + 2000.0 * I2R(ModuloInteger(i, 4))
    local real y = -2000.0 + 2000.0 * I2R(i / 4)
    set ft_name[i] = name
    set ft_log[i] = ""
    set ft_dead[i] = ""
    set ft_target[i] = CreateUnit(Player(owner), id, x, y, 270.0)
    call UnitAddAbility(ft_target[i], 'Abun')
    call SetUnitAcquireRange(ft_target[i], 0.0)
    call IssueImmediateOrder(ft_target[i], "holdposition")
    call TriggerRegisterUnitEvent(t, ft_target[i], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function FT_Hit)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, ft_target[i], EVENT_UNIT_DEATH)
    call TriggerAddAction(t, function FT_Death)
    set ft_caster[i] = CreateUnit(Player(0), 'hsor', x + 300.0, y, 180.0)
    call UnitAddAbility(ft_caster[i], 'Abun')
    call UnitAddAbility(ft_caster[i], 'ACuf')
    call SetUnitState(ft_caster[i], UNIT_STATE_MANA, 1000.0)
    set t = null
endfunction

function FT_Cast takes integer i returns nothing
    if not IssueTargetOrder(ft_caster[i], "unholyfrenzy", ft_target[i]) then
        set ft_name[i] = ft_name[i] + " (refused at " + R2SW(FT_Now(), 1, 1) + ")"
    endif
endfunction

// A Priest-like helper of the target's side or the caster's.
function FT_Help takes integer i, integer owner, integer skill, string order returns nothing
    local unit u = CreateUnit(Player(owner), 'hsor', GetUnitX(ft_target[i]), GetUnitY(ft_target[i]) - 300.0, 90.0)
    call UnitAddAbility(u, 'Abun')
    call UnitAddAbility(u, skill)
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    call IssueTargetOrder(u, order, ft_target[i])
    set u = null
endfunction

function FT_Third takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call FT_Help(4, 1, 'Aam2', "antimagicshell")
    call FT_Help(9, 0, 'ACuf', "unholyfrenzy")
    call UnitAddAbility(ft_target[5], 'ACmi')
    call RemoveUnit(ft_caster[7])
    call KillUnit(ft_caster[8])
    call SetUnitInvulnerable(ft_target[10], true)
endfunction

function FT_End takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    loop
        exitwhen i > 11
        if i == 4 then
            set ft_name[i] = ft_name[i] + ft_shell
        endif
        call Preload("PROBE " + ft_name[i] + ", on at " + R2SW(ft_on[i], 1, 2) + " |" + ft_log[i])
        call Preload("PROBE ... " + I2S(ft_count[i]) + " events, last " + R2SW(ft_lasthit[i], 1, 2) + ", buff off at " + R2SW(ft_off[i] - ft_on[i], 1, 2) + " | lost " + R2SW(ft_life[i] - GetWidgetLife(ft_target[i]), 1, 1) + ft_dead[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("frenzy-ticks.txt")
endfunction

function FT_Begin takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    call TimerStart(ft_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.01, true, function FT_Poll)
    loop
        exitwhen i > 11
        call FT_Cast(i)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 3.3, false, function FT_Third)
    call TimerStart(CreateTimer(), 68.0, false, function FT_End)
endfunction

function Probe_Start takes nothing returns nothing
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set ft_clock = CreateTimer()
    call PreloadGenClear()
    call PreloadGenStart()
    call FT_Scene(0, "Knight", 'hkni', 1)
    call FT_Scene(1, "Paladin", 'Hpal', 1)
    call FT_Scene(2, "Knight with Elune's Grace", 'hkni', 1)
    call UnitAddAbility(ft_target[2], 'Aegr')
    call FT_Scene(3, "Knight with 10 life", 'hkni', 1)
    call SetWidgetLife(ft_target[3], 10.0)
    call FT_Scene(4, "Anti-magic Shell at 3.3 s", 'hkni', 1)
    call FT_Scene(5, "spell-immune at 3.3 s", 'hkni', 1)
    call FT_Scene(6, "asleep", 'hkni', 1)
    call FT_Help(6, 0, 'ACsl', "sleep")
    call FT_Scene(7, "caster removed at 3.3 s", 'hkni', 1)
    call FT_Scene(8, "caster killed at 3.3 s", 'hkni', 1)
    call FT_Scene(9, "another caster's at 3.3 s", 'hkni', 1)
    call FT_Scene(10, "invulnerable at 3.3 s", 'hkni', 1)
    call FT_Scene(11, "own Knight", 'hkni', 0)
    call TimerStart(CreateTimer(), 2.0, false, function FT_Begin)
endfunction
