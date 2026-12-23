// PROBE (#3180): how long the buff of a heal stays, whose row gives it no time: Heal's Bhea, Healing Spray's BNhs.
// Each caster heals an own Footman of 100 life. Rows: the case, then for each target the life it gained, from when to when
// the buff was on it in seconds since the cast's EFFECT (looked at every 0.02 s; "-" for none), how often it came anew, and
// whether UnitHasBuffsEx counts it: p positive, m magic, d what a dispel takes.
// Run: tools/oww.py parity heal-buffs --ensure --timeout 200
//
// globals
//     timer hlb_clock = null
//     unit array hlb_u
//     unit array hlb_t
//     string array hlb_name
//     string array hlb_flags
//     integer array hlb_buff
//     integer array hlb_times
//     boolean array hlb_has
//     real array hlb_from
//     real array hlb_to
//     real array hlb_effect
//     integer hlb_n = 0
// endglobals

function HLB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function HLB_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function HLB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("heal-buffs.txt")
endfunction

function HLB_Effect takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 and hlb_effect[i] < 0.0 then
        set hlb_effect[i] = TimerGetElapsed(hlb_clock)
    endif
endfunction

function HLB_Look takes nothing returns nothing
    local integer i = 1
    local boolean b
    loop
        exitwhen i > hlb_n
        set b = GetUnitAbilityLevel(hlb_t[i], hlb_buff[i]) > 0
        if b then
            if not hlb_has[i] then
                set hlb_times[i] = hlb_times[i] + 1
                if hlb_from[i] < 0.0 then
                    set hlb_from[i] = TimerGetElapsed(hlb_clock)
                    if UnitHasBuffsEx(hlb_t[i], true, false, false, false, false, false, false) then
                        set hlb_flags[i] = hlb_flags[i] + "p"
                    endif
                    if UnitHasBuffsEx(hlb_t[i], true, true, true, false, false, false, false) then
                        set hlb_flags[i] = hlb_flags[i] + "m"
                    endif
                    if UnitHasBuffsEx(hlb_t[i], true, true, false, false, false, false, true) then
                        set hlb_flags[i] = hlb_flags[i] + "d"
                    endif
                endif
            endif
            set hlb_to[i] = TimerGetElapsed(hlb_clock)
        endif
        set hlb_has[i] = b
        set i = i + 1
    endloop
endfunction

function HLB_Pair takes string name, integer caster, integer abil, integer buff returns nothing
    local real x
    local real y
    set hlb_n = hlb_n + 1
    set x = GetStartLocationX(0) - 1500.0 + 900.0 * ModuloInteger(hlb_n, 4)
    set y = GetStartLocationY(0) - 200.0 - 700.0 * (hlb_n / 4)
    set hlb_u[hlb_n] = CreateUnit(Player(0), caster, x, y, 0.0)
    call UnitRemoveAbility(hlb_u[hlb_n], 'Aatk')
    if IsUnitType(hlb_u[hlb_n], UNIT_TYPE_HERO) then
        call SetHeroLevel(hlb_u[hlb_n], 6, false)
        call SelectHeroSkill(hlb_u[hlb_n], abil)
    else
        call UnitAddAbility(hlb_u[hlb_n], abil)
        call BlzSetUnitMaxMana(hlb_u[hlb_n], 1000)
    endif
    call SetUnitState(hlb_u[hlb_n], UNIT_STATE_MANA, 1000.0)
    set hlb_t[hlb_n] = CreateUnit(Player(0), 'hfoo', x + 200.0, y, 180.0)
    call SetWidgetLife(hlb_t[hlb_n], 100.0)
    call SetUnitUserData(hlb_u[hlb_n], hlb_n)
    set hlb_buff[hlb_n] = buff
    set hlb_name[hlb_n] = name
    set hlb_flags[hlb_n] = ""
    set hlb_from[hlb_n] = -1.0
    set hlb_effect[hlb_n] = -1.0
endfunction

function HLB_Rows takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > hlb_n
        set s = "PROBE " + hlb_name[i] + " life " + I2S(5 * R2I((GetWidgetLife(hlb_t[i]) - 100.0) / 5.0))
        if hlb_from[i] < 0.0 then
            set s = s + " buff -"
        else
            set s = s + " buff " + R2SW(hlb_from[i] - hlb_effect[i], 1, 1) + " to " + R2SW(hlb_to[i] - hlb_effect[i], 1, 1) + " times " + I2S(hlb_times[i]) + " " + hlb_flags[i]
        endif
        call Preload(s)
        set i = i + 1
    endloop
    call HLB_End()
endfunction

function HLB_Again takes nothing returns nothing
    call IssueTargetOrder(hlb_u[4], "heal", hlb_t[3])
endfunction

function HLB_Go takes nothing returns nothing
    call TimerStart(hlb_clock, 100.0, false, null)
    call IssueTargetOrder(hlb_u[1], "heal", hlb_t[1])
    call IssueTargetOrder(hlb_u[2], "heal", hlb_t[2])
    call IssueTargetOrder(hlb_u[3], "heal", hlb_t[3])
    call IssuePointOrder(hlb_u[5], "healingspray", GetUnitX(hlb_t[5]), GetUnitY(hlb_t[5]))
    call IssueTargetOrder(hlb_u[6], "holybolt", hlb_t[6])
    call IssueTargetOrder(hlb_u[7], "healingwave", hlb_t[7])
    call TimerStart(CreateTimer(), 1.0, false, function HLB_Again)
    call TimerStart(CreateTimer(), 0.02, true, function HLB_Look)
    call TimerStart(CreateTimer(), 12.0, false, function HLB_Rows)
endfunction

function HLB_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set hlb_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function HLB_Effect)
    call HLB_Pair("heal", 'hsor', 'Ahea', 'Bhea')
    call HLB_Pair("creep heal", 'hsor', 'Anh1', 'Bhea')
    call HLB_Pair("heal, another's a second later", 'hsor', 'Ahea', 'Bhea')
    call HLB_Pair("that other's own footman", 'hsor', 'Ahea', 'Bhea')
    call HLB_Pair("healing spray", 'Nalc', 'ANhs', 'BNhs')
    call HLB_Pair("holy light", 'Hpal', 'AHhb', 'BHhb')
    call HLB_Pair("healing wave", 'Oshd', 'AOhw', 'BOhw')
    call TimerStart(CreateTimer(), 0.5, false, function HLB_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function HLB_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function HLB_Run)
endfunction
