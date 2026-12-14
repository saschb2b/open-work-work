// The memory-leak cleanup idioms of custom maps (docs/games/warcraft-3/leak-cleanup-idioms.md), t_leak_cleanup.c.
// Dead handles after DestroyGroup, RemoveLocation, DestroyForce and RemoveRect; DestroyGroup inside its own ForGroup;
// the 100-text-tag pool, permanent and expired; a run-once trigger and a timer destroying themselves; a dummy caster
// with a 2 s and a 0.01 s generic expiration timer ordered to cast Slow in the same thread. GroupAddUnit on a destroyed
// group ends 1.29.2 with an error dialog, so the probe never calls it.
// globals
//     integer probe_n = 0
//     integer probe_runs = 0
//     integer probe_after = 0
//     integer probe_tfires = 0
//     group probe_g = null
//     unit probe_target = null
//     unit probe_target2 = null
//     unit probe_dummy = null
//     unit probe_dummy2 = null
//     texttag array probe_tags
// endglobals

function Probe_CountOne takes nothing returns nothing
    set probe_n = probe_n + 1
endfunction

function Probe_Count takes group g returns integer
    set probe_n = 0
    call ForGroup(g, function Probe_CountOne)
    return probe_n
endfunction

function Probe_B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_DestroyInWalk takes nothing returns nothing
    set probe_n = probe_n + 1
    call DestroyGroup(probe_g)
endfunction

function Probe_Once takes nothing returns nothing
    set probe_runs = probe_runs + 1
    call DestroyTrigger(GetTriggeringTrigger())
    set probe_after = probe_after + 1
endfunction

function Probe_SelfTimer takes nothing returns nothing
    set probe_tfires = probe_tfires + 1
    call DestroyTimer(GetExpiredTimer())
endfunction

function Probe_Handles takes nothing returns nothing
    local group g1 = CreateGroup()
    local group g2
    local integer id1 = GetHandleId(g1)
    local location l1 = Location(300.0, 400.0)
    local location l2 = l1
    local location l3
    local force f = CreateForce()
    local rect r = Rect(-100.0, -100.0, 300.0, 300.0)
    local unit u = CreateUnit(Player(0), 'hfoo', -3700.0, -2880.0, 0.0)
    call DestroyGroup(g1)
    set g2 = CreateGroup()
    call Preload("PROBE group same " + Probe_B2S(g1 == g2) + " iddelta " + I2S(GetHandleId(g2) - id1) + " oldid " + Probe_B2S(GetHandleId(g1) == id1))
    // GroupAddUnit(g1, u) here stops 1.29.2 with an error dialog (build/bisect, 2026-12-14): never in a probe
    call Preload("PROBE group new-count " + I2S(Probe_Count(g2)) + " dead-count " + I2S(Probe_Count(g1)))
    call RemoveLocation(l1)
    set l3 = Location(1.0, 2.0)
    call Preload("PROBE location alias-x " + R2S(GetLocationX(l2)) + " new-same " + Probe_B2S(l3 == l1) + " iddelta " + I2S(GetHandleId(l3) - GetHandleId(l1)))
    call ForceAddPlayer(f, Player(0))
    call DestroyForce(f)
    call Preload("PROBE force dead-has " + Probe_B2S(IsPlayerInForce(Player(0), f)))
    call ForceAddPlayer(f, Player(1))
    call Preload("PROBE force dead-add " + Probe_B2S(IsPlayerInForce(Player(1), f)))
    call RemoveRect(r)
    call Preload("PROBE rect dead " + R2S(GetRectCenterX(r)) + " " + R2S(GetRectMaxX(r)))
    set probe_g = CreateGroup()
    call GroupAddUnit(probe_g, u)
    call GroupAddUnit(probe_g, CreateUnit(Player(0), 'hfoo', -3600.0, -2880.0, 0.0))
    call GroupAddUnit(probe_g, CreateUnit(Player(0), 'hfoo', -3500.0, -2880.0, 0.0))
    set probe_n = 0
    call ForGroup(probe_g, function Probe_DestroyInWalk)
    call Preload("PROBE walk-destroy visited " + I2S(probe_n))
endfunction

function Probe_Tags takes nothing returns nothing
    local integer i = 0
    local texttag t
    loop
        exitwhen i >= 105
        set t = CreateTextTag()
        set probe_tags[i] = t
        if i >= 98 then
            call Preload("PROBE tag " + I2S(i) + " null " + Probe_B2S(t == null) + " id " + I2S(GetHandleId(t)))
        endif
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= 105
        call DestroyTextTag(probe_tags[i])
        set i = i + 1
    endloop
    set t = CreateTextTag()
    call Preload("PROBE tag after-destroy null " + Probe_B2S(t == null) + " id " + I2S(GetHandleId(t)))
    call DestroyTextTag(t)
    set i = 0
    loop
        exitwhen i >= 100
        set t = CreateTextTag()
        call SetTextTagText(t, "x", 0.023)
        call SetTextTagPos(t, -3700.0, -2880.0, 0.0)
        call SetTextTagPermanent(t, false)
        call SetTextTagLifespan(t, 0.5)
        set i = i + 1
    endloop
endfunction

function Probe_TagsExpired takes nothing returns nothing
    local texttag t = CreateTextTag()
    call Preload("PROBE tag after-expiry null " + Probe_B2S(t == null) + " id " + I2S(GetHandleId(t)))
endfunction

function Probe_Dummies takes nothing returns nothing
    set probe_target = CreateUnit(Player(1), 'hfoo', -3300.0, -2700.0, 0.0)
    set probe_target2 = CreateUnit(Player(1), 'hfoo', -3300.0, -3100.0, 0.0)
    set probe_dummy = CreateUnit(Player(0), 'hsor', -3600.0, -2700.0, 0.0)
    call SetUnitState(probe_dummy, UNIT_STATE_MANA, 500.0)
    call UnitApplyTimedLife(probe_dummy, 'BTLF', 2.00)
    call Preload("PROBE dummy order " + Probe_B2S(IssueTargetOrder(probe_dummy, "slow", probe_target)))
    set probe_dummy2 = CreateUnit(Player(0), 'hsor', -3600.0, -3100.0, 0.0)
    call SetUnitState(probe_dummy2, UNIT_STATE_MANA, 500.0)
    call UnitApplyTimedLife(probe_dummy2, 'BTLF', 0.01)
    call Preload("PROBE dummy2 order " + Probe_B2S(IssueTargetOrder(probe_dummy2, "slow", probe_target2)))
endfunction

function Probe_Stop takes nothing returns nothing
    call Preload("PROBE dummy slowed " + I2S(GetUnitAbilityLevel(probe_target, 'Bslo')) + " life " + R2S(GetWidgetLife(probe_dummy)) + " type " + I2S(GetUnitTypeId(probe_dummy)))
    call Preload("PROBE dummy2 slowed " + I2S(GetUnitAbilityLevel(probe_target2, 'Bslo')) + " life " + R2S(GetWidgetLife(probe_dummy2)) + " type " + I2S(GetUnitTypeId(probe_dummy2)))
    call Preload("PROBE once runs " + I2S(probe_runs) + " after " + I2S(probe_after) + " timer " + I2S(probe_tfires))
    call Preload("PROBE done S end")
    call PreloadGenEnd("leak-cleanup.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Handles()
    call Probe_Tags()
    call Probe_Dummies()
    call TriggerRegisterTimerEvent(t, 0.5, true)
    call TriggerAddAction(t, function Probe_Once)
    call TimerStart(CreateTimer(), 0.3, true, function Probe_SelfTimer)
    call TimerStart(CreateTimer(), 2.0, false, function Probe_TagsExpired)
    call TimerStart(CreateTimer(), 4.0, false, function Probe_Stop)
endfunction
