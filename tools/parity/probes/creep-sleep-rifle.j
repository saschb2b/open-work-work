// PROBE (issue #1247): on which hits a lone creep nhrh (Harpy Storm-hag: Curse, Sleep) answers a Rifleman with its
// Sleep. Nine identical cases: the map's units are removed, a hag is made at 0 and a Rifleman of player 0 350 east of
// it at 1.0 s; nothing else is near. Logged with T the game time in hundredths of a second: "NAME foe T", "NAME acq W T"
// (hag's ACQUIRED_TARGET, W the target: foe, mate, none or other), "NAME hit L T" (hag damaged, L its life after),
// "NAME order ID W F H M T" (hag's order, F the enemy's life, H the hag's, M its mana), "NAME cast ID T"
// (SPELL_CHANNEL), "NAME swing T" and "NAME fswing T" (hag's and Rifleman's swings start), "NAME sleep T", until 20 s.
// Noon held and no fog. In 1.29.2 every Sleep came in the frame of a hit; six hags slept on 11 of about 32 ready hits
// and three never did (ai-spell-casting.md, #1684).
// Run: tools/oww.py parity tools/parity/probes/creep-sleep-rifle.j --record
// globals
//     unit array cs_unit
//     unit array cs_mate
//     unit array cs_foe
//     string array cs_name
//     integer array cs_mode
//     integer array cs_kind
//     real array cs_fat
//     real array cs_life
//     boolean array cs_slept
//     integer cs_count = 0
//     trigger cs_acq = null
//     trigger cs_hit = null
//     timer cs_clock = null
// endglobals

function Cs_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= cs_count
        if cs_unit[i] == u or cs_mate[i] == u or cs_foe[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Cs_Log takes integer i, string s returns nothing
    call Preload("PROBE " + cs_name[i] + " " + s + " " + I2S(R2I(TimerGetElapsed(cs_clock) * 100.0 + 0.5)))
endfunction

function Cs_Who takes integer i, unit u returns string
    if u == null then
        return "none"
    elseif u == cs_foe[i] then
        return "foe"
    elseif u == cs_mate[i] then
        return "mate"
    endif
    return "other"
endfunction

function Cs_OnAcq takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = Cs_Index(u)
    if i >= 0 and u == cs_unit[i] then
        call Cs_Log(i, "acq " + Cs_Who(i, GetEventTargetUnit()))
    elseif i >= 0 and u == cs_mate[i] then
        call Cs_Log(i, "macq " + Cs_Who(i, GetEventTargetUnit()))
    endif
    set u = null
endfunction

function Cs_OnHit takes nothing returns nothing
    local integer i = Cs_Index(GetTriggerUnit())
    if i >= 0 then
        call Cs_Log(i, "hit " + I2S(R2I(GetWidgetLife(cs_unit[i]) - GetEventDamage() + 0.5)))
    endif
endfunction

function Cs_OnOrder takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = Cs_Index(u)
    if i >= 0 and u == cs_unit[i] then
        call Cs_Log(i, "order " + I2S(GetIssuedOrderId()) + " " + Cs_Who(i, GetOrderTargetUnit()) + " " + I2S(R2I(GetWidgetLife(cs_foe[i]))) + " " + I2S(R2I(GetWidgetLife(u))) + " " + I2S(R2I(GetUnitState(u, UNIT_STATE_MANA))))
    endif
    set u = null
endfunction

function Cs_OnCast takes nothing returns nothing
    local integer i = Cs_Index(GetTriggerUnit())
    if i >= 0 and GetTriggerUnit() == cs_unit[i] then
        call Cs_Log(i, "cast " + I2S(GetSpellAbilityId()))
    endif
endfunction

// Slot i of the nine slots that stood clear on (4)LostTemple: row y=-1200 columns 0, 2, 3, 4, row y=-2900 columns 0-4.
function Cs_X takes integer i returns real
    if i == 0 then
        return -3700.0
    elseif i < 4 then
        return -3700.0 + 1100.0 * (i + 1)
    endif
    return -3700.0 + 1100.0 * (i - 4)
endfunction

function Cs_Y takes integer i returns real
    if i < 4 then
        return -1200.0
    endif
    return -2900.0
endfunction

function Cs_Tick takes nothing returns nothing
    local real now = TimerGetElapsed(cs_clock)
    local integer i = 0
    loop
        exitwhen i >= cs_count
        if cs_unit[i] == null then
            set cs_unit[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nhrh', Cs_X(i), Cs_Y(i), 0.0)
            call TriggerRegisterUnitEvent(cs_acq, cs_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
            call TriggerRegisterUnitEvent(cs_hit, cs_unit[i], EVENT_UNIT_DAMAGED)
            if cs_mode[i] > 0 then
                set cs_mate[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', Cs_X(i) - 150.0, Cs_Y(i), 0.0)
                call TriggerRegisterUnitEvent(cs_acq, cs_mate[i], EVENT_UNIT_ACQUIRED_TARGET)
                if cs_mode[i] == 2 then
                    call PauseUnit(cs_mate[i], true)
                endif
            endif
        endif
        if cs_foe[i] == null and now >= cs_fat[i] - 0.001 then
            set cs_foe[i] = CreateUnit(Player(0), cs_kind[i], Cs_X(i) + 350.0, Cs_Y(i), 180.0)
            if cs_life[i] > 0.0 then
                call SetWidgetLife(cs_foe[i], cs_life[i])
            endif
            if cs_mode[i] == 3 then
                call IssueTargetOrder(cs_mate[i], "attack", cs_foe[i])
            endif
            call Cs_Log(i, "foe")
        endif
        if cs_foe[i] != null and not cs_slept[i] and UnitIsSleeping(cs_foe[i]) then
            set cs_slept[i] = true
            call Cs_Log(i, "sleep")
        endif
        set i = i + 1
    endloop
    if now >= 20.0 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-sleep-rifle.txt")
    endif
endfunction

// mode: 0 no mate, 1 a Gnoll, 2 a paused Gnoll, 3 a Gnoll ordered onto the enemy.
function Cs_Case takes string name, integer mode, integer kind, real fat, real life returns nothing
    set cs_name[cs_count] = name
    set cs_mode[cs_count] = mode
    set cs_kind[cs_count] = kind
    set cs_fat[cs_count] = fat
    set cs_life[cs_count] = life
    set cs_unit[cs_count] = null
    set cs_mate[cs_count] = null
    set cs_foe[cs_count] = null
    set cs_slept[cs_count] = false
    set cs_count = cs_count + 1
endfunction

function Cs_OnAttacked takes nothing returns nothing
    local unit a = GetAttacker()
    local integer i = Cs_Index(a)
    if i >= 0 and a == cs_unit[i] then
        call Cs_Log(i, "swing")
    elseif i >= 0 and a == cs_foe[i] then
        call Cs_Log(i, "fswing")
    endif
    set a = null
endfunction

function Cs_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Cs_Clear)
    call DestroyGroup(g)
    set cs_clock = CreateTimer()
    call TimerStart(cs_clock, 1000.0, false, null)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    set cs_acq = CreateTrigger()
    call TriggerAddAction(cs_acq, function Cs_OnAcq)
    set cs_hit = CreateTrigger()
    call TriggerAddAction(cs_hit, function Cs_OnHit)
    call Cs_Case("a", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("b", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("c", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("d", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("e", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("f", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("g", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("h", 0, 'hrif', 1.0, 0.0)
    call Cs_Case("i", 0, 'hrif', 1.0, 0.0)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function Cs_OnOrder)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(t, function Cs_OnCast)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Cs_OnAttacked)
    call TimerStart(CreateTimer(), 0.01, true, function Cs_Tick)
endfunction
