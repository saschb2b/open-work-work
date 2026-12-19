//===========================================================================
// PROBE (found with #3072): events 1.29.2 raises for things a script does that are no order or spell of the player's.
// Every line names the event (o order, p point order, t target order, c SPELL_CHANNEL, s CAST, e EFFECT, f FINISH,
// n ENDCAST, d death, sel and desel), the unit, and the order id or the ability. t is the time in hundredths since the
// case began.
//   kill    KillUnit on an idle Footman, then RemoveUnit on the corpse
//   remove  RemoveUnit on an idle Footman, then on one that walks
//   place   SetUnitPosition, SetUnitX, SetUnitOwner, PauseUnit, ShowUnit and back
//   build   a Peasant builds a Farm
//   load    a Goblin Zeppelin loads a Footman, then unloads it
//   select  SelectUnit on and off, ClearSelection
//   mine    a Peasant harvests gold once
// Run: tools/oww.py parity silent-events --ensure --timeout 150
//
// globals
//     integer sev_case = -1
//     integer sev_step = 0
//     unit sev_a = null
//     unit sev_b = null
//     real sev_x = 0.0
//     real sev_y = 0.0
//     timer sev_clock = null
//     timer sev_wait = null
// endglobals
//===========================================================================
function Sev_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(sev_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Sev_Order takes nothing returns nothing
    local string s = "o "
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Sev_Log(s + GetUnitName(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()) + " life " + I2S(R2I(GetWidgetLife(GetTriggerUnit()))))
endfunction

function Sev_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "c "
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "s "
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "e "
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "f "
    endif
    call Sev_Log(s + GetUnitName(GetTriggerUnit()) + " " + GetObjectName(GetSpellAbilityId()) + " " + I2S(GetSpellAbilityId()))
    set e = null
endfunction

function Sev_Death takes nothing returns nothing
    call Sev_Log("d " + GetUnitName(GetTriggerUnit()))
endfunction

function Sev_Select takes nothing returns nothing
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_SELECTED then
        call Sev_Log("sel " + GetUnitName(GetTriggerUnit()))
    else
        call Sev_Log("desel " + GetUnitName(GetTriggerUnit()))
    endif
endfunction

function Sev_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Sev_Make takes integer id, real x, real y returns unit
    return CreateUnit(Player(0), id, sev_x + x, sev_y + y, 0.0)
endfunction

function Sev_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Sev_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    call ForGroup(g, function Sev_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Sev_Title takes integer i returns string
    return SubString("kill  removeplace build load  selectmine  ", i * 6, i * 6 + 6)
endfunction

// One step of a case; the seconds until the next, 0 when the case is over.
function Sev_Do takes integer i, integer n returns real
    if n == 0 then
        set sev_a = null
        set sev_b = null
        if i <= 2 or i == 5 then
            set sev_a = Sev_Make('hfoo', 0.0, 0.0)
        elseif i == 3 or i == 6 then
            set sev_a = Sev_Make('hpea', 0.0, 0.0)
        elseif i == 4 then
            set sev_a = Sev_Make('nzep', 0.0, 0.0)
            set sev_b = Sev_Make('hfoo', 100.0, 0.0)
        endif
        return 1.0
    endif
    if i == 0 then
        if n == 1 then
            call Sev_Log("KillUnit")
            call KillUnit(sev_a)
            call Sev_Log("back")
            return 1.0
        elseif n == 2 then
            call Sev_Log("RemoveUnit")
            call RemoveUnit(sev_a)
            call Sev_Log("back")
            return 1.0
        endif
    elseif i == 1 then
        if n == 1 then
            call Sev_Log("RemoveUnit idle")
            call RemoveUnit(sev_a)
            call Sev_Log("back")
            return 1.0
        elseif n == 2 then
            set sev_a = Sev_Make('hfoo', 0.0, 0.0)
            call IssuePointOrder(sev_a, "move", sev_x + 600.0, sev_y)
            return 0.5
        elseif n == 3 then
            call Sev_Log("RemoveUnit walking")
            call RemoveUnit(sev_a)
            call Sev_Log("back")
            return 1.0
        endif
    elseif i == 2 then
        if n == 1 then
            call Sev_Log("SetUnitPosition")
            call SetUnitPosition(sev_a, sev_x + 200.0, sev_y)
            call Sev_Log("SetUnitX")
            call SetUnitX(sev_a, sev_x + 300.0)
            call Sev_Log("SetUnitOwner")
            call SetUnitOwner(sev_a, Player(1), true)
            call SetUnitOwner(sev_a, Player(0), true)
            call Sev_Log("PauseUnit")
            call PauseUnit(sev_a, true)
            call Sev_Log("unpause")
            call PauseUnit(sev_a, false)
            call Sev_Log("ShowUnit")
            call ShowUnit(sev_a, false)
            call Sev_Log("show")
            call ShowUnit(sev_a, true)
            call Sev_Log("back")
            return 1.0
        endif
    elseif i == 3 then
        if n == 1 then
            call Sev_Log("build")
            call IssueBuildOrderById(sev_a, 'hhou', sev_x + 256.0, sev_y)
            call Sev_Log("back")
            return 6.0
        endif
    elseif i == 4 then
        if n == 1 then
            call Sev_Log("load")
            call IssueTargetOrder(sev_a, "load", sev_b)
            call Sev_Log("back")
            return 4.0
        elseif n == 2 then
            call Sev_Log("unloadall")
            call IssuePointOrder(sev_a, "unloadall", sev_x, sev_y)
            call Sev_Log("back")
            return 4.0
        endif
    elseif i == 5 then
        if n == 1 then
            call Sev_Log("SelectUnit true")
            call SelectUnit(sev_a, true)
            call Sev_Log("SelectUnit again")
            call SelectUnit(sev_a, true)
            call Sev_Log("SelectUnit false")
            call SelectUnit(sev_a, false)
            call SelectUnit(sev_a, true)
            call Sev_Log("ClearSelection")
            call ClearSelection()
            call Sev_Log("back")
            return 1.0
        endif
    elseif i == 6 then
        if n == 1 then
            set sev_b = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', sev_x + 600.0, sev_y, 0.0)
            call Sev_Make('htow', -500.0, 0.0)
            return 1.0
        elseif n == 2 then
            call Sev_Log("harvest")
            call IssueTargetOrder(sev_a, "harvest", sev_b)
            call Sev_Log("back")
            return 15.0
        endif
    endif
    return 0.0
endfunction

function Sev_Next takes nothing returns nothing
    local real wait = 0.0
    if sev_case >= 0 then
        set wait = Sev_Do(sev_case, sev_step)
        set sev_step = sev_step + 1
    endif
    if wait == 0.0 then
        set sev_case = sev_case + 1
        set sev_step = 0
        if sev_case > 6 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("silentevents.txt")
            return
        endif
        call Preload("PROBE clear")
        call Sev_Clear()
        call Preload("PROBE case " + I2S(sev_case) + " " + Sev_Title(sev_case))
        call TimerStart(sev_clock, 1000.0, false, null)
        set wait = 0.5
    endif
    call TimerStart(sev_wait, wait, false, function Sev_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set sev_clock = CreateTimer()
    set sev_wait = CreateTimer()
    set sev_x = GetStartLocationX(0)
    set sev_y = GetStartLocationY(0)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call Sev_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Sev_Order)
    call Sev_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Sev_Order)
    call Sev_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Sev_Order)
    call Sev_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Sev_Spell)
    call Sev_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Sev_Spell)
    call Sev_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Sev_Spell)
    call Sev_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Sev_Spell)
    call Sev_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Sev_Spell)
    call Sev_On(EVENT_PLAYER_UNIT_DEATH, function Sev_Death)
    call Sev_On(EVENT_PLAYER_UNIT_SELECTED, function Sev_Select)
    call Sev_On(EVENT_PLAYER_UNIT_DESELECTED, function Sev_Select)
    call Sev_Next()
endfunction
