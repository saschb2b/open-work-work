// PROBE (#3180): how long Healing Spray's buff stays with four and five waves, and on a unit that leaves after the first.
// Each caster heals an own Footman of 100 life. Rows: the case, then for each target the life it gained, from when to when
// the buff was on it in seconds since the cast's EFFECT (looked at every 0.02 s; "-" for none), how often it came anew, and
// whether UnitHasBuffsEx counts it: p positive, m magic, d what a dispel takes.
// Run: tools/oww.py parity spray-buff --ensure --timeout 200 --stock <flat map>
//
// globals
//     timer spb_clock = null
//     unit array spb_u
//     unit array spb_t
//     string array spb_name
//     string array spb_flags
//     integer array spb_buff
//     integer array spb_times
//     boolean array spb_has
//     real array spb_from
//     real array spb_to
//     real array spb_effect
//     integer spb_n = 0
//     boolean spb_gone = false
// endglobals

function SPB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SPB_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SPB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("spray-buff.txt")
endfunction

function SPB_Effect takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 and spb_effect[i] < 0.0 then
        set spb_effect[i] = TimerGetElapsed(spb_clock)
    endif
endfunction

function SPB_Look takes nothing returns nothing
    local integer i = 1
    local boolean b
    loop
        exitwhen i > spb_n
        set b = GetUnitAbilityLevel(spb_t[i], spb_buff[i]) > 0
        if b then
            if not spb_has[i] then
                set spb_times[i] = spb_times[i] + 1
                if spb_from[i] < 0.0 then
                    set spb_from[i] = TimerGetElapsed(spb_clock)
                    if UnitHasBuffsEx(spb_t[i], true, false, false, false, false, false, false) then
                        set spb_flags[i] = spb_flags[i] + "p"
                    endif
                    if UnitHasBuffsEx(spb_t[i], true, true, true, false, false, false, false) then
                        set spb_flags[i] = spb_flags[i] + "m"
                    endif
                    if UnitHasBuffsEx(spb_t[i], true, true, false, false, false, false, true) then
                        set spb_flags[i] = spb_flags[i] + "d"
                    endif
                endif
            endif
            set spb_to[i] = TimerGetElapsed(spb_clock)
        endif
        set spb_has[i] = b
        set i = i + 1
    endloop
endfunction

function SPB_Pair takes string name, integer caster, integer abil, integer buff returns nothing
    local real x
    local real y
    set spb_n = spb_n + 1
    set x = GetStartLocationX(0) - 1500.0 + 900.0 * ModuloInteger(spb_n, 4)
    set y = GetStartLocationY(0) - 200.0 - 700.0 * (spb_n / 4)
    set spb_u[spb_n] = CreateUnit(Player(0), caster, x, y, 0.0)
    call UnitRemoveAbility(spb_u[spb_n], 'Aatk')
    if IsUnitType(spb_u[spb_n], UNIT_TYPE_HERO) then
        call SetHeroLevel(spb_u[spb_n], 10, false)
        call SelectHeroSkill(spb_u[spb_n], abil)
        call SelectHeroSkill(spb_u[spb_n], abil)
        if spb_n != 2 then
            call SelectHeroSkill(spb_u[spb_n], abil)
        endif
    else
        call UnitAddAbility(spb_u[spb_n], abil)
        call BlzSetUnitMaxMana(spb_u[spb_n], 1000)
    endif
    call SetUnitState(spb_u[spb_n], UNIT_STATE_MANA, 1000.0)
    set spb_t[spb_n] = CreateUnit(Player(0), 'hfoo', x + 200.0, y, 180.0)
    call SetWidgetLife(spb_t[spb_n], 100.0)
    call SetUnitUserData(spb_u[spb_n], spb_n)
    set spb_buff[spb_n] = buff
    set spb_name[spb_n] = name
    set spb_flags[spb_n] = ""
    set spb_from[spb_n] = -1.0
    set spb_effect[spb_n] = -1.0
endfunction

function SPB_Rows takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > spb_n
        set s = "PROBE " + spb_name[i] + " life " + I2S(5 * R2I((GetWidgetLife(spb_t[i]) - 100.0) / 5.0))
        if spb_from[i] < 0.0 then
            set s = s + " buff -"
        else
            set s = s + " buff " + R2SW(spb_from[i] - spb_effect[i], 1, 1) + " to " + R2SW(spb_to[i] - spb_effect[i], 1, 1) + " times " + I2S(spb_times[i]) + " " + spb_flags[i]
        endif
        call Preload(s)
        set i = i + 1
    endloop
    call SPB_End()
endfunction

function SPB_Leave takes nothing returns nothing
    if spb_effect[3] >= 0.0 and spb_from[3] >= 0.0 and not spb_gone then
        set spb_gone = true
        call SetUnitPosition(spb_t[3], GetUnitX(spb_t[3]) + 450.0, GetUnitY(spb_t[3]))
    endif
endfunction

function SPB_Go takes nothing returns nothing
    call TimerStart(spb_clock, 100.0, false, null)
    call IssuePointOrder(spb_u[1], "healingspray", GetUnitX(spb_t[1]), GetUnitY(spb_t[1]))
    call IssuePointOrder(spb_u[2], "healingspray", GetUnitX(spb_t[2]), GetUnitY(spb_t[2]))
    call IssuePointOrder(spb_u[3], "healingspray", GetUnitX(spb_t[3]), GetUnitY(spb_t[3]))
    call TimerStart(CreateTimer(), 0.02, true, function SPB_Look)
    call TimerStart(CreateTimer(), 0.02, true, function SPB_Leave)
    call TimerStart(CreateTimer(), 12.0, false, function SPB_Rows)
endfunction

function SPB_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set spb_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function SPB_Effect)
    call SPB_Pair("five waves", 'Nalc', 'ANhs', 'BNhs')
    call SPB_Pair("four waves", 'Nalc', 'ANhs', 'BNhs')
    call SPB_Pair("five waves, left after the first", 'Nalc', 'ANhs', 'BNhs')
    call TimerStart(CreateTimer(), 0.5, false, function SPB_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SPB_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SPB_Run)
endfunction
