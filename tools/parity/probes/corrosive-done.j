// PROBE (#3186): Corrosive Breath once it is researched, and the attack art of a Chimaera on a building.
// Chimaeras of Player 0, who has Recb, attack units of Player 1 that cannot move or strike. Rows: the case, then what the
// target's damage event read in the first 10 s: seconds since the order, amount, w for a weapon's hit and s for another;
// then from when to when Bcor was on it, and how often it came anew.
// "stopped" orders the Chimaera to stop after its first hit. "two" has a second Chimaera, "lone" is Player 2's, who has not
// researched it. "site" is a Farm under construction, "healed" a building at 1000 life.
// Run: tools/oww.py parity corrosive-done --ensure --timeout 200
//
// globals
//     timer crd_clock = null
//     unit array crd_u
//     unit array crd_v
//     unit array crd_t
//     string array crd_name
//     string array crd_log
//     integer array crd_hits
//     integer array crd_times
//     boolean array crd_has
//     real array crd_from
//     real array crd_to
//     integer crd_n = 0
// endglobals

function CRD_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CRD_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function CRD_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("corrosive-done.txt")
endfunction

function CRD_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    local string s = "s"
    if GetEventDamage() == 0.0 then
        set s = "z"
    endif
    if GetEventDamageSource() == crd_v[i] and crd_v[i] != null then
        set s = s + "v"
    elseif GetEventDamageSource() != crd_u[i] then
        set s = s + "?"
    endif
    set crd_hits[i] = crd_hits[i] + 1
    if crd_hits[i] <= 24 then
        set crd_log[i] = crd_log[i] + " " + R2SW(TimerGetElapsed(crd_clock), 1, 1) + "=" + R2SW(GetEventDamage(), 1, 1) + s
    endif
    if crd_name[i] == "farm, stopped" and crd_hits[i] == 1 then
        call IssueImmediateOrder(crd_u[i], "stop")
        call UnitRemoveAbility(crd_u[i], 'Aatk')
    endif
endfunction

function CRD_Look takes nothing returns nothing
    local integer i = 1
    local boolean b
    loop
        exitwhen i > crd_n
        set b = GetUnitAbilityLevel(crd_t[i], 'Bcor') > 0
        if b then
            if not crd_has[i] then
                set crd_times[i] = crd_times[i] + 1
                if crd_from[i] < 0.0 then
                    set crd_from[i] = TimerGetElapsed(crd_clock)
                endif
            endif
            set crd_to[i] = TimerGetElapsed(crd_clock)
        endif
        set crd_has[i] = b
        set i = i + 1
    endloop
endfunction

function CRD_Put takes string name, integer owner, integer id returns nothing
    local trigger t = CreateTrigger()
    local real x
    local real y
    set crd_n = crd_n + 1
    set x = 64.0 * R2I(GetStartLocationX(0) / 64.0) - 1500.0 + 1000.0 * ModuloInteger(crd_n, 3)
    set y = 64.0 * R2I(GetStartLocationY(0) / 64.0) - 256.0 - 640.0 * (crd_n / 3)
    set crd_t[crd_n] = CreateUnit(Player(1), id, x + 400.0, y, 270.0)
    call UnitRemoveAbility(crd_t[crd_n], 'Aatk')
    call UnitRemoveAbility(crd_t[crd_n], 'Amov')
    set crd_u[crd_n] = CreateUnit(Player(owner), 'echm', x, y, 0.0)
    call SetUnitAcquireRange(crd_u[crd_n], 50.0)
    call SetUnitUserData(crd_t[crd_n], crd_n)
    set crd_name[crd_n] = name
    set crd_from[crd_n] = -1.0
    set crd_log[crd_n] = ""
    call TriggerRegisterUnitEvent(t, crd_t[crd_n], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function CRD_Hit)
endfunction

function CRD_Rows takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > crd_n
        set s = "PROBE " + crd_name[i] + " | Bcor "
        if crd_from[i] < 0.0 then
            set s = s + "never |"
        else
            set s = s + R2SW(crd_from[i], 1, 1) + " to " + R2SW(crd_to[i], 1, 1) + " times " + I2S(crd_times[i]) + " |"
        endif
        call Preload(s + crd_log[i])
        set i = i + 1
    endloop
    call CRD_End()
endfunction

function CRD_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(crd_clock, 100.0, false, null)
    loop
        exitwhen i > crd_n
        call IssueTargetOrder(crd_u[i], "attack", crd_t[i])
        if crd_v[i] != null then
            call IssueTargetOrder(crd_v[i], "attack", crd_t[i])
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.05, true, function CRD_Look)
    call TimerStart(CreateTimer(), 12.0, false, function CRD_Rows)
endfunction

function CRD_Run takes nothing returns nothing
    set crd_clock = CreateTimer()
    call SetPlayerTechResearched(Player(0), 'Recb', 1)
    call SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, true)
    call CRD_Put("farm", 0, 'hhou')
    call CRD_Put("farm, stopped", 0, 'hhou')
    call CRD_Put("barracks, two", 0, 'hbar')
    set crd_v[crd_n] = CreateUnit(Player(0), 'echm', GetUnitX(crd_u[crd_n]), GetUnitY(crd_u[crd_n]) - 150.0, 0.0)
    call CRD_Put("barracks, lone", 2, 'hbar')
    call CRD_Put("knight", 0, 'hkni')
    call CRD_Put("catapult", 0, 'ocat')
    call CRD_Put("town hall", 0, 'htow')
    call TimerStart(CreateTimer(), 0.5, false, function CRD_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CRD_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CRD_Run)
endfunction
