// When an undead's Ghouls leave the trees: for an attacker of the town, and for a wave (#3395). And whom SetSlowChopping
// leaves with that wave.
// A melee script's settings and a wood pass every two seconds, as undead.ai asks for one every one to three. Points are
// relative to the computer's start location: its Necropolis stands there, the home of the defence captain is (256,288), that
// of the attack captain (-500,250). The enemy is a paused Footman who comes 10 s into the scene, 1500 west of the home. His
// hits at the Necropolis are scripted, 20 damage each, one a second from 10.5 on.
//   1   three Ghouls, six hits
//   2   three Ghouls, one hit
//   3   two Ghouls and two Abominations, six hits
//   4   three Ghouls. SetSlowChopping, and AddAssault takes two on their first way to the trees, at 2 s. Six hits
//   5   three Peasants, six hits
//   6   three Ghouls, no enemy. SetSlowChopping, and from 8 s on, with lumber in their hands, the script asks for all three
//       each second as common.ai's FormGroup does. Both end at 18 s
// Rows, each second and at a change: the script's answers, the size of the attack captain's group and where the units are
// (after a unit A AImove, a attack, m move, s smart, h harvest, + another order, nothing for none), every order a unit gets,
// whom it acquires, and the hits.
// Run with: python3 tools/oww.py parity ai-wood-threat --timeout 1200 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-wood-threat.ai=tools/parity/probes/ai-wood-threat.ai
// globals
//     integer wt_scene = 1
//     integer wt_step = 0
//     integer wt_last = -1
//     integer wt_polls = 0
//     integer wt_hits = 0
//     unit array wt_unit
//     unit wt_foe = null
//     unit wt_hall = null
//     timer wt_clock = null
//     real wt_from = 0.0
//     real wt_x = 0.0
//     real wt_y = 0.0
//     boolean wt_on = false
// endglobals

function WT_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if u != wt_hall then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function WT_At takes widget w returns string
    if w == null then
        return "none"
    endif
    return I2S(R2I(GetWidgetX(w) - wt_x)) + "," + I2S(R2I(GetWidgetY(w) - wt_y))
endfunction

function WT_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(wt_scene) + " " + R2SW(TimerGetElapsed(wt_clock) - wt_from, 1, 1) + " " + s)
endfunction

function WT_Doing takes unit u returns string
    local integer id = GetUnitCurrentOrder(u)
    if id == 0 then
        return ""
    elseif id == 851988 then
        return "A"
    elseif id == 851983 then
        return "a"
    elseif id == 851986 then
        return "m"
    elseif id == 851971 then
        return "s"
    elseif id == 852018 then
        return "h"
    endif
    return "+"
endfunction

function WT_Units takes nothing returns string
    local integer i = 1
    local string s = ""
    loop
        exitwhen i > 4
        if wt_unit[i] != null and GetWidgetLife(wt_unit[i]) > 0.4 then
            set s = s + " " + WT_At(wt_unit[i]) + WT_Doing(wt_unit[i])
        endif
        set i = i + 1
    endloop
    return s
endfunction

function WT_Poll takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD)
    local string s = ""
    if not wt_on then
        return
    endif
    set wt_polls = wt_polls + 1
    if n == wt_last and ModuloInteger(wt_polls, 10) != 0 then
        return
    endif
    set wt_last = n
    if ModuloInteger(n, 2) == 1 then
        set s = s + " defence-combat"
    endif
    if ModuloInteger(n / 2, 2) == 1 then
        set s = s + " threatened"
    endif
    call WT_Row("answers" + s + " size " + I2S(n / 4) + " |" + WT_Units())
endfunction

function WT_Who takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > 4 or u == wt_unit[i]
        set i = i + 1
    endloop
    return i
endfunction

function WT_Order takes nothing returns nothing
    local integer id = GetIssuedOrderId()
    local integer i = WT_Who(GetTriggerUnit())
    local string s = I2S(i) + " gets " + OrderId2String(id)
    if i > 4 or not wt_on then
        return
    endif
    if OrderId2String(id) == null or OrderId2String(id) == "" then
        set s = I2S(i) + " gets " + I2S(id)
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " to " + I2S(R2I(GetOrderPointX() - wt_x)) + "," + I2S(R2I(GetOrderPointY() - wt_y))
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        if GetOrderTargetUnit() != null then
            set s = s + " at " + GetUnitName(GetOrderTargetUnit())
        elseif GetOrderTargetDestructable() != null then
            set s = s + " at a tree"
        else
            set s = s + " at the captain at " + WT_At(GetOrderTarget())
        endif
    endif
    call WT_Row(s)
endfunction

function WT_Acquired takes nothing returns nothing
    if wt_on then
        call WT_Row(I2S(WT_Who(GetTriggerUnit())) + " acquires " + GetUnitName(GetEventTargetUnit()) + " at " + WT_At(GetEventTargetUnit()))
    endif
endfunction

function WT_Death takes nothing returns nothing
    if wt_on then
        call WT_Row(GetUnitName(GetTriggerUnit()) + " of player " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())) + 1) + " dies")
    endif
endfunction

function WT_Tell takes integer command, string name returns nothing
    call WT_Row(name)
    call CommandAI(Player(1), command, 0)
endfunction

function WT_Hit takes nothing returns nothing
    if wt_foe != null and GetWidgetLife(wt_foe) > 0.4 then
        call WT_Row("the enemy hits the Necropolis")
        call UnitDamageTarget(wt_foe, wt_hall, 20.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
endfunction

function WT_Unit takes integer i, integer id returns nothing
    local trigger t = CreateTrigger()
    set wt_unit[i] = CreateUnit(Player(1), id, wt_x + 256.0, wt_y + 96.0 + 64.0 * I2R(i), 180.0)
    call TriggerRegisterUnitEvent(t, wt_unit[i], EVENT_UNIT_ACQUIRED_TARGET)
    call TriggerAddAction(t, function WT_Acquired)
endfunction

function WT_Make takes nothing returns nothing
    local integer i = 1
    set wt_unit[4] = null
    set wt_foe = null
    set wt_hits = 0
    loop
        exitwhen i > 3
        if wt_scene == 5 then
            call WT_Unit(i, 'hpea')
        elseif wt_scene == 3 and i == 3 then
            call WT_Unit(3, 'uabo')
            call WT_Unit(4, 'uabo')
        else
            call WT_Unit(i, 'ugho')
        endif
        set i = i + 1
    endloop
endfunction

function WT_Enemy takes nothing returns nothing
    set wt_foe = CreateUnit(Player(0), 'hfoo', wt_x - 1244.0, wt_y + 330.0, 0.0)
    call PauseUnit(wt_foe, true)
    call WT_Row("an enemy at " + WT_At(wt_foe))
    set wt_hits = 6
    if wt_scene == 2 then
        set wt_hits = 1
    endif
endfunction

// Half seconds since the scene began.
function WT_Step takes nothing returns nothing
    local integer t = wt_step
    set wt_step = wt_step + 1
    if t == 0 then
        set wt_from = TimerGetElapsed(wt_clock)
        set wt_last = -1
        if wt_scene > 6 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-wood-threat.txt")
            return
        endif
        set wt_on = true
        call WT_Make()
    elseif t == 4 and wt_scene == 4 then
        call WT_Tell(1, "SetSlowChopping(true), InitAssault, AddAssault of two")
    elseif t == 16 and wt_scene == 6 then
        call WT_Tell(2, "SetSlowChopping(true), InitAssault and AddAssault of three each second")
    elseif t == 20 and wt_scene != 6 then
        call WT_Enemy()
    elseif t == 36 and wt_scene == 6 then
        call WT_Tell(4, "SetSlowChopping(false), no more AddAssault")
    elseif t == 60 then
        set wt_on = false
        call WT_Clear(Player(1))
        call WT_Clear(Player(0))
        call SetWidgetLife(wt_hall, 1500.0)
        call CommandAI(Player(1), 3, 0)
    elseif t == 64 then
        set wt_scene = wt_scene + 1
        set wt_step = 0
    endif
    if t >= 21 and t < 60 and wt_hits > 0 and ModuloInteger(t, 2) == 1 then
        set wt_hits = wt_hits - 1
        call WT_Hit()
    endif
endfunction

function WT_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function WT_Poll)
    call TimerStart(CreateTimer(), 0.5, true, function WT_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set wt_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set wt_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    set wt_clock = CreateTimer()
    call TimerStart(wt_clock, 2000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call WT_Clear(Player(0))
    call WT_Clear(Player(1))
    call WT_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    set wt_hall = CreateUnit(Player(1), 'unpl', wt_x, wt_y, 270.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function WT_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function WT_Death)
    call StartMeleeAI(Player(1), "Scripts\\ai-wood-threat.ai")
    call TimerStart(CreateTimer(), 3.0, false, function WT_First)
endfunction
