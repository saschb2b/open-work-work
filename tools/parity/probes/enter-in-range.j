//===========================================================================
// PROBE (issue #3045): does a unit that comes into play beside a watched one raise EVENT_UNIT_IN_RANGE, and when. A
// Footman of Player 0 has a TriggerRegisterUnitInRange of 600 on it. Each case brings one unit into play inside that
// range: CreateUnit, a Water Elemental, a trained Peasant, a Footman moved in from outside, one shown again, a Hero
// revived, a Graveyard's corpse, a Phoenix's egg, a hired Zeppelin and a Haunted Gold Mine by script. Logged in order with the seconds since the case
// began: the range filter (f) and action (range), the map-wide region's enter filter (m) and action (enter), the
// summon, train and sell events, and "back" when the native returns. "scene" lists what stands there when the range
// is registered, five seconds before the case begins, "end" what stands there last. A "+" marks a unit without life.
// Run: tools/oww.py parity tools/parity/probes/enter-in-range.j --record --timeout 300
//
// globals
//         integer eir_case = 0
//         integer eir_line = 0
//         boolean eir_quiet = true
//         timer eir_clock = null
//         unit eir_watch = null
//         unit eir_a = null
//         real eir_x = 0.0
//         real eir_y = 0.0
// endglobals
//===========================================================================
function Eir_Log takes string s returns nothing
    if not eir_quiet then
        set eir_line = eir_line + 1
        call Preload("PROBE " + I2S(eir_line) + " t=" + R2SW(TimerGetElapsed(eir_clock), 1, 1) + " " + s)
    endif
endfunction

function Eir_Name takes unit u returns string
    if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 then
        return UnitId2String(GetUnitTypeId(u)) + "+"
    endif
    return UnitId2String(GetUnitTypeId(u))
endfunction

function Eir_List takes nothing returns nothing
    call Eir_Log("has " + Eir_Name(GetEnumUnit()))
endfunction

function Eir_Show takes string s returns nothing
    local group g = CreateGroup()
    call Eir_Log(s)
    call GroupEnumUnitsInRange(g, eir_x, eir_y, 1000.0, null)
    call ForGroup(g, function Eir_List)
    call DestroyGroup(g)
endfunction

function Eir_Map takes nothing returns boolean
    call Eir_Log("m " + Eir_Name(GetFilterUnit()))
    return true
endfunction

function Eir_Sold takes nothing returns nothing
    call Eir_Log("sold " + Eir_Name(GetSoldUnit()))
endfunction

function Eir_Filter takes nothing returns boolean
    call Eir_Log("f " + Eir_Name(GetFilterUnit()))
    return true
endfunction

function Eir_Range takes nothing returns nothing
    call Eir_Log("range " + Eir_Name(GetTriggerUnit()))
endfunction

function Eir_Enter takes nothing returns nothing
    call Eir_Log("enter " + Eir_Name(GetTriggerUnit()))
endfunction

function Eir_Summon takes nothing returns nothing
    call Eir_Log("summon " + Eir_Name(GetSummonedUnit()))
endfunction

function Eir_Trained takes nothing returns nothing
    call Eir_Log("trained " + Eir_Name(GetTrainedUnit()))
endfunction

function Eir_Make takes integer id, real x, real y returns unit
    return CreateUnit(Player(0), id, eir_x + x, eir_y + y, 270.0)
endfunction

function Eir_Act takes nothing returns nothing
    set eir_quiet = false
    call TimerStart(eir_clock, 1000.0, false, null)
    call Preload("PROBE case " + I2S(eir_case) + " " + SubString("create  summon  train   move    show    revive  grave   egg     hire    blight  ", eir_case * 8, eir_case * 8 + 8))
    if eir_case == 0 then
        call Eir_Make('hfoo', 150.0, 0.0)
    elseif eir_case == 1 then
        call IssueImmediateOrder(eir_a, "waterelemental")
    elseif eir_case == 2 then
        call IssueImmediateOrderById(eir_a, 'hpea')
    elseif eir_case == 3 then
        call SetUnitPosition(eir_a, eir_x + 150.0, eir_y)
    elseif eir_case == 4 then
        call ShowUnit(eir_a, true)
    elseif eir_case == 5 then
        call ReviveHero(eir_a, eir_x + 150.0, eir_y, false)
    elseif eir_case == 7 then
        call KillUnit(eir_a)
    elseif eir_case == 8 then
        if not IssueNeutralImmediateOrderById(Player(0), eir_a, 'nzep') then
            call Eir_Log("refused")
        endif
    elseif eir_case == 9 then
        call CreateBlightedGoldmine(Player(0), eir_x, eir_y, 270.0)
    endif
    call Eir_Log("back")
endfunction

function Eir_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Eir_RemoveAll takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Eir_RemoveOne)
    call DestroyGroup(g)
endfunction

function Eir_Next takes nothing returns nothing
    local trigger t
    if eir_line > 0 then
        call Eir_Show("end")
        set eir_quiet = true
        set eir_case = eir_case + 1
    endif
    call Eir_RemoveAll()
    if eir_case > 9 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("enterinrange3045.txt")
        return
    endif
    set eir_a = null
    if eir_case == 1 then
        set eir_a = Eir_Make('Hamg', 0.0, 200.0)
        call SelectHeroSkill(eir_a, 'AHwe')
        call SetUnitState(eir_a, UNIT_STATE_MANA, 1000.0)
    elseif eir_case == 2 then
        set eir_a = Eir_Make('htow', 0.0, 0.0)
    elseif eir_case == 3 then
        set eir_a = Eir_Make('hfoo', 1500.0, 0.0)
    elseif eir_case == 4 then
        set eir_a = Eir_Make('hfoo', 150.0, 0.0)
        call ShowUnit(eir_a, false)
    elseif eir_case == 5 then
        set eir_a = Eir_Make('Hamg', 1500.0, 0.0)
        call KillUnit(eir_a)
    elseif eir_case == 6 then
        set eir_a = Eir_Make('ugrv', 0.0, 128.0)
    elseif eir_case == 7 then
        set eir_a = Eir_Make('hphx', 0.0, 0.0)
    elseif eir_case == 8 then
        set eir_a = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngad', eir_x, eir_y + 64.0, 270.0)
        call AddUnitToStock(eir_a, 'nzep', 1, 1)
    endif
    set eir_watch = Eir_Make('hfoo', 0.0, -200.0)
    set eir_quiet = false
    call Eir_Show("scene")
    set t = CreateTrigger()
    call TriggerRegisterUnitInRange(t, eir_watch, 600.0, Filter(function Eir_Filter))
    call TriggerAddAction(t, function Eir_Range)
    call TimerStart(CreateTimer(), 5.0, false, function Eir_Act)
    if eir_case == 2 or eir_case == 6 or eir_case == 7 then
        call TimerStart(CreateTimer(), 23.0, false, function Eir_Next)
    else
        call TimerStart(CreateTimer(), 8.0, false, function Eir_Next)
    endif
endfunction

function Eir_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local region r = CreateRegion()
    call PreloadGenStart()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    set eir_x = GetStartLocationX(GetPlayerStartLocation(Player(0)))
    set eir_y = GetStartLocationY(GetPlayerStartLocation(Player(0)))
    set eir_clock = CreateTimer()
    call RegionAddRect(r, GetWorldBounds())
    call TriggerRegisterEnterRegion(t, r, Filter(function Eir_Map))
    call TriggerAddAction(t, function Eir_Enter)
    call Eir_On(EVENT_PLAYER_UNIT_SUMMON, function Eir_Summon)
    call Eir_On(EVENT_PLAYER_UNIT_TRAIN_FINISH, function Eir_Trained)
    call Eir_On(EVENT_PLAYER_UNIT_SELL, function Eir_Sold)
    call TimerStart(CreateTimer(), 0.5, false, function Eir_Next)
endfunction
