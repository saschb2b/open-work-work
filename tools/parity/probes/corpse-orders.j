// PROBE (issue #3215): what a script's corpse orders do on a Meat Wagon: loadcorpse (852050), loadcorpseinstant (852053),
// unloadallcorpses (852054) and unload (852047). The map's own units go first. Every line has t, the hundredths of a second
// since the case's order, then
//   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST: the ability's rawcode, the target unit, the target point from the
//     case's middle and the wagon's GetUnitCurrentOrder
//   o, p, t: an order event without a target, at a point and at a target
//   L a unit was loaded, and which
//   back when the native that gave the order returns, with its answer
//   w every 0.1 s that something changed: the wagon's order, its x and y, and for corpses 1 to 3 "in" or x and y
// Cases: Cpo_Title. "cut" gives "stop" in an EFFECT event, "halt" 0.7 s into the unloading.
// Run: tools/oww.py parity corpse-orders --ensure --timeout 300
//
// globals
//     integer cpo_case = -1
//     integer cpo_step = 0
//     unit cpo_a = null
//     unit array cpo_u
//     real cpo_x = 0.0
//     real cpo_y = 0.0
//     timer cpo_clock = null
//     timer cpo_wait = null
//     timer cpo_look = null
//     string cpo_last = ""
//     boolean cpo_quiet = true
// endglobals

function Cpo_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(cpo_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Cpo_Name takes unit u returns string
    if u == null then
        return "none"
    elseif u == cpo_a then
        return "wagon"
    elseif u == cpo_u[1] then
        return "1"
    elseif u == cpo_u[2] then
        return "2"
    elseif u == cpo_u[3] then
        return "3"
    endif
    return "other"
endfunction

function Cpo_Code takes integer i returns string
    if i == 'Amel' then
        return "Amel"
    elseif i == 'Amed' then
        return "Amed"
    elseif i == 'Sch2' then
        return "Sch2"
    endif
    return I2S(i)
endfunction

function Cpo_At takes real x, real y returns string
    return I2S(R2I(x - cpo_x)) + "," + I2S(R2I(y - cpo_y))
endfunction

function Cpo_Order takes nothing returns nothing
    local string s = "o "
    if cpo_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
    endif
    call Cpo_Log(s + Cpo_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction

function Cpo_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    local string at = "none"
    if cpo_quiet then
        return
    endif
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
        set at = Cpo_At(GetSpellTargetX(), GetSpellTargetY())
    endif
    call Cpo_Log(s + Cpo_Code(GetSpellAbilityId()) + " at " + Cpo_Name(GetSpellTargetUnit()) + " " + at + " now " + I2S(GetUnitCurrentOrder(cpo_a)))
    if cpo_case == 10 and e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        call IssueImmediateOrder(cpo_a, "stop")
        call Cpo_Log("cut")
    endif
    set e = null
endfunction

function Cpo_Loaded takes nothing returns nothing
    if not cpo_quiet then
        call Cpo_Log("L " + Cpo_Name(GetLoadedUnit()) + " now " + I2S(GetUnitCurrentOrder(cpo_a)))
    endif
endfunction

function Cpo_Look takes nothing returns nothing
    local integer i = 1
    local string s
    if cpo_quiet or cpo_a == null then
        return
    endif
    set s = "w " + I2S(GetUnitCurrentOrder(cpo_a)) + " " + Cpo_At(GetUnitX(cpo_a), GetUnitY(cpo_a))
    loop
        exitwhen i > 3
        if cpo_u[i] != null then
            if IsUnitInTransport(cpo_u[i], cpo_a) then
                set s = s + " in"
            else
                set s = s + " " + Cpo_At(GetUnitX(cpo_u[i]), GetUnitY(cpo_u[i]))
            endif
        endif
        set i = i + 1
    endloop
    if s != cpo_last then
        set cpo_last = s
        call Cpo_Log(s)
    endif
endfunction

function Cpo_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Cpo_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Cpo_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 1
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Cpo_RemoveOne)
    call DestroyGroup(g)
    set g = null
    loop
        exitwhen i > 3
        if cpo_u[i] != null then
            call RemoveUnit(cpo_u[i])
        endif
        set cpo_u[i] = null
        set i = i + 1
    endloop
    set cpo_a = null
endfunction

function Cpo_Title takes integer i returns string
    if i < 8 then
        return SubString("near    far     instant all     empty   point   halt    living  ", i * 8, i * 8 + 8)
    endif
    return SubString("enemy   smart   cut     one     killed  auto    moved   nothing ", (i - 8) * 8, (i - 8) * 8 + 8)
endfunction

function Cpo_Back takes boolean ok returns nothing
    if ok then
        call Cpo_Log("back true")
    else
        call Cpo_Log("back false")
    endif
endfunction

function Cpo_Corpse takes integer i, real x, real y returns nothing
    set cpo_u[i] = CreateCorpse(Player(0), 'hfoo', cpo_x + x, cpo_y + y, 0.0)
endfunction

// The units of a case; the seconds until its order. The unloading cases have three corpses aboard by then.
function Cpo_Scene takes integer i returns real
    set cpo_a = CreateUnit(Player(0), 'umtw', cpo_x, cpo_y, 0.0)
    if i == 1 then
        call Cpo_Corpse(1, 500.0, 0.0)
    elseif i == 3 or i == 5 or i == 6 or i == 11 or i == 14 then
        call Cpo_Corpse(1, 100.0, 0.0)
        call Cpo_Corpse(2, 0.0, 100.0)
        call Cpo_Corpse(3, -100.0, 0.0)
        return 1.0
    elseif i == 7 then
        set cpo_u[1] = CreateUnit(Player(0), 'hfoo', cpo_x + 100.0, cpo_y, 0.0)
    elseif i == 8 then
        set cpo_u[1] = CreateCorpse(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', cpo_x + 100.0, cpo_y, 0.0)
    elseif i == 12 then
        set cpo_u[1] = CreateUnit(Player(0), 'hfoo', cpo_x + 300.0, cpo_y, 0.0)
        call KillUnit(cpo_u[1])
        return 2.0
    elseif i == 13 then
        call Cpo_Corpse(1, 400.0, 0.0)
    elseif i != 4 and i != 15 then
        call Cpo_Corpse(1, 100.0, 0.0)
    endif
    return 1.0
endfunction

function Cpo_Holds takes integer i returns boolean
    return i == 3 or i == 5 or i == 6 or i == 11 or i == 14
endfunction

// The case's order; the seconds until its next step.
function Cpo_First takes integer i returns real
    if i <= 1 or i == 7 or i == 8 or i == 10 or i == 12 then
        call Cpo_Back(IssueTargetOrder(cpo_a, "loadcorpse", cpo_u[1]))
    elseif i == 2 then
        call Cpo_Back(IssueTargetOrder(cpo_a, "loadcorpseinstant", cpo_u[1]))
    elseif i == 3 or i == 4 then
        call Cpo_Back(IssueImmediateOrder(cpo_a, "unloadallcorpses"))
    elseif i == 5 then
        call Cpo_Back(IssuePointOrder(cpo_a, "unloadallcorpses", cpo_x + 300.0, cpo_y))
    elseif i == 6 then
        call Cpo_Back(IssueImmediateOrder(cpo_a, "unloadallcorpses"))
        return 0.7
    elseif i == 9 then
        call Cpo_Back(IssueTargetOrder(cpo_a, "smart", cpo_u[1]))
    elseif i == 11 then
        call Cpo_Back(IssueTargetOrder(cpo_a, "unload", cpo_u[2]))
    elseif i == 13 then
        call Cpo_Back(IssueImmediateOrderById(cpo_a, 852051))
    elseif i == 14 then
        call Cpo_Back(IssueImmediateOrder(cpo_a, "unloadallcorpses"))
        return 0.7
    else
        call Cpo_Back(IssueImmediateOrder(cpo_a, "loadcorpse"))
    endif
    return 4.0
endfunction

function Cpo_Next takes nothing returns nothing
    local real wait = 0.0
    if cpo_case >= 0 and Cpo_Holds(cpo_case) and cpo_step < 3 then
        set cpo_step = cpo_step + 1
        call IssueTargetOrder(cpo_a, "loadcorpse", cpo_u[cpo_step])
        set wait = 2.0
    elseif cpo_case >= 0 and cpo_step <= 3 then
        set cpo_step = 4
        set cpo_quiet = false
        set cpo_last = ""
        call TimerStart(cpo_clock, 1000.0, false, null)
        call Cpo_Look()
        set wait = Cpo_First(cpo_case)
    elseif cpo_case == 6 and cpo_step == 4 then
        set cpo_step = 5
        call Cpo_Back(IssueImmediateOrder(cpo_a, "stop"))
        set wait = 2.0
    elseif cpo_case == 14 and cpo_step == 4 then
        set cpo_step = 5
        call Cpo_Back(IssuePointOrder(cpo_a, "move", cpo_x, cpo_y + 400.0))
        set wait = 3.0
    endif
    if wait == 0.0 then
        set cpo_quiet = true
        call Cpo_Clear()
        set cpo_case = cpo_case + 1
        set cpo_step = 0
        if cpo_case > 15 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("corpseorders.txt")
            return
        endif
        call Preload("PROBE case " + I2S(cpo_case) + " " + Cpo_Title(cpo_case))
        set wait = Cpo_Scene(cpo_case)
    endif
    call TimerStart(cpo_wait, wait, false, function Cpo_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set cpo_clock = CreateTimer()
    set cpo_wait = CreateTimer()
    set cpo_look = CreateTimer()
    set cpo_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set cpo_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Cpo_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Cpo_Order)
    call Cpo_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Cpo_Order)
    call Cpo_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Cpo_Order)
    call Cpo_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Cpo_Spell)
    call Cpo_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Cpo_Spell)
    call Cpo_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Cpo_Spell)
    call Cpo_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Cpo_Spell)
    call Cpo_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Cpo_Spell)
    call Cpo_On(EVENT_PLAYER_UNIT_LOADED, function Cpo_Loaded)
    call TimerStart(cpo_look, 0.1, true, function Cpo_Look)
    call Cpo_Next()
endfunction
