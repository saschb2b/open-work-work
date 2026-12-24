// PROBE (#3180): how long the buff of a single Heal stays, whose row gives it no time.
// Each Priest heals an own Footman once and then has no mana left. Rows: the case, then for each target the life it gained, from when to when
// the buff was on it in seconds since the cast's EFFECT (looked at every 0.02 s; "-" for none), how often it came anew, and
// whether UnitHasBuffsEx counts it: p positive, m magic, d what a dispel takes.
// Run: tools/oww.py parity heal-once --ensure --timeout 200 --stock <flat map>
//
// globals
//     timer hlo_clock = null
//     unit array hlo_u
//     unit array hlo_t
//     string array hlo_name
//     string array hlo_flags
//     integer array hlo_buff
//     integer array hlo_times
//     boolean array hlo_has
//     real array hlo_from
//     real array hlo_to
//     real array hlo_effect
//     integer hlo_n = 0
// endglobals

function HLO_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function HLO_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function HLO_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("heal-once.txt")
endfunction

function HLO_Effect takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 and hlo_effect[i] < 0.0 then
        set hlo_effect[i] = TimerGetElapsed(hlo_clock)
    endif
endfunction

function HLO_Look takes nothing returns nothing
    local integer i = 1
    local boolean b
    loop
        exitwhen i > hlo_n
        set b = GetUnitAbilityLevel(hlo_t[i], hlo_buff[i]) > 0
        if hlo_effect[i] >= 0.0 then
            call SetUnitState(hlo_u[i], UNIT_STATE_MANA, 0.0)
        endif
        if b then
            if not hlo_has[i] then
                set hlo_times[i] = hlo_times[i] + 1
                if hlo_from[i] < 0.0 then
                    set hlo_from[i] = TimerGetElapsed(hlo_clock)
                    if UnitHasBuffsEx(hlo_t[i], true, false, false, false, false, false, false) then
                        set hlo_flags[i] = hlo_flags[i] + "p"
                    endif
                    if UnitHasBuffsEx(hlo_t[i], true, true, true, false, false, false, false) then
                        set hlo_flags[i] = hlo_flags[i] + "m"
                    endif
                    if UnitHasBuffsEx(hlo_t[i], true, true, false, false, false, false, true) then
                        set hlo_flags[i] = hlo_flags[i] + "d"
                    endif
                endif
            endif
            set hlo_to[i] = TimerGetElapsed(hlo_clock)
        endif
        set hlo_has[i] = b
        set i = i + 1
    endloop
endfunction

function HLO_Pair takes string name, integer caster, integer abil, integer buff returns nothing
    local real x
    local real y
    set hlo_n = hlo_n + 1
    set x = GetStartLocationX(0) - 1500.0 + 900.0 * ModuloInteger(hlo_n, 4)
    set y = GetStartLocationY(0) - 200.0 - 700.0 * (hlo_n / 4)
    set hlo_u[hlo_n] = CreateUnit(Player(0), caster, x, y, 0.0)
    call UnitRemoveAbility(hlo_u[hlo_n], 'Aatk')
    if IsUnitType(hlo_u[hlo_n], UNIT_TYPE_HERO) then
        call SetHeroLevel(hlo_u[hlo_n], 6, false)
        call SelectHeroSkill(hlo_u[hlo_n], abil)
    else
        call UnitAddAbility(hlo_u[hlo_n], abil)
        call BlzSetUnitMaxMana(hlo_u[hlo_n], 1000)
    endif
    call SetUnitState(hlo_u[hlo_n], UNIT_STATE_MANA, 1000.0)
    set hlo_t[hlo_n] = CreateUnit(Player(0), 'hfoo', x + 200.0, y, 180.0)
    call SetWidgetLife(hlo_t[hlo_n], 100.0)
    call SetUnitUserData(hlo_u[hlo_n], hlo_n)
    set hlo_buff[hlo_n] = buff
    set hlo_name[hlo_n] = name
    set hlo_flags[hlo_n] = ""
    set hlo_from[hlo_n] = -1.0
    set hlo_effect[hlo_n] = -1.0
endfunction

function HLO_Rows takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > hlo_n
        set s = "PROBE " + hlo_name[i] + " life " + I2S(5 * R2I((GetWidgetLife(hlo_t[i]) - 100.0) / 5.0))
        if hlo_from[i] < 0.0 then
            set s = s + " buff -"
        else
            set s = s + " buff " + R2SW(hlo_from[i] - hlo_effect[i], 1, 1) + " to " + R2SW(hlo_to[i] - hlo_effect[i], 1, 1) + " times " + I2S(hlo_times[i]) + " " + hlo_flags[i]
        endif
        call Preload(s)
        set i = i + 1
    endloop
    call HLO_End()
endfunction

function HLO_Full takes nothing returns nothing
    call SetWidgetLife(hlo_t[2], 420.0)
    call UnitRemoveBuffsEx(hlo_t[4], true, true, true, true, false, true, true)
endfunction

function HLO_Go takes nothing returns nothing
    call TimerStart(hlo_clock, 100.0, false, null)
    call IssueTargetOrder(hlo_u[1], "heal", hlo_t[1])
    call IssueTargetOrder(hlo_u[2], "heal", hlo_t[2])
    call IssueTargetOrder(hlo_u[3], "heal", hlo_t[3])
    call IssueTargetOrder(hlo_u[4], "heal", hlo_t[4])
    call TimerStart(CreateTimer(), 5.0, false, function HLO_Full)
    call TimerStart(CreateTimer(), 0.02, true, function HLO_Look)
    call TimerStart(CreateTimer(), 70.0, false, function HLO_Rows)
endfunction

function HLO_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set hlo_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function HLO_Effect)
    call HLO_Pair("one heal", 'hsor', 'Ahea', 'Bhea')
    call HLO_Pair("one heal, whole at 5 s", 'hsor', 'Ahea', 'Bhea')
    call HLO_Pair("one creep heal", 'hsor', 'Anh1', 'Bhea')
    call HLO_Pair("one heal, dispelled at 5 s", 'hsor', 'Ahea', 'Bhea')
    call TimerStart(CreateTimer(), 0.5, false, function HLO_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function HLO_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function HLO_Run)
endfunction
