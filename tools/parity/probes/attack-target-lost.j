// What a unit does when the target of its Attack dies or goes before it is reached (#1737): where it ends, and the
// orders a computer's unit without an AI script gives itself. A row holds those orders and the target's end in order,
// then where the unit stood nine seconds after its order. The target is paused and stands 500 east.
// Run with: python3 tools/oww.py parity attack-target-lost --timeout 400
// globals
//     integer al_n = 0
//     integer al_tick = 0
//     integer al_kill = 0
//     boolean al_on = false
//     string al_name = ""
//     string al_log = ""
//     real al_x = 0.0
//     real al_y = 0.0
//     real al_vx = 0.0
//     real al_vy = 0.0
//     real al_fx = 0.0
//     unit al_v = null
//     unit al_f = null
//     unit al_k = null
// endglobals

function AL_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

function AL_Away takes real x, real y returns real
    local real dx = GetUnitX(al_f) - x
    local real dy = GetUnitY(al_f) - y
    return SquareRoot(dx * dx + dy * dy)
endfunction

function AL_Point takes nothing returns nothing
    if GetTriggerUnit() == al_f and al_on then
        if RAbsBJ(GetOrderPointX() - al_fx) < 40.0 and GetIssuedOrderId() == 851983 then
            set al_log = al_log + " attack-home"
        else
            set al_log = al_log + " point" + I2S(GetIssuedOrderId())
        endif
    endif
endfunction

function AL_Now takes nothing returns nothing
    if GetTriggerUnit() == al_f and al_on then
        set al_log = al_log + " " + I2S(GetIssuedOrderId())
    endif
endfunction

function AL_Death takes nothing returns nothing
    if GetTriggerUnit() == al_v then
        set al_log = al_log + " died"
        set al_vx = GetUnitX(al_v)
        set al_vy = GetUnitY(al_v)
    endif
endfunction

function AL_Unit takes player p, integer id, real x, real y returns unit
    return CreateUnit(p, id, al_x + x, al_y + y, 0.0)
endfunction

function AL_Fighter takes player p, integer id, real x returns nothing
    set al_f = AL_Unit(p, id, x, 0.0)
    set al_fx = al_x + x
endfunction

function AL_Scene takes integer n returns nothing
    local player c = Player(1)
    local player h = Player(3)
    set al_kill = 8
    set al_k = null
    set al_v = AL_Unit(Player(0), 'hfoo', 500.0, 0.0)
    set al_vx = al_x + 500.0
    set al_vy = al_y
    call PauseUnit(al_v, true)
    if n == 1 then
        set al_name = "user, killed on the way"
        call AL_Fighter(h, 'hfoo', -300.0)
    elseif n == 2 then
        set al_name = "user, killed just out of reach"
        set al_kill = 4
        call AL_Fighter(h, 'hfoo', 0.0)
    elseif n == 3 then
        set al_name = "user, removed on the way"
        call AL_Fighter(h, 'hfoo', -300.0)
    elseif n == 4 then
        set al_name = "user's Rifleman, killed on the way"
        set al_kill = 4
        call AL_Fighter(h, 'hrif', -500.0)
    elseif n == 5 then
        set al_name = "user, killed as it walks off"
        set al_kill = 9
        call PauseUnit(al_v, false)
        call AL_Fighter(h, 'hfoo', -300.0)
    elseif n == 6 then
        set al_name = "user, no order, killed on the way"
        set al_kill = 4
        call AL_Fighter(h, 'hfoo', 60.0)
    elseif n == 7 then
        set al_name = "computer, killed on the way"
        call AL_Fighter(c, 'hfoo', -300.0)
    elseif n == 8 then
        set al_name = "computer, killed between two swings"
        set al_kill = 6
        call AL_Fighter(c, 'hfoo', 410.0)
    elseif n == 9 then
        set al_name = "computer, killed by another unit on the way"
        set al_kill = 0
        call AL_Fighter(c, 'hfoo', -500.0)
        set al_k = AL_Unit(c, 'hfoo', 410.0, 0.0)
        call SetWidgetLife(al_v, 5.0)
    elseif n == 10 then
        set al_name = "computer, walks 350 and kills"
        set al_kill = 0
        call AL_Fighter(c, 'hfoo', 0.0)
        call SetWidgetLife(al_v, 5.0)
    elseif n == 11 then
        set al_name = "computer, walks 110 and kills"
        set al_kill = 0
        call AL_Fighter(c, 'hfoo', 240.0)
        call SetWidgetLife(al_v, 5.0)
    elseif n == 12 then
        set al_name = "computer, walks 60 and kills"
        set al_kill = 0
        call AL_Fighter(c, 'hfoo', 285.0)
        call SetWidgetLife(al_v, 5.0)
    elseif n == 13 then
        set al_name = "computer, no guard position, killed on the way"
        call AL_Fighter(c, 'hfoo', -300.0)
        call RemoveGuardPosition(al_f)
    elseif n == 14 then
        set al_name = "computer, attack-move 600"
        set al_kill = 1
        call AL_Fighter(c, 'hfoo', -300.0)
    elseif n == 15 then
        set al_name = "computer, attack-move 60"
        set al_kill = 1
        call AL_Fighter(c, 'hfoo', -300.0)
    endif
endfunction

function AL_Order takes nothing returns nothing
    if al_n == 5 then
        call IssuePointOrder(al_v, "move", al_x + 500.0, al_y + 800.0)
    endif
    if al_n == 14 then
        call IssuePointOrder(al_f, "attack", al_x + 300.0, al_y)
    elseif al_n == 15 then
        call IssuePointOrder(al_f, "attack", al_x - 240.0, al_y)
    elseif al_n != 6 then
        call IssueTargetOrder(al_f, "attack", al_v)
        call IssueTargetOrder(al_k, "attack", al_v)
    endif
endfunction

function AL_Place takes nothing returns string
    if AL_Away(al_fx, al_y) < 60.0 then
        return "at its start"
    elseif AL_Away(al_vx, al_vy) < 190.0 then
        return "before the target"
    elseif al_n == 4 and AL_Away(al_vx, al_vy) > 420.0 and AL_Away(al_vx, al_vy) < 490.0 then
        return "in range of the target"
    endif
    return "at " + I2S(R2I(GetUnitX(al_f) - al_x)) + "," + I2S(R2I(GetUnitY(al_f) - al_y))
endfunction

function AL_Next takes nothing returns nothing
    call AL_Clear(Player(0))
    call AL_Clear(Player(1))
    call AL_Clear(Player(3))
    set al_n = al_n + 1
    set al_tick = 0
    set al_on = false
    set al_log = ""
    if al_n > 15 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-target-lost.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call AL_Scene(al_n)
    call AL_Order()
    set al_on = true
endfunction

function AL_Tick takes nothing returns nothing
    set al_tick = al_tick + 1
    if al_tick == al_kill then
        if al_n == 3 then
            call RemoveUnit(al_v)
        else
            call KillUnit(al_v)
        endif
    endif
    if al_tick == 36 then
        call Preload("PROBE " + I2S(al_n) + " " + al_name + ":" + al_log + " | " + AL_Place())
        call AL_Next()
    endif
endfunction

function AL_Remove takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function AL_Ready takes nothing returns nothing
    call AL_Next()
    call TimerStart(CreateTimer(), 0.25, true, function AL_Tick)
endfunction

function AL_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), e, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(3), e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set al_x = GetStartLocationX(1)
    set al_y = GetStartLocationY(1) - 300.0
    call AL_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call EnumDestructablesInRect(Rect(al_x - 1600.0, al_y - 1600.0, al_x + 1600.0, al_y + 1600.0), null, function AL_Remove)
    call AL_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function AL_Point)
    call AL_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function AL_Now)
    call AL_On(EVENT_PLAYER_UNIT_DEATH, function AL_Death)
    call SetPlayerAlliance(Player(1), Player(3), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(3), Player(1), ALLIANCE_PASSIVE, true)
    call TimerStart(CreateTimer(), 1.0, false, function AL_Ready)
endfunction
