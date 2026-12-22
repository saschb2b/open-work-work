// PROBE (issue #3286): a script's "unload" at one unit in a hold: an Orc Burrow idle and in a fight, an Entangled Gold
// Mine and, to compare, a Goblin Zeppelin. The map's own units go first. Every line has t, the hundredths of a second
// since the case's order, then
//   o, p, t: an order event without a target, at a point and at a target: the unit, the order's id, the target and
//     GetUnitCurrentOrder of the unit
//   c, s, e, f, n: a spell event (CHANNEL, CAST, EFFECT, FINISH, ENDCAST) and its ability
//   back when the native that gave the order returns, with its answer
//   s whenever it changes, looked at every 0.02 s: the holder's order, which of the two units are aboard, their orders
//   a the holder begins an attack on the Footman, the first four
//   at where the two units and the holder are at the end, from the case's middle
// Cases: Buo_Title. The Burrow holds two Peons, in "last" one. "idle" has no enemy near; in the others a paused, hostile
// Footman stands 400 west of it, which it was ordered to attack, except in "acquire". "both" orders both Peons out in one
// call, "attack" orders the attack again right after the unload, "away" names a Peon that is not aboard, "stop" gives
// "stop" instead. "mine" lets one of two Wisps out, "zboth" both Footmen of a Zeppelin in one call. "zlater" gives the
// second order 0.3 s after the first. "zmove" and "zstop" are "zboth" with a "move" 1500 east or a "stop" right after;
// "zsame" orders the first Footman out twice, "zway" once from a Zeppelin on its way east. "wagon" orders both corpses
// of a Meat Wagon out in one call, "bdown" gives a Burrow "unload" and then "standdown". "maway" names a Wisp that is not
// in the mine. "zhold" and "zpause" are "zboth" with "holdposition" or PauseUnit right after.
// Run: tools/oww.py parity hold-unload-order --ensure --timeout 400
//
// globals
//     integer buo_case = -1
//     integer buo_step = 0
//     integer buo_shots = 0
//     unit buo_a = null
//     unit array buo_u
//     unit buo_foe = null
//     real buo_x = 0.0
//     real buo_y = 0.0
//     timer buo_clock = null
//     timer buo_wait = null
//     timer buo_tick = null
//     timer buo_late = null
//     string buo_last = ""
//     boolean buo_quiet = true
// endglobals

function Buo_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(R2I(TimerGetElapsed(buo_clock) * 100.0 + 0.5)) + " " + s)
endfunction

function Buo_Char takes integer i returns string
    if i >= 97 then
        return SubString("abcdefghijklmnopqrstuvwxyz", i - 97, i - 96)
    elseif i >= 65 then
        return SubString("ABCDEFGHIJKLMNOPQRSTUVWXYZ", i - 65, i - 64)
    endif
    return SubString("0123456789", i - 48, i - 47)
endfunction

function Buo_Code takes integer i returns string
    local string s = ""
    local integer n = 0
    if i == 0 then
        return "0"
    endif
    loop
        exitwhen n == 4
        set s = Buo_Char(i - (i / 256) * 256) + s
        set i = i / 256
        set n = n + 1
    endloop
    return s
endfunction

function Buo_Name takes unit u returns string
    if u == null then
        return "none"
    elseif u == buo_u[0] then
        return "u0"
    elseif u == buo_u[1] then
        return "u1"
    endif
    return Buo_Code(GetUnitTypeId(u))
endfunction

function Buo_Order takes nothing returns nothing
    local string s = "o "
    local string at = ""
    if buo_quiet then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t "
        set at = " at " + Buo_Name(GetOrderTargetUnit())
    endif
    call Buo_Log(s + Buo_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()) + at + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
endfunction

function Buo_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "n "
    if buo_quiet then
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
    call Buo_Log(s + Buo_Name(GetTriggerUnit()) + " " + Buo_Code(GetSpellAbilityId()))
    set e = null
endfunction

function Buo_Attacked takes nothing returns nothing
    if GetTriggerUnit() != buo_foe or GetAttacker() != buo_a then
        return
    endif
    call SetWidgetLife(buo_foe, 420.0)
    if buo_quiet or buo_shots >= 4 then
        return
    endif
    set buo_shots = buo_shots + 1
    call Buo_Log("a")
endfunction

function Buo_On takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Buo_In takes integer i returns string
    if buo_u[i] == null then
        return ""
    elseif IsUnitInTransport(buo_u[i], buo_a) then
        return " u" + I2S(i) + " in " + I2S(GetUnitCurrentOrder(buo_u[i]))
    endif
    return " u" + I2S(i) + " out " + I2S(GetUnitCurrentOrder(buo_u[i]))
endfunction

function Buo_Look takes nothing returns nothing
    local string s = "s now " + I2S(GetUnitCurrentOrder(buo_a)) + Buo_In(0) + Buo_In(1)
    if not buo_quiet and s != buo_last then
        set buo_last = s
        call Buo_Log(s)
    endif
endfunction

function Buo_Make takes integer id, real x, real y returns unit
    return CreateUnit(Player(0), id, buo_x + x, buo_y + y, 0.0)
endfunction

function Buo_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// A unit aboard is in no rect.
function Buo_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i > 1
        call RemoveUnit(buo_u[i])
        set buo_u[i] = null
        set i = i + 1
    endloop
    set buo_foe = null
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Buo_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Buo_Title takes integer i returns string
    if i < 5 then
        return SubString("idle    ordered acquire last    both    ", i * 8, i * 8 + 8)
    elseif i < 10 then
        return SubString("attack  away    stop    mine    zboth   ", (i - 5) * 8, (i - 5) * 8 + 8)
    elseif i < 15 then
        return SubString("zlater  zmove   zstop   zsame   zway    ", (i - 10) * 8, (i - 10) * 8 + 8)
    endif
    return SubString("wagon   bdown   maway   zhold   zpause  ", (i - 15) * 8, (i - 15) * 8 + 8)
endfunction

function Buo_Flies takes integer i returns boolean
    return (i >= 9 and i <= 14) or i >= 18
endfunction

function Buo_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set buo_a = GetEnumUnit()
    endif
endfunction

// The units of a case; the seconds until its second step.
function Buo_Scene takes integer i returns real
    local unit u
    if i == 8 or i == 17 then
        set u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', buo_x, buo_y, 270.0)
        call SetResourceAmount(u, 5000)
        call IssueTargetOrder(Buo_Make('etol', 0.0, 640.0), "entangleinstant", u)
        set buo_u[0] = Buo_Make('ewsp', 400.0, 0.0)
        set buo_u[1] = Buo_Make('ewsp', 400.0, 100.0)
        set u = null
        return 6.0
    elseif Buo_Flies(i) then
        set buo_a = Buo_Make('nzep', 0.0, 0.0)
        set buo_u[0] = Buo_Make('hfoo', 100.0, 0.0)
        set buo_u[1] = Buo_Make('hfoo', 0.0, 100.0)
        call IssueTargetOrder(buo_a, "load", buo_u[0])
        return 1.0
    elseif i == 15 then
        set buo_a = Buo_Make('umtw', 0.0, 0.0)
        set buo_u[0] = CreateCorpse(Player(0), 'hfoo', buo_x + 100.0, buo_y, 0.0)
        set buo_u[1] = CreateCorpse(Player(0), 'hfoo', buo_x + 100.0, buo_y + 40.0, 0.0)
        call IssueTargetOrder(buo_a, "loadcorpse", buo_u[0])
        return 2.0
    endif
    set buo_a = Buo_Make('otrb', 0.0, 0.0)
    set buo_u[0] = Buo_Make('opeo', 220.0, 0.0)
    call IssueTargetOrder(buo_u[0], "smart", buo_a)
    if i == 6 then
        set buo_u[1] = Buo_Make('opeo', 0.0, 500.0)
    elseif i != 3 then
        set buo_u[1] = Buo_Make('opeo', 0.0, 220.0)
        call IssueTargetOrder(buo_u[1], "smart", buo_a)
    endif
    return 3.0
endfunction

// The fight, the mine's Wisps and the Zeppelin's second Footman; the seconds until the order.
function Buo_Ready takes integer i returns real
    local group g
    if i == 0 or i == 16 then
        return 1.0
    elseif i == 15 then
        call IssueTargetOrder(buo_a, "loadcorpse", buo_u[1])
        return 2.0
    elseif i == 8 or i == 17 then
        set g = CreateGroup()
        call GroupEnumUnitsInRange(g, buo_x, buo_y, 1000.0, null)
        call ForGroup(g, function Buo_FindMine)
        call DestroyGroup(g)
        set g = null
        call IssueTargetOrder(buo_u[0], "harvest", buo_a)
        if i == 8 then
            call IssueTargetOrder(buo_u[1], "harvest", buo_a)
        endif
        return 5.0
    elseif Buo_Flies(i) then
        call IssueTargetOrder(buo_a, "load", buo_u[1])
        return 1.5
    endif
    set buo_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', buo_x - 400.0, buo_y, 0.0)
    call PauseUnit(buo_foe, true)
    if i != 2 then
        call IssueTargetOrder(buo_a, "attack", buo_foe)
    endif
    return 4.0
endfunction

function Buo_Back takes boolean ok returns nothing
    local string s = "back false"
    if ok then
        set s = "back true"
    endif
    call Buo_Log(s + " now " + I2S(GetUnitCurrentOrder(buo_a)) + Buo_In(0) + Buo_In(1))
endfunction

function Buo_Later takes nothing returns nothing
    call Buo_Back(IssueTargetOrder(buo_a, "unload", buo_u[1]))
endfunction

function Buo_First takes integer i returns nothing
    if i == 7 then
        call Buo_Back(IssueImmediateOrder(buo_a, "stop"))
        return
    elseif i == 6 or i == 17 then
        call Buo_Back(IssueTargetOrder(buo_a, "unload", buo_u[1]))
        return
    endif
    if i == 14 then
        call IssuePointOrder(buo_a, "move", buo_x + 1500.0, buo_y)
    endif
    call Buo_Back(IssueTargetOrder(buo_a, "unload", buo_u[0]))
    if i == 4 or i == 9 or i == 11 or i == 12 or i == 15 or i >= 18 then
        call Buo_Back(IssueTargetOrder(buo_a, "unload", buo_u[1]))
    endif
    if i == 5 then
        call Buo_Back(IssueTargetOrder(buo_a, "attack", buo_foe))
    elseif i == 10 then
        call TimerStart(buo_late, 0.3, false, function Buo_Later)
    elseif i == 11 then
        call Buo_Back(IssuePointOrder(buo_a, "move", buo_x + 1500.0, buo_y))
    elseif i == 12 then
        call Buo_Back(IssueImmediateOrder(buo_a, "stop"))
    elseif i == 13 then
        call Buo_Back(IssueTargetOrder(buo_a, "unload", buo_u[0]))
    elseif i == 16 then
        call Buo_Back(IssueImmediateOrder(buo_a, "standdown"))
    elseif i == 18 then
        call Buo_Back(IssueImmediateOrder(buo_a, "holdposition"))
    elseif i == 19 then
        call PauseUnit(buo_a, true)
    endif
endfunction

function Buo_At takes unit u, string s returns string
    return s + I2S(R2I(GetUnitX(u) - buo_x)) + "," + I2S(R2I(GetUnitY(u) - buo_y))
endfunction

function Buo_End takes nothing returns nothing
    call Buo_Log(Buo_At(buo_u[0], "at u0 ") + Buo_At(buo_u[1], " u1 ") + Buo_At(buo_a, " holder "))
endfunction

function Buo_Next takes nothing returns nothing
    local real wait = 0.0
    if buo_case >= 0 and buo_step == 0 then
        set buo_step = 1
        set wait = Buo_Ready(buo_case)
    elseif buo_case >= 0 and buo_step == 1 then
        set buo_step = 2
        set buo_shots = 0
        set buo_last = "s now " + I2S(GetUnitCurrentOrder(buo_a)) + Buo_In(0) + Buo_In(1)
        call TimerStart(buo_clock, 1000.0, false, null)
        call Buo_Log("before " + buo_last)
        set buo_quiet = false
        call Buo_First(buo_case)
        set wait = 8.0
    elseif buo_case >= 0 then
        call Buo_End()
    endif
    if wait == 0.0 then
        set buo_quiet = true
        call Buo_Clear()
        set buo_case = buo_case + 1
        set buo_step = 0
        if buo_case > 19 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("holdunloadorder.txt")
            return
        endif
        call Preload("PROBE case " + I2S(buo_case) + " " + Buo_Title(buo_case))
        set wait = Buo_Scene(buo_case)
    endif
    call TimerStart(buo_wait, wait, false, function Buo_Next)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set buo_clock = CreateTimer()
    set buo_wait = CreateTimer()
    set buo_tick = CreateTimer()
    set buo_late = CreateTimer()
    set buo_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set buo_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, function Buo_Order)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Buo_Order)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Buo_Order)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Buo_Spell)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, function Buo_Spell)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Buo_Spell)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, function Buo_Spell)
    call Buo_On(Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Buo_Spell)
    call Buo_On(Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, function Buo_Attacked)
    call TimerStart(buo_tick, 0.02, true, function Buo_Look)
    call Buo_Next()
endfunction
