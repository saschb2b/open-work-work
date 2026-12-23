// PROBE (#3216): what becomes of a unit whose timed life a script takes away.
// Footmen with a timed life of 4 s; 1 s later "buffs" loses it by UnitRemoveBuffs(u, true, false), "ex" by
// UnitRemoveBuffsEx with Positive, Negative and Timed life, "ability" by UnitRemoveAbility(u, 'BTLF'), "kept" keeps it.
// Rows: the case | whether BTLF is there and the life right after it, then the seconds since the start of its death event.
// Run: tools/oww.py parity life-removal-end --ensure --timeout 200 --stock <flat map>
//
// globals
//     timer lre_clock = null
//     unit array lre_u
//     string array lre_name
//     string array lre_log
//     integer lre_n = 0
// endglobals

function LRE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function LRE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function LRE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("life-removal-end.txt")
endfunction

function LRE_Dead takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    set lre_log[i] = lre_log[i] + " dead " + R2SW(TimerGetElapsed(lre_clock), 1, 2)
endfunction

function LRE_Put takes string name returns nothing
    local trigger t = CreateTrigger()
    set lre_u[lre_n] = CreateUnit(Player(0), 'hfoo', -2000.0 + 500.0 * lre_n, 0.0, 0.0)
    call SetUnitUserData(lre_u[lre_n], lre_n)
    call UnitApplyTimedLife(lre_u[lre_n], 'BTLF', 4.0)
    call TriggerRegisterUnitEvent(t, lre_u[lre_n], EVENT_UNIT_DEATH)
    call TriggerAddAction(t, function LRE_Dead)
    set lre_name[lre_n] = name
    set lre_log[lre_n] = ""
    set lre_n = lre_n + 1
endfunction

function LRE_Take takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= lre_n
        if lre_name[i] == "buffs" then
            call UnitRemoveBuffs(lre_u[i], true, false)
        elseif lre_name[i] == "ex" then
            call UnitRemoveBuffsEx(lre_u[i], true, true, false, false, true, false, false)
        elseif lre_name[i] == "ability" then
            call UnitRemoveAbility(lre_u[i], 'BTLF')
        endif
        set lre_log[i] = lre_log[i] + " " + I2S(GetUnitAbilityLevel(lre_u[i], 'BTLF')) + " life " + I2S(R2I(GetWidgetLife(lre_u[i])))
        set i = i + 1
    endloop
endfunction

function LRE_Rows takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= lre_n
        call Preload("PROBE " + lre_name[i] + " |" + lre_log[i])
        set i = i + 1
    endloop
    call LRE_End()
endfunction

function LRE_Run takes nothing returns nothing
    set lre_clock = CreateTimer()
    call TimerStart(lre_clock, 100.0, false, null)
    call LRE_Put("buffs")
    call LRE_Put("ex")
    call LRE_Put("ability")
    call LRE_Put("kept")
    call TimerStart(CreateTimer(), 1.0, false, function LRE_Take)
    call TimerStart(CreateTimer(), 7.0, false, function LRE_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function LRE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function LRE_Run)
endfunction
