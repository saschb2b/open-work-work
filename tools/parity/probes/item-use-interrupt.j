// PROBE (issue #3291): what an item used without a target does to the order its carrier is under. Each case is a fresh hero
// of Player 0 with 300 life and a Potion of Healing, given an order at 0 s and the potion at 1.5 s. The map's own units go
// first. A line per event of the hero has the time since the case began, the event (order, point, target: an issued order
// with its id; channel, effect, finish, endcast: a spell's, with 1 for the potion's and 0 for another; hit: he damaged the
// Footman) and his current order. A `state` line at 1.4, 1.5 (right after the potion), 2.0, 3.0 and 4.0 s has his current
// order and how far he has gone from his start, in whole units, and `hidden` while he has Wind Walk's buff.
//   none      no order, no enemy
//   walk      a move 1500 east
//   chase     an attack-move 1500 east, with nobody there
//   hold      hold position
//   patrol    a patrol to a point 1500 east
//   fight     an attack on a paused enemy Footman beside him
//   idlefight the same Footman, whom he takes on by himself
//   blizzard  an Archmage's Blizzard 400 east
//   queue     a move 300 east, with the potion used in the same moment as the move, then nothing
//   windwalk  a Blademaster's Wind Walk
//   passby    a move 1500 east with an enemy Footman, paused, beside the way where the potion is drunk
// Run: tools/oww.py parity item-use-interrupt --ensure --timeout 200
//
// globals
//     integer iui_n = 0
//     integer iui_case = -1
//     string array iui_what
//     unit iui_u = null
//     unit iui_foe = null
//     item iui_it = null
//     timer iui_wait = null
//     timer iui_act = null
//     timer iui_clock = null
//     integer iui_step = 0
//     real iui_x = 0.0
//     real iui_y = 0.0
// endglobals

function Iui_Add takes string what returns nothing
    set iui_what[iui_n] = what
    set iui_n = iui_n + 1
endfunction

function Iui_Time takes nothing returns string
    return "t=" + R2SW(TimerGetElapsed(iui_clock), 1, 1) + " "
endfunction

function Iui_Log takes string s returns nothing
    call Preload("PROBE " + Iui_Time() + s + " now " + I2S(GetUnitCurrentOrder(iui_u)))
endfunction

function Iui_Issued takes nothing returns nothing
    local string s = "order "
    if iui_u == null or GetTriggerUnit() != iui_u then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "point "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "target "
    endif
    call Iui_Log(s + I2S(GetIssuedOrderId()))
endfunction

function Iui_Spell takes nothing returns nothing
    local string s = "endcast "
    if iui_u == null or GetTriggerUnit() != iui_u then
        return
    endif
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "channel "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "effect "
    elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "finish "
    endif
    if GetSpellAbilityId() == 'AIh1' then
        call Iui_Log(s + "1")
    else
        call Iui_Log(s + "0")
    endif
endfunction

function Iui_Hit takes nothing returns nothing
    if iui_u != null and GetEventDamageSource() == iui_u then
        call Iui_Log("hit")
    endif
endfunction

function Iui_State takes nothing returns nothing
    local string s = ""
    if GetUnitAbilityLevel(iui_u, 'BOwk') > 0 then
        set s = " hidden"
    endif
    call Iui_Log("state " + I2S(R2I(GetUnitX(iui_u) - iui_x + 0.5)) + s)
endfunction

function Iui_Drink takes nothing returns nothing
    call UnitUseItem(iui_u, iui_it)
    call Iui_State()
endfunction

function Iui_Act takes nothing returns nothing
    set iui_step = iui_step + 1
    if iui_step == 1 then
        call Iui_State()
        call TimerStart(iui_act, 0.1, false, function Iui_Act)
    elseif iui_step == 2 then
        if iui_what[iui_case] == "queue" then
            call IssuePointOrder(iui_u, "move", iui_x + 300.0, iui_y)
        endif
        call Iui_Drink()
        call TimerStart(iui_act, 0.5, false, function Iui_Act)
    elseif iui_step < 5 then
        call Iui_State()
        call TimerStart(iui_act, 1.0, false, function Iui_Act)
    else
        call Iui_State()
    endif
endfunction

function Iui_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Iui_Clear takes nothing returns nothing
    local group g = CreateGroup()
    set iui_u = null
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Iui_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Iui_Give takes string what returns nothing
    if what == "walk" then
        call IssuePointOrder(iui_u, "move", iui_x + 1500.0, iui_y)
    elseif what == "chase" then
        call IssuePointOrder(iui_u, "attack", iui_x + 1500.0, iui_y)
    elseif what == "hold" then
        call IssueImmediateOrder(iui_u, "holdposition")
    elseif what == "patrol" then
        call IssuePointOrder(iui_u, "patrol", iui_x + 1500.0, iui_y)
    elseif what == "fight" then
        call IssueTargetOrder(iui_u, "attack", iui_foe)
    elseif what == "blizzard" then
        call IssuePointOrder(iui_u, "blizzard", iui_x + 400.0, iui_y)
    elseif what == "windwalk" then
        call IssueImmediateOrder(iui_u, "windwalk")
    elseif what == "passby" then
        call IssuePointOrder(iui_u, "move", iui_x + 1500.0, iui_y)
    endif
endfunction

function Iui_Next takes nothing returns nothing
    local string what
    local integer id = 'Hpal'
    local real ahead = 90.0
    local trigger t = null
    call PauseTimer(iui_act)
    call Iui_Clear()
    set iui_case = iui_case + 1
    if iui_case >= iui_n then
        call PauseTimer(iui_wait)
        call Preload("PROBE done S end")
        call PreloadGenEnd("itemuseinterrupt.txt")
        return
    endif
    set what = iui_what[iui_case]
    call Preload("PROBE case " + I2S(iui_case) + " " + what)
    call TimerStart(iui_clock, 100.0, false, null)
    if what == "blizzard" then
        set id = 'Hamg'
    elseif what == "windwalk" then
        set id = 'Obla'
    endif
    set iui_u = CreateUnit(Player(0), id, iui_x, iui_y, 0.0)
    if what == "blizzard" then
        call SelectHeroSkill(iui_u, 'AHbz')
    elseif what == "windwalk" then
        call SelectHeroSkill(iui_u, 'AOwk')
    endif
    call SetUnitState(iui_u, UNIT_STATE_MANA, 200.0)
    call SetWidgetLife(iui_u, 300.0)
    set iui_it = UnitAddItemById(iui_u, 'phea')
    if what == "fight" or what == "idlefight" or what == "passby" then
        if what == "passby" then
            set ahead = 500.0
        endif
        set iui_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', iui_x + ahead, iui_y + ahead / 5.0, 180.0)
        call PauseUnit(iui_foe, true)
        set t = CreateTrigger()
        call TriggerRegisterUnitEvent(t, iui_foe, EVENT_UNIT_DAMAGED)
        call TriggerAddAction(t, function Iui_Hit)
        set t = null
    endif
    call Iui_Give(what)
    set iui_step = 0
    call TimerStart(iui_act, 1.4, false, function Iui_Act)
endfunction

function Iui_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set iui_wait = CreateTimer()
    set iui_act = CreateTimer()
    set iui_clock = CreateTimer()
    set iui_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set iui_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call Iui_Add("none")
    call Iui_Add("walk")
    call Iui_Add("chase")
    call Iui_Add("hold")
    call Iui_Add("patrol")
    call Iui_Add("fight")
    call Iui_Add("idlefight")
    call Iui_Add("blizzard")
    call Iui_Add("queue")
    call Iui_Add("windwalk")
    call Iui_Add("passby")
    call Iui_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Iui_Issued)
    call Iui_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Iui_Issued)
    call Iui_On(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Iui_Issued)
    call Iui_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Iui_Spell)
    call Iui_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Iui_Spell)
    call Iui_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Iui_Spell)
    call Iui_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Iui_Spell)
    call Iui_Next()
    call TimerStart(iui_wait, 4.5, true, function Iui_Next)
endfunction
