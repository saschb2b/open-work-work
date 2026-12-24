// What a computer's worker does when SetProduce asks for a Farm the player cannot pay (#2983). Each case owns a Town
// Hall and one idle Peasant, the creeps are gone; the script asks every two seconds, twelve times. A row holds each answer with the
// Peasant's order and place from the start location, and each order it hears.
// 1 no gold. 2 no lumber. 3 no gold until 12 s. 4 no gold, two Peasants. 5 the gold is spent while the Peasant walks.
// Run with: python3 tools/oww.py parity produce-unpaid --timeout 400 --import Scripts/produce-answers.ai=tools/parity/probes/produce-answers.ai
// globals
//     integer pu_n = 0
//     integer pu_age = 0
//     integer pu_last = 0
//     boolean pu_moved = false
//     real pu_x = 0.0
//     real pu_y = 0.0
//     unit pu_peasant = null
//     unit pu_other = null
// endglobals

function PU_Unit takes integer id, real dx, real dy returns unit
    return CreateUnit(Player(1), id, GetStartLocationX(1) + dx, GetStartLocationY(1) + dy, 270.0)
endfunction

function PU_Place takes unit u returns string
    return "(" + I2S(R2I(GetUnitX(u) - GetStartLocationX(1))) + "," + I2S(R2I(GetUnitY(u) - GetStartLocationY(1))) + ")"
endfunction

function PU_Order takes integer id returns string
    if id == 0 then
        return "none"
    elseif id == 'hhou' then
        return "farm"
    endif
    return OrderId2String(id) + "/" + I2S(id)
endfunction

function PU_Say takes string s returns nothing
    call Preload("PROBE " + I2S(pu_n) + " " + R2SW(0.1 * pu_age, 1, 1) + " " + s)
endfunction

function PU_Clear takes player p returns nothing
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

function PU_Event takes nothing returns nothing
    local string who = "peasant "
    if GetTriggerUnit() == pu_other then
        set who = "other "
    elseif GetTriggerUnit() != pu_peasant then
        return
    endif
    call PU_Say(who + "is ordered " + PU_Order(GetIssuedOrderId()) + " at (" + I2S(R2I(GetOrderPointX() - GetStartLocationX(1))) + "," + I2S(R2I(GetOrderPointY() - GetStartLocationY(1))) + ")")
endfunction

function PU_Case takes integer gold, integer lumber returns nothing
    call PU_Clear(Player(1))
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, gold)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, lumber)
    set pu_other = null
    set pu_peasant = null
    call PU_Unit('htow', 0.0, 0.0)
    set pu_peasant = PU_Unit('hpea', -400.0, -500.0)
    set pu_x = GetUnitX(pu_peasant)
    set pu_y = GetUnitY(pu_peasant)
    set pu_last = 0
    set pu_moved = false
endfunction

function PU_Next takes nothing returns nothing
    set pu_n = pu_n + 1
    set pu_age = 0
    if pu_n == 1 then
        call PU_Case(0, 20000)
    elseif pu_n == 2 then
        call PU_Case(20000, 0)
    elseif pu_n == 3 then
        call PU_Case(0, 20000)
    elseif pu_n == 4 then
        call PU_Case(0, 20000)
        set pu_other = PU_Unit('hpea', -300.0, -600.0)
    elseif pu_n == 5 then
        call PU_Case(20000, 20000)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("produce-unpaid.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function PU_Step takes nothing returns nothing
    local boolean moved = GetUnitX(pu_peasant) != pu_x or GetUnitY(pu_peasant) != pu_y
    set pu_age = pu_age + 1
    if moved != pu_moved or GetUnitCurrentOrder(pu_peasant) != pu_last then
        set pu_moved = moved
        set pu_last = GetUnitCurrentOrder(pu_peasant)
        if moved then
            call PU_Say("peasant walks at " + PU_Place(pu_peasant) + " order " + PU_Order(pu_last))
        else
            call PU_Say("peasant stands at " + PU_Place(pu_peasant) + " order " + PU_Order(pu_last))
        endif
    endif
    set pu_x = GetUnitX(pu_peasant)
    set pu_y = GetUnitY(pu_peasant)
    if pu_n == 3 and pu_age == 120 then
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 1000)
        call PU_Say("the player has gold")
    elseif pu_n == 5 and pu_age == 14 then
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
        call PU_Say("the gold is gone")
    endif
    if ModuloInteger(pu_age, 20) == 10 then
        call SetPlayerName(Player(1), "no answer")
        call CommandAI(Player(1), 1, 'hhou')
    elseif ModuloInteger(pu_age, 20) == 5 and pu_age > 10 then
        call PU_Say("answer " + GetPlayerName(Player(1)) + ", peasant at " + PU_Place(pu_peasant) + ", gold " + I2S(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD)) + ", farms " + I2S(GetPlayerTechCount(Player(1), 'hhou', false)))
    endif
    if pu_age >= 260 then
        call PU_Next()
    endif
endfunction

function PU_Begin takes nothing returns nothing
    call PU_Next()
    call TimerStart(CreateTimer(), 0.1, true, function PU_Step)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call PU_Clear(Player(1))
    call PU_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function PU_Event)
    call StartMeleeAI(Player(1), "Scripts\\produce-answers.ai")
    call TimerStart(CreateTimer(), 1.0, false, function PU_Begin)
endfunction
