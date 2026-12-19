//===========================================================================
// PROBE (#3070, #3107): when an "attackonce" (851985) is over, and how long "attackground" (851984) waits for the weapon.
// One round every 12 s: twelve attackers of Player 0, each `gap` west of its own paused enemy, get the order in the same
// call. Times are in 0.01 s from each attacker's first swing (the
// target's ATTACKED event). A row holds how many swung, how many hurt their target before the order ended and after it,
// and the least and the greatest time from the swing to the first blow and to the end of the order (polled every 0.01 s).
// "first" is the first attacker's course: a swing, h blow, e the order's end. "evades": Demon Hunters with Evasion 3, who
// hold their place unpaused, as a paused one evades nothing.
// At a paused Farm: "ground" gives "attackground" instead and counts from the order, "reground" gives it again 0.3 s
// after the first. "again" is an attack, then "attackground" 0.5 s after the last unit's first blow; "early" gives it
// 0.3 s after the last unit's first swing, "back" is "attackground", then an attack 0.5 s after the last first blow.
//
// globals
//     string array at_who
//     string array at_kind
//     real array at_gap
//     integer at_n = 0
//     integer at_at = -1
//     unit array at_unit
//     unit array at_foe
//     integer array at_swing
//     integer array at_blow
//     integer array at_end
//     string at_log = ""
//     timer at_clock = null
//     trigger at_hurt = null
//     group at_old = null
//     integer at_again = 0
//     string at_next = ""
// endglobals
//===========================================================================
function AT_Add takes string who, string kind, real gap returns nothing
    set at_who[at_n] = who
    set at_kind[at_n] = kind
    set at_gap[at_n] = gap
    set at_n = at_n + 1
endfunction

function AT_Now takes nothing returns integer
    return R2I(TimerGetElapsed(at_clock) * 100.0 + 0.5)
endfunction

function AT_Log takes integer i, string s returns nothing
    if i == 0 and at_swing[0] >= 0 and StringLength(at_log) < 60 then
        set at_log = at_log + " " + s + I2S(AT_Now() - at_swing[0])
    endif
endfunction

function AT_Again takes nothing returns nothing
    local integer i = 0
    call DestroyTimer(GetExpiredTimer())
    loop
        exitwhen i > 11
        call IssueTargetOrder(at_unit[i], at_next, at_foe[i])
        set i = i + 1
    endloop
    call AT_Log(0, "o")
endfunction

// The twelfth unit to get here starts the wait for the second order.
function AT_Count takes real wait returns nothing
    set at_again = at_again + 1
    if at_again == 12 then
        call TimerStart(CreateTimer(), wait, false, function AT_Again)
    endif
endfunction

function AT_Attacked takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        if at_unit[i] != null and GetAttacker() == at_unit[i] then
            if at_swing[i] < 0 then
                set at_swing[i] = AT_Now()
                if at_kind[at_at] == "early" then
                    call AT_Count(0.3)
                endif
            endif
            call AT_Log(i, "a")
        endif
        set i = i + 1
    endloop
endfunction

function AT_Hurt takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        if at_unit[i] != null and GetEventDamageSource() == at_unit[i] and GetEventDamage() > 0.0 then
            if at_blow[i] < 0 then
                set at_blow[i] = AT_Now()
                if at_kind[at_at] == "again" or at_kind[at_at] == "back" then
                    call AT_Count(0.5)
                endif
            endif
            call AT_Log(i, "h")
        endif
        set i = i + 1
    endloop
endfunction

function AT_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 11
        if at_unit[i] != null and at_end[i] < 0 and GetUnitCurrentOrder(at_unit[i]) != 851985 then
            set at_end[i] = AT_Now()
            call AT_Log(i, "e")
        endif
        set i = i + 1
    endloop
endfunction

function AT_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AT_Close takes nothing returns nothing
    local integer i = 0
    local integer swung = 0
    local integer before = 0
    local integer after = 0
    local integer lowblow = 9999
    local integer topblow = -9999
    local integer lowend = 9999
    local integer topend = -9999
    local integer d
    loop
        exitwhen i > 11
        if at_swing[i] >= 0 then
            set swung = swung + 1
            if at_blow[i] >= 0 then
                set d = at_blow[i] - at_swing[i]
                if at_end[i] < 0 or at_blow[i] <= at_end[i] then
                    set before = before + 1
                    set lowblow = IMinBJ(lowblow, d)
                    set topblow = IMaxBJ(topblow, d)
                else
                    set after = after + 1
                endif
            endif
            if at_end[i] >= 0 then
                set d = at_end[i] - at_swing[i]
                set lowend = IMinBJ(lowend, d)
                set topend = IMaxBJ(topend, d)
            endif
        endif
        set i = i + 1
    endloop
    call Preload("PROBE " + I2S(at_at) + " " + at_who[at_at] + " " + at_kind[at_at] + " swung=" + I2S(swung) + " before=" + I2S(before) + " after=" + I2S(after) + " blow=" + I2S(lowblow) + ".." + I2S(topblow) + " end=" + I2S(lowend) + ".." + I2S(topend) + " first" + at_log)
endfunction

function AT_Next takes nothing returns nothing
    local integer i = 0
    local real x
    local real y
    local boolean siege
    local string order = "attackonce"
    if at_at >= 0 then
        call AT_Close()
    endif
    loop
        exitwhen i > 11
        set at_unit[i] = null
        set i = i + 1
    endloop
    call GroupEnumUnitsInRange(at_old, 0.0, 0.0, 3000.0, null)
    call ForGroup(at_old, function AT_Remove)
    set at_at = at_at + 1
    if at_at >= at_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-once-times.txt")
        return
    endif
    call TimerStart(at_clock, 60.0, false, null)
    set at_log = ""
    set at_again = 0
    set at_next = "attackground"
    if at_kind[at_at] == "ground" or at_kind[at_at] == "reground" or at_kind[at_at] == "back" then
        set order = "attackground"
    elseif at_kind[at_at] == "again" or at_kind[at_at] == "early" then
        set order = "attack"
    endif
    set siege = order != "attackonce"
    if at_kind[at_at] == "back" then
        set at_next = "attack"
    endif
    set i = 0
    loop
        exitwhen i > 11
        set x = -1400.0 + 1000.0 * ModuloInteger(i, 2)
        set y = -800.0 + 300.0 * (i / 2)
        set at_swing[i] = -1
        set at_blow[i] = -1
        set at_end[i] = -1
        if at_kind[at_at] == "evades" then
            set at_foe[i] = CreateUnit(Player(1), 'Edem', x + at_gap[at_at], y, 180.0)
            call SetHeroLevel(at_foe[i], 10, false)
            call SelectHeroSkill(at_foe[i], 'AEev')
            call SelectHeroSkill(at_foe[i], 'AEev')
            call SelectHeroSkill(at_foe[i], 'AEev')
            call SetUnitAcquireRange(at_foe[i], 0.0)
            call IssueImmediateOrder(at_foe[i], "holdposition")
        elseif siege then
            set at_foe[i] = CreateUnit(Player(1), 'hhou', x + at_gap[at_at], y, 180.0)
        else
            set at_foe[i] = CreateUnit(Player(1), UnitId(at_kind[at_at]), x + at_gap[at_at], y, 180.0)
        endif
        if at_kind[at_at] != "evades" then
            call PauseUnit(at_foe[i], true)
        endif
        call TriggerRegisterUnitEvent(at_hurt, at_foe[i], EVENT_UNIT_DAMAGED)
        set at_unit[i] = CreateUnit(Player(0), UnitId(at_who[at_at]), x, y, 0.0)
        call SetUnitAcquireRange(at_unit[i], 0.0)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 11
        if order == "attackground" then
            set at_swing[i] = AT_Now()
        endif
        call IssueTargetOrder(at_unit[i], order, at_foe[i])
        set i = i + 1
    endloop
    if at_kind[at_at] == "reground" then
        call TimerStart(CreateTimer(), 0.3, false, function AT_Again)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set at_clock = CreateTimer()
    set at_old = CreateGroup()
    set at_hurt = CreateTrigger()
    call TriggerAddAction(at_hurt, function AT_Hurt)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function AT_Attacked)
    call AT_Add("footman", "footman", 90.0)
    call AT_Add("footman", "farm", 150.0)
    call AT_Add("peasant", "footman", 90.0)
    call AT_Add("rifleman", "footman", 400.0)
    call AT_Add("archer", "footman", 500.0)
    call AT_Add("mortarteam", "footman", 600.0)
    call AT_Add("footman", "evades", 90.0)
    call AT_Add("rifleman", "evades", 400.0)
    call AT_Add("mortarteam", "ground", 600.0)
    call AT_Add("mortarteam", "again", 600.0)
    call AT_Add("mortarteam", "reground", 600.0)
    call AT_Add("mortarteam", "early", 600.0)
    call AT_Add("mortarteam", "back", 600.0)
    call AT_Add("meatwagon", "again", 600.0)
    call AT_Add("demolisher", "again", 600.0)
    call AT_Add("glaivethrower", "again", 600.0)
    call TimerStart(CreateTimer(), 0.01, true, function AT_Poll)
    call TimerStart(CreateTimer(), 12.0, true, function AT_Next)
endfunction
