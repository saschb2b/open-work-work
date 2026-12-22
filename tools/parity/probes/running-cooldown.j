// PROBE (issue #3280): what 1.29.2 does with an attack cooldown that is already running when the attacker's rate
// changes. A Mountain King (cooldown 2.22 s, damage point 0.35 s) hits a paused Footman, or an Orc Burrow (4.0 s) shoots
// one. The change comes a set time after the start of the second swing. The map's own units go first. Every line has t,
// the thousandths of a second since that second swing began, then
//   a the Footman is attacked (a swing begins), h it is hit
//   x the change, with the hero's agility or the number of Peons aboard and the Burrow's order; look the same 0.4 s on
//   L a Peon was loaded, e a spell took effect
// Cases: Rcd_Title. "control" and "burrow2" change nothing. "agiup" raises agility from 20 to 120 at 0.5 s, "agidown"
// lowers it from 120 to 20 at 0.3 s, "windup" raises it at 0.1 s, before the damage point. "cdless" and "cdmore" set the
// weapon's cooldown to 1.0 and 4.0 s with BlzSetUnitAttackCooldown, "lust" is a Shaman's Bloodlust, "gloves" are Gloves
// of Haste. "board" takes a second Peon in, "leave" removes the second of two, "both" takes two more in, "unload" orders
// the Burrow to let the second of two out.
// Run: tools/oww.py parity running-cooldown --ensure --timeout 300
//
// globals
//     integer rcd_case = -1
//     integer rcd_swings = 0
//     unit rcd_a = null
//     unit rcd_foe = null
//     unit rcd_help = null
//     unit array rcd_peon
//     real rcd_x = 0.0
//     real rcd_y = 0.0
//     timer rcd_clock = null
//     timer rcd_wait = null
//     timer rcd_change = null
//     trigger rcd_hit = null
//     boolean rcd_quiet = true
// endglobals

function Rcd_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(rcd_clock) * 1000.0 + 0.5)) + " " + s)
endfunction

function Rcd_Title takes integer i returns string
    if i < 8 then
        return SubString("control agiup   agidown windup  cdless  cdmore  lust    gloves  ", i * 8, i * 8 + 8)
    endif
    return SubString("burrow2 board   leave   both    unload  ", (i - 8) * 8, (i - 8) * 8 + 8)
endfunction

function Rcd_Aboard takes nothing returns integer
    local integer i = 0
    local integer n = 0
    loop
        exitwhen i > 2
        if rcd_peon[i] != null and IsUnitInTransport(rcd_peon[i], rcd_a) then
            set n = n + 1
        endif
        set i = i + 1
    endloop
    return n
endfunction

// When the change comes after the second swing began.
function Rcd_Delay takes integer i returns real
    if i == 2 then
        return 0.3
    elseif i == 3 then
        return 0.1
    endif
    return 0.5
endfunction

function Rcd_Look takes nothing returns nothing
    call Rcd_Log("look aboard " + I2S(Rcd_Aboard()) + " now " + I2S(GetUnitCurrentOrder(rcd_a)))
endfunction

function Rcd_Change takes nothing returns nothing
    local integer i = rcd_case
    if i == 1 or i == 3 then
        call SetHeroAgi(rcd_a, 120, true)
    elseif i == 2 then
        call SetHeroAgi(rcd_a, 20, true)
    elseif i == 4 then
        call BlzSetUnitAttackCooldown(rcd_a, 1.0, 1)
    elseif i == 5 then
        call BlzSetUnitAttackCooldown(rcd_a, 4.0, 1)
    elseif i == 6 then
        call IssueTargetOrder(rcd_help, "bloodlust", rcd_a)
    elseif i == 7 then
        call UnitAddItemById(rcd_a, 'gcel')
    elseif i == 9 or i == 11 then
        call IssueTargetOrder(rcd_peon[1], "smart", rcd_a)
        if i == 11 then
            call IssueTargetOrder(rcd_peon[2], "smart", rcd_a)
        endif
    elseif i == 10 then
        call RemoveUnit(rcd_peon[1])
        set rcd_peon[1] = null
    elseif i == 12 then
        call IssueTargetOrder(rcd_a, "unload", rcd_peon[1])
    endif
    if i < 8 then
        call Rcd_Log("x agi " + I2S(GetHeroAgi(rcd_a, true)))
    else
        call Rcd_Log("x aboard " + I2S(Rcd_Aboard()) + " now " + I2S(GetUnitCurrentOrder(rcd_a)))
        call TimerStart(rcd_change, 0.4, false, function Rcd_Look)
    endif
endfunction

function Rcd_Attacked takes nothing returns nothing
    if rcd_quiet or GetTriggerUnit() != rcd_foe or GetAttacker() != rcd_a then
        return
    endif
    call SetWidgetLife(rcd_foe, 420.0)
    set rcd_swings = rcd_swings + 1
    if rcd_swings < 2 then
        return
    endif
    if rcd_swings == 2 then
        call TimerStart(rcd_clock, 1000.0, false, null)
        call TimerStart(rcd_change, Rcd_Delay(rcd_case), false, function Rcd_Change)
    endif
    if rcd_swings < 7 then
        call Rcd_Log("a")
    endif
endfunction

function Rcd_Hit takes nothing returns nothing
    if not rcd_quiet and rcd_swings > 1 and rcd_swings < 6 and rcd_case < 8 then
        call Rcd_Log("h")
    endif
endfunction

function Rcd_Loaded takes nothing returns nothing
    if not rcd_quiet and rcd_swings > 1 then
        call Rcd_Log("L")
    endif
endfunction

function Rcd_Spell takes nothing returns nothing
    if not rcd_quiet and GetTriggerUnit() == rcd_help then
        call Rcd_Log("e")
    endif
endfunction

function Rcd_On takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Rcd_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// A Peon aboard is in no rect.
function Rcd_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i > 2
        call RemoveUnit(rcd_peon[i])
        set rcd_peon[i] = null
        set i = i + 1
    endloop
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Rcd_RemoveOne)
    call DestroyGroup(g)
    set g = null
    if rcd_hit != null then
        call DestroyTrigger(rcd_hit)
        set rcd_hit = null
    endif
endfunction

function Rcd_Hero takes integer i returns nothing
    set rcd_a = CreateUnit(Player(0), 'Hmkg', rcd_x, rcd_y, 0.0)
    call SetHeroAgi(rcd_a, 20, true)
    if i == 2 then
        call SetHeroAgi(rcd_a, 120, true)
    endif
    if i == 6 then
        set rcd_help = CreateUnit(Player(0), 'oshm', rcd_x - 200.0, rcd_y, 0.0)
        call SetUnitState(rcd_help, UNIT_STATE_MANA, 200.0)
        call IssueImmediateOrder(rcd_help, "bloodlustoff")
    endif
endfunction

// The first `n` Peons go aboard now, the rest wait beside the Burrow, within the reach of its hold.
function Rcd_Burrow takes integer i returns nothing
    local integer n = 1
    if i == 8 or i == 10 or i == 12 then
        set n = 2
    endif
    set rcd_a = CreateUnit(Player(0), 'otrb', rcd_x, rcd_y, 270.0)
    set rcd_peon[0] = CreateUnit(Player(0), 'opeo', rcd_x + 220.0, rcd_y, 180.0)
    call IssueTargetOrder(rcd_peon[0], "smart", rcd_a)
    set rcd_peon[1] = CreateUnit(Player(0), 'opeo', rcd_x, rcd_y + 220.0, 270.0)
    if n == 2 then
        call IssueTargetOrder(rcd_peon[1], "smart", rcd_a)
    endif
    if i == 11 then
        set rcd_peon[2] = CreateUnit(Player(0), 'opeo', rcd_x, rcd_y - 220.0, 90.0)
    endif
endfunction

function Rcd_Fight takes nothing returns nothing
    local real d = 110.0
    if rcd_case >= 8 then
        set d = -400.0
    endif
    set rcd_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', rcd_x + d, rcd_y, 180.0)
    call PauseUnit(rcd_foe, true)
    set rcd_hit = CreateTrigger()
    call TriggerRegisterUnitEvent(rcd_hit, rcd_foe, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(rcd_hit, function Rcd_Hit)
    set rcd_swings = 0
    set rcd_quiet = false
    call IssueTargetOrder(rcd_a, "attack", rcd_foe)
endfunction

function Rcd_Next takes nothing returns nothing
    if rcd_case >= 0 and rcd_quiet then
        call Rcd_Fight()
        call TimerStart(rcd_wait, 14.0, false, function Rcd_Next)
        return
    endif
    set rcd_quiet = true
    call PauseTimer(rcd_change)
    call Rcd_Clear()
    set rcd_case = rcd_case + 1
    if rcd_case > 12 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("runningcooldown.txt")
        return
    endif
    call Preload("PROBE case " + I2S(rcd_case) + " " + Rcd_Title(rcd_case))
    if rcd_case < 8 then
        call Rcd_Hero(rcd_case)
    else
        call Rcd_Burrow(rcd_case)
    endif
    call TimerStart(rcd_wait, 3.0, false, function Rcd_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set rcd_clock = CreateTimer()
    set rcd_wait = CreateTimer()
    set rcd_change = CreateTimer()
    set rcd_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set rcd_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rost', 2)
    call Rcd_On(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, function Rcd_Attacked)
    call Rcd_On(Player(0), EVENT_PLAYER_UNIT_LOADED, function Rcd_Loaded)
    call Rcd_On(Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Rcd_Spell)
    call Rcd_Next()
endfunction
