//===========================================================================
// PROBE (#3096, #3132): what the orders without a target and the nameless ids of order-table.j do beyond their answer.
// Every case makes a unit, gives it one order and logs the answer, the order events (o none, p point, t target, with the
// id), the current order in the call and the unit's place, order and damage done (hit) at 0.5, 1.5 and 3 s.
// Run: tools/oww.py parity order-bare --ensure --timeout 200
//
// globals
//     integer obr_case = -1
//     unit obr_unit = null
//     unit obr_foe = null
//     unit obr_own = null
//     unit obr_other = null
//     integer obr_look = 0
//     timer obr_wait = null
//     string obr_log = ""
//     boolean obr_back = false
//     real obr_x = 0.0
//     real obr_y = 0.0
// endglobals
//===========================================================================
function Obr_Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Obr_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = " o"
    if GetTriggerUnit() != obr_unit then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = " p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = " t"
    endif
    set s = s + I2S(GetIssuedOrderId())
    if GetOrderTargetDestructable() != null then
        set s = s + "tree"
    elseif GetOrderTargetUnit() != null then
        set s = s + UnitId2String(GetUnitTypeId(GetOrderTargetUnit()))
    endif
    if obr_back then
        call Obr_Log("later" + s)
    else
        set obr_log = obr_log + s
    endif
endfunction

function Obr_Hit takes nothing returns nothing
    if GetEventDamageSource() == obr_unit then
        call Obr_Log("hit " + I2S(GetUnitCurrentOrder(obr_unit)))
    else
        call Obr_Log("hit by " + UnitId2String(GetUnitTypeId(GetEventDamageSource())))
    endif
endfunction

function Obr_Where takes string s returns nothing
    if obr_case == 26 and IsUnitHidden(obr_own) then
        set s = s + " cargo inside"
    endif
    call Obr_Log(s + " x " + I2S(R2I(GetUnitX(obr_unit) + 5000.5) / 10 * 10 - 5000) + " now " + I2S(GetUnitCurrentOrder(obr_unit)))
endfunction

function Obr_Answer takes boolean b returns nothing
    if b then
        set obr_log = "true" + obr_log
    else
        set obr_log = "false" + obr_log
    endif
    set obr_back = true
    call Obr_Where(obr_log)
endfunction

function Obr_Make takes integer id returns nothing
    set obr_unit = CreateUnit(Player(0), id, -1000.0, 0.0, 0.0)
    call SetUnitState(obr_unit, UNIT_STATE_MANA, 500.0)
endfunction

function Obr_Foe takes real x returns nothing
    local trigger t = CreateTrigger()
    set obr_foe = CreateUnit(Player(1), 'hfoo', x, 0.0, 180.0)
    call PauseUnit(obr_foe, true)
    call TriggerRegisterUnitEvent(t, obr_foe, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Obr_Hit)
    set t = null
endfunction

// An own paused Footman whose hits are logged.
function Obr_Own takes real x returns nothing
    local trigger t = CreateTrigger()
    set obr_own = CreateUnit(Player(0), 'hfoo', x, 0.0, 180.0)
    call PauseUnit(obr_own, true)
    call TriggerRegisterUnitEvent(t, obr_own, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function Obr_Hit)
    set t = null
endfunction

function Obr_None takes integer id returns nothing
    call Obr_Answer(IssueImmediateOrderById(obr_unit, id))
endfunction

function Obr_Again takes integer id returns nothing
    set obr_log = ""
    set obr_back = false
    call Obr_None(id)
endfunction

function Obr_Mine takes real x returns nothing
    set obr_other = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x, 0.0, 270.0)
    call SetResourceAmount(obr_other, 5000)
    call Obr_Make('hpea')
    call Obr_None(852021)
    call Obr_Log("off by " + I2S(R2I(SquareRoot((GetUnitX(obr_other) + 1000.0) * (GetUnitX(obr_other) + 1000.0) + GetUnitY(obr_other) * GetUnitY(obr_other)))))
endfunction

function Obr_Point takes integer id, real x returns nothing
    call Obr_Answer(IssuePointOrderById(obr_unit, id, x, 0.0))
endfunction

function Obr_Target takes integer id, widget w returns nothing
    call Obr_Answer(IssueTargetOrderById(obr_unit, id, w))
endfunction

// A walking Footman gets an order without a target.
function Obr_Walking takes integer id returns nothing
    call Obr_Make('hfoo')
    call IssuePointOrder(obr_unit, "move", 0.0, 0.0)
    set obr_log = ""
    call Obr_None(id)
endfunction

function Obr_Do takes integer i returns boolean
    local real x = -1000.0
    if i == 0 then
        call Obr_Log("case walking move")
        call Obr_Walking(851986)
    elseif i == 1 then
        call Obr_Log("case walking 851973")
        call Obr_Walking(851973)
    elseif i == 2 then
        call Obr_Log("case walking 851987")
        call Obr_Walking(851987)
    elseif i == 3 then
        call Obr_Log("case walking 851991")
        call Obr_Walking(851991)
    elseif i == 4 then
        call Obr_Log("case 851970 foe 600")
        call Obr_Foe(-400.0)
        call Obr_Make('hfoo')
        call Obr_Target(851970, obr_foe)
    elseif i == 5 then
        call Obr_Log("case 851970 own 600")
        set obr_own = CreateUnit(Player(0), 'hfoo', -400.0, 0.0, 180.0)
        call PauseUnit(obr_own, true)
        call Obr_Make('hfoo')
        call Obr_Target(851970, obr_own)
    elseif i == 6 then
        call Obr_Log("case 851970 point, foe at 400")
        call Obr_Foe(-600.0)
        call Obr_Make('hfoo')
        call Obr_Point(851970, -200.0)
    elseif i == 7 then
        call Obr_Log("case 851988 foe 600")
        call Obr_Foe(-400.0)
        call Obr_Make('hfoo')
        call Obr_Target(851988, obr_foe)
    elseif i == 8 then
        call Obr_Log("case 851988 point, foe at 400")
        call Obr_Foe(-600.0)
        call Obr_Make('hfoo')
        call Obr_Point(851988, -200.0)
    elseif i == 9 then
        call Obr_Log("case 852460 foe 600")
        call Obr_Foe(-400.0)
        call Obr_Make('hfoo')
        call Obr_Target(852460, obr_foe)
    elseif i == 10 then
        call Obr_Log("case gold no mine")
        call Obr_Make('hpea')
        call Obr_None(852021)
    elseif i == 11 then
        call Obr_Log("case gold mine 500")
        set obr_other = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', -500.0, 0.0, 270.0)
        call SetResourceAmount(obr_other, 5000)
        call Obr_Make('hpea')
        call Obr_None(852021)
    elseif i == 12 then
        call Obr_Log("case gold mine 500 and hall")
        set obr_other = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', -500.0, 0.0, 270.0)
        call SetResourceAmount(obr_other, 5000)
        set obr_own = CreateUnit(Player(0), 'htow', -1600.0, 0.0, 270.0)
        call Obr_Make('hpea')
        call Obr_None(852021)
    elseif i == 13 then
        call Obr_Log("case lumber")
        call Obr_Make('hpea')
        call Obr_None(852022)
    elseif i == 14 then
        call Obr_Log("case hero without points 852000")
        call Obr_Make('Hpal')
        call UnitModifySkillPoints(obr_unit, -10)
        call Obr_None(852000)
    elseif i == 15 then
        call Obr_Log("case hero without points 851975")
        call Obr_Make('Hpal')
        call UnitModifySkillPoints(obr_unit, -10)
        call Obr_None(851975)
    elseif i == 16 then
        call Obr_Log("case gryphon 852290")
        call Obr_Make('hgry')
        call Obr_None(852290)
    elseif i == 17 then
        call Obr_Log("case destroyer 852290")
        call Obr_Make('ubsp')
        call Obr_None(852290)
    elseif i == 18 then
        call Obr_Log("case tower 851983")
        call Obr_Make('hgtw')
        call Obr_None(851983)
    elseif i == 19 then
        call Obr_Log("case tower 851986")
        call Obr_Make('hgtw')
        call Obr_None(851986)
    elseif i == 20 then
        call Obr_Log("case farm 851973")
        call Obr_Make('hhou')
        call Obr_None(851973)
    elseif i == 21 then
        call Obr_Log("case farm 851976")
        call Obr_Make('hhou')
        call Obr_None(851976)
    elseif i == 22 then
        call Obr_Log("case farm 851978")
        call Obr_Make('hhou')
        call Obr_None(851978)
    elseif i == 23 then
        call Obr_Log("case lumber mill 851976")
        call Obr_Make('hlum')
        call Obr_None(851976)
    elseif i == 24 then
        call Obr_Log("case lumber mill 851980")
        call Obr_Make('hlum')
        call Obr_None(851980)
    elseif i == 25 then
        call Obr_Log("case hall trains 851973")
        call Obr_Make('htow')
        call IssueImmediateOrderById(obr_unit, 'hpea')
        set obr_log = ""
        call Obr_None(851973)
    elseif i == 26 then
        call Obr_Log("case full zeppelin unloadall")
        set obr_own = CreateUnit(Player(0), 'hfoo', -1000.0, 100.0, 180.0)
        call Obr_Make('nzep')
        call IssueTargetOrder(obr_unit, "load", obr_own)
        set obr_look = -1
        return true
    elseif i == 27 then
        call Obr_Log("case stunned move")
        set obr_other = CreateUnit(Player(1), 'Hmkg', -800.0, 0.0, 180.0)
        call SelectHeroSkill(obr_other, 'AHtb')
        call Obr_Make('hfoo')
        call IssueTargetOrder(obr_other, "thunderbolt", obr_unit)
        set obr_look = -1
        return true
    elseif i == 28 then
        call Obr_Log("case paused move")
        call Obr_Make('hfoo')
        call PauseUnit(obr_unit, true)
        set obr_log = ""
        call Obr_None(851986)
    elseif i == 29 then
        call Obr_Log("case dead move")
        call Obr_Make('hfoo')
        call KillUnit(obr_unit)
        set obr_log = ""
        call Obr_None(851986)
    elseif i == 30 then
        call Obr_Log("case ally 852460")
        set obr_own = CreateUnit(Player(0), 'hfoo', -400.0, 0.0, 180.0)
        call Obr_Make('hfoo')
        call Obr_Target(852460, obr_own)
    elseif i == 31 then
        call Obr_Log("case 851970 own hurt")
        call Obr_Own(-400.0)
        call Obr_Make('hfoo')
        call Obr_Target(851970, obr_own)
    elseif i == 32 then
        call Obr_Log("case 851988 foe 1000")
        call Obr_Foe(0.0)
        call Obr_Make('hkni')
        call Obr_Target(851988, obr_foe)
    elseif i == 33 then
        call Obr_Log("case 851988 foe 300")
        call Obr_Foe(-700.0)
        call Obr_Make('hfoo')
        call Obr_Target(851988, obr_foe)
    elseif i == 34 then
        call Obr_Log("case 851988 own 600")
        call Obr_Own(-400.0)
        call Obr_Make('hfoo')
        call Obr_Target(851988, obr_own)
    elseif i == 35 then
        call Obr_Log("case 851988 foe 600 of a Rifleman")
        call Obr_Foe(-400.0)
        call Obr_Make('hrif')
        call Obr_Target(851988, obr_foe)
    elseif i == 36 then
        call Obr_Log("case 851988 point 400")
        call Obr_Make('hfoo')
        call Obr_Point(851988, -600.0)
    elseif i == 37 then
        call Obr_Log("case 851988 point 100")
        call Obr_Make('hfoo')
        call Obr_Point(851988, -900.0)
    elseif i == 38 then
        call Obr_Log("case 852460 own paused")
        call Obr_Own(-400.0)
        call Obr_Make('hfoo')
        call Obr_Target(852460, obr_own)
    elseif i == 39 then
        call Obr_Log("case walking 852460 own")
        call Obr_Own(-400.0)
        call Obr_Make('hfoo')
        call IssuePointOrder(obr_unit, "move", -1000.0, 800.0)
        set obr_log = ""
        call Obr_Target(852460, obr_own)
    elseif i == 40 then
        call Obr_Log("case walking repairon")
        call Obr_Make('hpea')
        call IssuePointOrder(obr_unit, "move", 0.0, 0.0)
        set obr_log = ""
        call Obr_None(852025)
        call Obr_Again(852025)
        call Obr_Again(852026)
    elseif i == 41 then
        call Obr_Log("case repair beside a hurt farm")
        set obr_own = CreateUnit(Player(0), 'hhou', -700.0, 0.0, 270.0)
        call SetUnitState(obr_own, UNIT_STATE_LIFE, 100.0)
        call Obr_Make('hpea')
        call Obr_None(852024)
    elseif i == 42 then
        call Obr_Log("case repairon beside a hurt farm")
        set obr_own = CreateUnit(Player(0), 'hhou', -700.0, 0.0, 270.0)
        call SetUnitState(obr_own, UNIT_STATE_LIFE, 100.0)
        call Obr_Make('hpea')
        call Obr_None(852025)
    elseif i == 43 then
        call Obr_Log("case lumber mill 851978")
        call Obr_Make('hlum')
        call Obr_None(851978)
    elseif i == 44 then
        call Obr_Log("case barracks 851978")
        call Obr_Make('hbar')
        call Obr_None(851978)
    elseif i == 45 then
        call Obr_Log("case merchant 851976")
        call Obr_Make('ngme')
        call Obr_None(851976)
    elseif i == 46 then
        call Obr_Log("case hall trains 851976")
        call Obr_Make('htow')
        call IssueImmediateOrderById(obr_unit, 'hpea')
        set obr_log = ""
        call Obr_None(851976)
    elseif i == 47 then
        call Obr_Log("case hall upgrades 851973")
        call Obr_Make('htow')
        call IssueImmediateOrderById(obr_unit, 'hkee')
        set obr_log = ""
        call Obr_None(851973)
    elseif i == 48 then
        call Obr_Log("case acolyte, haunted mine")
        set obr_other = CreateUnit(Player(0), 'ugol', -500.0, 0.0, 270.0)
        call SetResourceAmount(obr_other, 5000)
        call Obr_Make('uaco')
        call Obr_None(852021)
    elseif i == 49 then
        call Obr_Log("case wisp, entangled mine")
        set obr_other = CreateUnit(Player(0), 'egol', -500.0, 0.0, 270.0)
        call SetResourceAmount(obr_other, 5000)
        call Obr_Make('ewsp')
        call Obr_None(852021)
    elseif i == 50 then
        call Obr_Log("case tree of life, mine, 852148")
        set obr_other = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', -500.0, 0.0, 270.0)
        call SetResourceAmount(obr_other, 5000)
        call Obr_Make('etol')
        call Obr_None(852148)
    elseif i == 51 then
        call Obr_Log("case holding 851973")
        call Obr_Make('hfoo')
        call IssueImmediateOrder(obr_unit, "holdposition")
        set obr_log = ""
        call Obr_None(851973)
    elseif i == 52 then
        call Obr_Log("case walking 851975")
        call Obr_Make('hpea')
        call IssuePointOrder(obr_unit, "move", 0.0, 0.0)
        set obr_log = ""
        call Obr_None(851975)
    elseif i == 53 then
        call Obr_Log("case fights, then 851986")
        call Obr_Foe(-900.0)
        call Obr_Make('hfoo')
        call IssueTargetOrder(obr_unit, "attack", obr_foe)
        set obr_log = ""
        call Obr_None(851986)
    elseif i == 54 then
        call Obr_Log("case harvests, then 851986")
        call Obr_Make('hpea')
        call IssueImmediateOrder(obr_unit, "autoharvestlumber")
        set obr_log = ""
        call Obr_None(851986)
    elseif i == 55 then
        call Obr_Log("case 852460 own, who hurts it")
        call Obr_Own(-400.0)
        call Obr_Make('hfoo')
        call Obr_Target(852460, obr_own)
    elseif i == 56 then
        call Obr_Log("case 851988 foe 1000 of a Footman")
        call Obr_Foe(0.0)
        call Obr_Make('hfoo')
        call Obr_Target(851988, obr_foe)
    elseif i == 57 then
        call Obr_Log("case 851988 foe 600 of a Knight")
        call Obr_Foe(-400.0)
        call Obr_Make('hkni')
        call Obr_Target(851988, obr_foe)
    elseif i == 58 then
        call Obr_Log("case move foe 1000 of a Knight")
        call Obr_Foe(0.0)
        call Obr_Make('hkni')
        call Obr_Target(851986, obr_foe)
    elseif i == 59 then
        call Obr_Log("case site 851976")
        // Where a Farm has room.
        call Obr_Make('hhou')
        set obr_x = GetUnitX(obr_unit)
        set obr_y = GetUnitY(obr_unit)
        call RemoveUnit(obr_unit)
        set obr_unit = CreateUnit(Player(0), 'hpea', obr_x - 150.0, obr_y, 0.0)
        call IssueBuildOrderById(obr_unit, 'hhou', obr_x, obr_y)
        set obr_look = -1
        return true
    elseif i == 60 then
        call Obr_Log("case hall upgrades 851976")
        call Obr_Make('htow')
        call IssueImmediateOrderById(obr_unit, 'hkee')
        set obr_log = ""
        call Obr_None(851976)
    elseif i == 61 then
        call Obr_Log("case mill researches 851976")
        call Obr_Make('hlum')
        call IssueImmediateOrderById(obr_unit, 'Rhlh')
        set obr_log = ""
        call Obr_None(851976)
    elseif i == 62 then
        call Obr_Log("case farm 851983")
        call Obr_Make('hhou')
        call Obr_None(851983)
    elseif i == 63 then
        call Obr_Log("case hall trains 851978")
        call Obr_Make('htow')
        call IssueImmediateOrderById(obr_unit, 'hpea')
        set obr_log = ""
        call Obr_None(851978)
        call Obr_Again(851980)
    elseif i == 64 then
        call Obr_Log("case walking barracks order by a Peasant, 851994")
        call Obr_Make('hpea')
        call IssuePointOrder(obr_unit, "move", 0.0, 0.0)
        set obr_log = ""
        call Obr_None(851994)
    elseif i == 65 then
        call Obr_Log("case gold mine 1000")
        call Obr_Mine(0.0)
    elseif i == 66 then
        call Obr_Log("case gold mine 1500")
        call Obr_Mine(500.0)
    elseif i == 67 then
        call Obr_Log("case gold mine 2000")
        call Obr_Mine(1000.0)
    elseif i == 68 then
        call Obr_Log("case gold mine 3000")
        call Obr_Mine(2000.0)
    elseif i == 69 then
        call Obr_Log("case wagon 852052, 852051 twice, 852052")
        call Obr_Make('umtw')
        call Obr_None(852052)
        call Obr_Again(852051)
        call Obr_Again(852051)
        call Obr_Again(852052)
    elseif i == 70 then
        call Obr_Log("case upgrading hall 851978, 851980, 851986")
        call Obr_Make('htow')
        call IssueImmediateOrderById(obr_unit, 'hkee')
        set obr_log = ""
        call Obr_None(851978)
        call Obr_Again(851980)
        call Obr_Again(851986)
    elseif i == 71 then
        call Obr_Log("case fights, then 851973")
        call Obr_Foe(-900.0)
        call Obr_Make('hfoo')
        call IssueTargetOrder(obr_unit, "attack", obr_foe)
        set obr_log = ""
        call Obr_None(851973)
    elseif i == 72 then
        call Obr_Log("case fights, then 851983")
        call Obr_Foe(-900.0)
        call Obr_Make('hfoo')
        call IssueTargetOrder(obr_unit, "attack", obr_foe)
        set obr_log = ""
        call Obr_None(851983)
    elseif i == 73 then
        call Obr_Log("case fights, then 852460 own")
        call Obr_Foe(-900.0)
        call Obr_Make('hfoo')
        set obr_own = CreateUnit(Player(0), 'hfoo', -1300.0, 0.0, 0.0)
        call PauseUnit(obr_own, true)
        call IssueTargetOrder(obr_unit, "attack", obr_foe)
        set obr_log = ""
        call Obr_Target(852460, obr_own)
    elseif i == 74 then
        call Obr_Log("case a Priest fights, then heal")
        call Obr_Foe(-900.0)
        call Obr_Make('hmpr')
        call IssueImmediateOrder(obr_unit, "healoff")
        call IssueTargetOrder(obr_unit, "attack", obr_foe)
        set obr_log = ""
        call Obr_None(852063)
    elseif i == 75 then
        call Obr_Log("case a Sorceress fights, then slow")
        call Obr_Foe(-900.0)
        call Obr_Make('hsor')
        call IssueImmediateOrder(obr_unit, "slowoff")
        call IssueTargetOrder(obr_unit, "attack", obr_foe)
        set obr_log = ""
        call Obr_None(852075)
    elseif i == 76 then
        call Obr_Log("case idle beside a foe, 851986")
        call Obr_Foe(-900.0)
        call Obr_Make('hfoo')
        call Obr_None(851986)
    else
        return false
    endif
    return true
endfunction

// The Farm the Peasant began becomes the watched unit, which the Cancel order ends.
function Obr_Found takes nothing returns boolean
    if GetUnitTypeId(GetFilterUnit()) == 'hhou' then
        set obr_other = GetFilterUnit()
    endif
    return false
endfunction

function Obr_Site takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRange(g, obr_x, obr_y, 300.0, Filter(function Obr_Found))
    call DestroyGroup(g)
    set obr_own = obr_unit
    set obr_unit = obr_other
    set obr_other = null
    set obr_log = ""
    call Obr_None(851976)
    set g = null
endfunction

function Obr_Remove takes unit u returns nothing
    if u != null then
        call RemoveUnit(u)
    endif
endfunction

function Obr_Step takes nothing returns nothing
    if obr_look == 0 then
        set obr_look = 1
        if obr_case == 26 and not obr_back then
            call Obr_None(852048)
        elseif obr_case == 59 and not obr_back then
            call Obr_Site()
        elseif obr_case == 27 and not obr_back then
            call Obr_None(851986)
        endif
        call Obr_Where("at 0.5")
        call TimerStart(obr_wait, 1.0, false, function Obr_Step)
        return
    elseif obr_look == 1 then
        set obr_look = 2
        call Obr_Where("at 1.5")
        call TimerStart(obr_wait, 1.5, false, function Obr_Step)
        return
    elseif obr_look == 2 then
        call Obr_Where("at 3.0")
    endif
    call Obr_Remove(obr_unit)
    call Obr_Remove(obr_foe)
    call Obr_Remove(obr_own)
    call Obr_Remove(obr_other)
    set obr_unit = null
    set obr_foe = null
    set obr_own = null
    set obr_other = null
    set obr_case = obr_case + 1
    set obr_look = 0
    set obr_back = false
    set obr_log = ""
    if not Obr_Do(obr_case) then
        call Preload("PROBE done S end")
        call PreloadGenEnd("orderbare.txt")
        return
    endif
    if obr_look < 0 then
        set obr_look = 0
        set obr_log = ""
        call TimerStart(obr_wait, 1.5, false, function Obr_Step)
        return
    endif
    call TimerStart(obr_wait, 0.5, false, function Obr_Step)
endfunction

// Lost Temple's creeps would join in.
function Obr_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set g = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call Obr_Clear()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Obr_Event)
    set obr_look = 3
    set obr_wait = CreateTimer()
    call TimerStart(obr_wait, 0.5, false, function Obr_Step)
    set t = null
endfunction
