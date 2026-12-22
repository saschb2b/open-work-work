// PROBE (issue #3201): the spell events 1.29.2 raises for a worker's repair, building and harvest. The map's own units go
// first. Every line has t, the hundredths of a second since the case's order, then
//   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST: the unit, the ability's rawcode, GetSpellTargetUnit, the target
//     point from the case's middle ("0,0 of the map" reads none) and GetUnitCurrentOrder of the unit
//   o, p, t: an order event without a target, at a point and at a target
//   d a death, b a construction begun, B one finished
//   back when the native that gave the order returns, with its answer
// Cases: Wse_Title. "cut" gives "stop" in the EFFECT event, as a map that limits repairs does.
// Run: tools/oww.py parity work-spell-events --ensure --timeout 300
//
// globals
//     integer wse_case = -1
//     integer wse_step = 0
//     unit wse_a = null
//     unit wse_b = null
//     unit wse_site = null
//     real wse_x = 0.0
//     real wse_y = 0.0
//     timer wse_clock = null
//     timer wse_wait = null
//     boolean wse_quiet = true
//     destructable wse_tree = null
//     real wse_best = 0.0
// endglobals

function Wse_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(wse_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Wse_Char takes integer i returns string
    if i >= 97 then
        return SubString("abcdefghijklmnopqrstuvwxyz", i - 97, i - 96)
    elseif i >= 65 then
        return SubString("ABCDEFGHIJKLMNOPQRSTUVWXYZ", i - 65, i - 64)
    endif
    return SubString("0123456789", i - 48, i - 47)
endfunction

function Wse_Code takes integer i returns string
    local string s = ""
    local integer n = 0
    if i == 0 then
        return "0"
    endif
    loop
        exitwhen n == 4
        set s = Wse_Char(i - (i / 256) * 256) + s
        set i = i / 256
        set n = n + 1
    endloop
    return s
endfunction

function Wse_Name takes unit u returns string
    if u == null then
        return "none"
    endif
    return Wse_Code(GetUnitTypeId(u))
endfunction

function Wse_Order takes nothing returns nothing
    local string s = "o "
    if wse_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Wse_Log(s + Wse_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction

function Wse_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    local string at = "none"
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "c "
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "s "
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "e "
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "f "
    endif
    if GetSpellTargetX() != 0.0 or GetSpellTargetY() != 0.0 then
        set at = I2S(R2I(GetSpellTargetX() - wse_x)) + "," + I2S(R2I(GetSpellTargetY() - wse_y))
    endif
    set s = s + Wse_Name(GetTriggerUnit()) + " " + Wse_Code(GetSpellAbilityId()) + " at " + Wse_Name(GetSpellTargetUnit())
    if GetSpellTargetDestructable() != null then
        set s = s + " tree"
        set at = "there"
    endif
    call Wse_Log(s + " " + at + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    if wse_case == 7 and e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        call IssueImmediateOrder(GetTriggerUnit(), "stop")
        call Wse_Log("cut")
    endif
    set e = null
endfunction

function Wse_Death takes nothing returns nothing
    call Wse_Log("d " + Wse_Name(GetTriggerUnit()))
endfunction

function Wse_Begun takes nothing returns nothing
    set wse_site = GetConstructingStructure()
    if wse_site == null then
        set wse_site = GetTriggerUnit()
    endif
    call Wse_Log("b " + Wse_Name(wse_site))
endfunction

function Wse_Built takes nothing returns nothing
    call Wse_Log("B " + Wse_Name(GetConstructedStructure()))
endfunction

function Wse_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Wse_Make takes integer id, real x, real y returns unit
    return CreateUnit(Player(0), id, wse_x + x, wse_y + y, 0.0)
endfunction

function Wse_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Wse_Clear takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Wse_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Wse_Title takes integer i returns string
    if i < 10 then
        return SubString("near    far     stopped walking moved   smart   auto    cut     killed  razed   ", i * 8, i * 8 + 8)
    endif
    if i >= 20 then
        return SubString("again   removed siterazesitestopmended  broke   attacks ", (i - 20) * 8, (i - 20) * 8 + 8)
    endif
    return SubString("peon    acolyte wisp    build   help    peonbuildacobuildwispbuigold    tree    ", (i - 10) * 8, (i - 10) * 8 + 8)
endfunction

function Wse_TreeEnum takes nothing returns nothing
    local destructable d = GetEnumDestructable()
    local real dx = GetDestructableX(d) - wse_x
    local real dy = GetDestructableY(d) - wse_y
    if GetDestructableLife(d) > 0.0 and GetDestructableTypeId(d) == 'LTlt' and (wse_tree == null or dx * dx + dy * dy < wse_best) then
        set wse_tree = d
        set wse_best = dx * dx + dy * dy
    endif
    set d = null
endfunction

function Wse_Back takes boolean ok returns nothing
    if ok then
        call Wse_Log("back true")
    else
        call Wse_Log("back false")
    endif
endfunction

function Wse_Where takes string s returns nothing
    call Wse_Log(s + " now " + I2S(GetUnitCurrentOrder(wse_a)) + " life " + I2S(R2I(GetUnitState(wse_b, UNIT_STATE_LIFE))))
endfunction

// A worker of a building with `life` less than its full life.
function Wse_Pair takes integer worker, real x, integer building, real missing returns nothing
    set wse_b = Wse_Make(building, 256.0, 0.0)
    set wse_a = Wse_Make(worker, x, 0.0)
    call SetUnitState(wse_b, UNIT_STATE_LIFE, GetUnitState(wse_b, UNIT_STATE_MAX_LIFE) - missing)
endfunction

function Wse_Scene takes integer i returns nothing
    set wse_a = null
    set wse_b = null
    set wse_site = null
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    if i == 0 or i == 5 or i == 6 then
        call Wse_Pair('hpea', 140.0, 'hhou', 15.0)
    elseif i == 1 or i == 3 then
        call Wse_Pair('hpea', -300.0, 'hhou', 15.0)
    elseif i <= 9 or i == 20 or i == 21 or i >= 24 then
        call Wse_Pair('hpea', 140.0, 'hhou', 300.0)
    elseif i == 10 then
        call Wse_Pair('opeo', 140.0, 'otrb', 15.0)
    elseif i == 11 then
        call Wse_Pair('uaco', 140.0, 'uzig', 15.0)
    elseif i == 12 then
        call Wse_Pair('ewsp', 140.0, 'emow', 15.0)
    elseif i == 13 or i == 14 or i == 22 or i == 23 then
        set wse_a = Wse_Make('hpea', 0.0, 0.0)
        if i == 14 then
            set wse_b = Wse_Make('hpea', 0.0, 200.0)
        endif
    elseif i == 15 then
        set wse_a = Wse_Make('opeo', 0.0, 0.0)
    elseif i == 16 then
        call SetBlight(Player(0), wse_x + 256.0, wse_y, 512.0, true)
        set wse_a = Wse_Make('uaco', 0.0, 0.0)
    elseif i == 17 then
        set wse_a = Wse_Make('ewsp', 0.0, 0.0)
    elseif i == 18 then
        set wse_b = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', wse_x + 512.0, wse_y, 270.0)
        call SetResourceAmount(wse_b, 5000)
        call Wse_Make('htow', -256.0, 0.0)
        set wse_a = Wse_Make('hpea', 256.0, 0.0)
    else
        set wse_a = Wse_Make('hpea', GetDestructableX(wse_tree) - wse_x, GetDestructableY(wse_tree) - wse_y)
        call Wse_Make('htow', 0.0, 0.0)
    endif
endfunction

function Wse_First takes integer i returns real
    if i <= 4 or (i >= 7 and i <= 10) or i == 20 or i == 21 or i >= 24 then
        call Wse_Back(IssueTargetOrder(wse_a, "repair", wse_b))
        if i == 3 then
            return 0.5
        elseif i == 2 or i == 4 or i == 8 or i == 9 or i >= 20 then
            return 1.0
        endif
        return 5.0
    elseif i == 5 then
        call Wse_Back(IssueTargetOrder(wse_a, "smart", wse_b))
    elseif i == 6 then
        call Wse_Back(IssueImmediateOrder(wse_a, "repairon"))
    elseif i == 11 then
        call Wse_Back(IssueTargetOrder(wse_a, "restoration", wse_b))
    elseif i == 12 then
        call Wse_Back(IssueTargetOrder(wse_a, "renew", wse_b))
    elseif i == 13 or i == 14 or i == 22 or i == 23 then
        call Wse_Back(IssueBuildOrderById(wse_a, 'hhou', wse_x + 256.0, wse_y))
        return 3.0
    elseif i == 15 then
        call Wse_Back(IssueBuildOrderById(wse_a, 'otrb', wse_x + 256.0, wse_y))
        return 3.0
    elseif i == 16 then
        call Wse_Back(IssueBuildOrderById(wse_a, 'uzig', wse_x + 256.0, wse_y))
        return 3.0
    elseif i == 17 then
        call Wse_Back(IssueBuildOrderById(wse_a, 'emow', wse_x + 256.0, wse_y))
        return 3.0
    elseif i == 18 then
        call Wse_Back(IssueTargetOrder(wse_a, "harvest", wse_b))
        return 10.0
    else
        call Wse_Back(IssueTargetDestructableOrder(wse_a, "harvest", wse_tree))
        return 4.0
    endif
    return 5.0
endfunction

function Wse_Second takes integer i returns real
    call Wse_Where("then")
    if i == 2 or i == 3 then
        call Wse_Back(IssueImmediateOrder(wse_a, "stop"))
        return 1.0
    elseif i == 4 then
        call Wse_Back(IssuePointOrder(wse_a, "move", wse_x - 300.0, wse_y))
        return 1.0
    elseif i == 8 then
        call KillUnit(wse_a)
        call Wse_Log("back")
        return 1.0
    elseif i == 9 then
        call KillUnit(wse_b)
        call Wse_Log("back")
        return 1.0
    elseif i == 14 then
        call Wse_Back(IssueTargetOrder(wse_b, "repair", wse_site))
        return 3.0
    elseif i == 13 or (i >= 15 and i <= 17) then
        call UnitSetConstructionProgress(wse_site, 96)
        return 4.0
    elseif i == 19 then
        call Wse_Back(IssueImmediateOrder(wse_a, "returnresources"))
        return 3.0
    elseif i == 20 then
        call Wse_Back(IssueTargetOrder(wse_a, "repair", wse_b))
        return 0.5
    elseif i == 21 then
        call RemoveUnit(wse_a)
        call Wse_Log("back")
        return 0.5
    elseif i == 22 then
        call KillUnit(wse_site)
        call Wse_Log("back")
        return 0.5
    elseif i == 23 then
        call Wse_Back(IssueImmediateOrderById(wse_site, 851976))
        return 0.5
    elseif i == 24 then
        call SetUnitState(wse_b, UNIT_STATE_LIFE, GetUnitState(wse_b, UNIT_STATE_MAX_LIFE))
        call Wse_Log("back")
        return 0.5
    elseif i == 25 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 0)
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 0)
        call Wse_Log("back")
        return 2.0
    elseif i == 26 then
        call Wse_Back(IssuePointOrder(wse_a, "attack", wse_x - 300.0, wse_y))
        return 0.5
    endif
    return 0.0
endfunction

function Wse_Third takes integer i returns real
    if i == 14 then
        call Wse_Where("last")
        call UnitSetConstructionProgress(wse_site, 96)
        return 4.0
    endif
    return 0.0
endfunction

function Wse_Next takes nothing returns nothing
    local real wait = 0.0
    if wse_case >= 0 then
        if wse_step == 0 then
            set wse_quiet = false
            call TimerStart(wse_clock, 1000.0, false, null)
            set wait = Wse_First(wse_case)
        elseif wse_step == 1 then
            set wait = Wse_Second(wse_case)
        elseif wse_step == 2 then
            set wait = Wse_Third(wse_case)
        endif
        set wse_step = wse_step + 1
        if wait == 0.0 then
            call Wse_Where("end")
        endif
    endif
    if wait == 0.0 then
        set wse_quiet = true
        call Wse_Clear()
        set wse_case = wse_case + 1
        set wse_step = 0
        if wse_case > 26 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("workspellevents.txt")
            return
        endif
        call Preload("PROBE case " + I2S(wse_case) + " " + Wse_Title(wse_case))
        call TimerStart(wse_clock, 1000.0, false, null)
        call Wse_Scene(wse_case)
        set wait = 1.0
    endif
    call TimerStart(wse_wait, wait, false, function Wse_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set wse_clock = CreateTimer()
    set wse_wait = CreateTimer()
    set wse_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set wse_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call EnumDestructablesInRect(GetWorldBounds(), null, function Wse_TreeEnum)
    call Wse_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Wse_Order)
    call Wse_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Wse_Order)
    call Wse_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Wse_Order)
    call Wse_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Wse_Spell)
    call Wse_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Wse_Spell)
    call Wse_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Wse_Spell)
    call Wse_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Wse_Spell)
    call Wse_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Wse_Spell)
    call Wse_On(EVENT_PLAYER_UNIT_DEATH, function Wse_Death)
    call Wse_On(EVENT_PLAYER_UNIT_CONSTRUCT_START, function Wse_Begun)
    call Wse_On(EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, function Wse_Built)
    call Wse_Next()
endfunction
