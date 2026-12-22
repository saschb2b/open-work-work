// SCENE for input-probe.py (#3314): what stays selected while a unit is inside something. Chat line sN makes and selects
// the units of a stage and sends them in; the SEL rows tell the selection every 0.05 s and the ORD rows the orders.
// Rows: "hidden NAME true|false" whenever IsUnitHidden of a watched unit changes, "said" what the order call returned.
//   s1 a Peasant into a Gold Mine 320 away (inside from 0.8 s for 1 s)
//   s2 two Peasants and a Footman, the Peasants sent in; s3 the same Peasant, right-clicked away while it is inside
//   s4 a Peasant and S (Stop) while it is inside; s5 a Peasant in group 1, deselected, and 1 while it is inside
//   s6 a Wisp into an Entangled Gold Mine; s7 a Footman into a Goblin Zeppelin; s8 a Peon into an Orc Burrow
//   s9 a Peon builds an Orc Burrow from inside; s10 an Acolyte into a Haunted Gold Mine
//   s11 a Peasant and a Shift right-click on the ground while it is inside
//   s12 two Footmen, one sent into a Zeppelin; s13 both sent; s14 a Footman into an ally's Zeppelin
//   s15 a Footman into a Zeppelin with nothing selected; s16 a Peon in group 1 builds an Orc Burrow, deselected by "go",
//   and 1 while it is inside; s17 another player's Peasant into a Gold Mine; s18 two Peasants, Ctrl-click on the one
//   outside; s19 a Peasant and S while it is inside with a Town Hall near, s20 H, s21 nothing
//   s22 another player's Footman into their Zeppelin; s23 another player's Peon builds an Orc Burrow from inside
//   s24 a Peasant, and B, F and a click on the ground (a Farm) while it is inside
// "issued NAME ORDER" is the event of an order a unit of player 0 gets: immediate, point or target.
// "event selected|deselected NAME" is the player's selection event.
// globals
//     unit array ms_u
//     boolean array ms_in
//     integer ms_n = 0
//     unit ms_mine = null
//     real ms_x = 0.0
//     real ms_y = 0.0
// endglobals

function MS_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MS_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ms_n
        if IsUnitHidden(ms_u[i]) != ms_in[i] then
            set ms_in[i] = not ms_in[i]
            call IP_Row("hidden " + IP_Name(ms_u[i]) + " " + MS_Bool(ms_in[i]))
        endif
        set i = i + 1
    endloop
endfunction

function MS_Put takes integer id, real dx, real dy, string name returns unit
    local unit u = IP_Make(Player(0), id, ms_x + dx, ms_y + dy, name)
    set ms_u[ms_n] = u
    set ms_in[ms_n] = false
    set ms_n = ms_n + 1
    call IP_Watch(u)
    call SelectUnit(u, true)
    return u
endfunction

function MS_Mine takes integer id, player p returns unit
    set ms_mine = IP_Make(p, id, ms_x - 320.0, ms_y, "mine")
    call SetResourceAmount(ms_mine, 5000)
    return ms_mine
endfunction

function MS_Order takes unit u, string order, widget target returns nothing
    call IP_Row("said " + MS_Bool(IssueTargetOrder(u, order, target)))
endfunction

function MS_Theirs takes integer id returns unit
    local unit u = IP_Make(Player(1), id, ms_x, ms_y, "theirs")
    set ms_u[0] = u
    set ms_in[0] = false
    set ms_n = 1
    call IP_Watch(u)
    call SelectUnit(u, true)
    return u
endfunction

function MS_Late takes nothing returns nothing
    local unit u
    if ip_stage == 16 then
        set u = MS_Put('opeo', 0.0, 0.0, "peon")
        return
    elseif ip_stage == 22 then
        call MS_Order(MS_Theirs('hfoo'), "smart", IP_Make(Player(1), 'nzep', ms_x - 200.0, ms_y, "zeppelin"))
        return
    elseif ip_stage == 23 then
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 2000)
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 2000)
        call IP_Row("said " + MS_Bool(IssueBuildOrderById(MS_Theirs('opeo'), 'otrb', ms_x - 320.0, ms_y)))
        return
    endif
    call MS_Mine('ngol', Player(PLAYER_NEUTRAL_PASSIVE))
    if ip_stage == 17 then
        set u = MS_Theirs('hpea')
    else
        set u = MS_Put('hpea', 0.0, 0.0, "peasant")
        if ip_stage == 18 then
            call MS_Put('hpea', 0.0, 100.0, "second")
        elseif ip_stage != 24 then
            call IP_Make(Player(0), 'htow', ms_x + 500.0, ms_y, "hall")
        endif
    endif
    call MS_Order(u, "harvest", ms_mine)
endfunction

function MS_Selected takes nothing returns nothing
    call IP_Row("event selected " + IP_Name(GetTriggerUnit()))
endfunction

function MS_Deselected takes nothing returns nothing
    call IP_Row("event deselected " + IP_Name(GetTriggerUnit()))
endfunction

function MS_Issued takes nothing returns nothing
    call IP_Row("issued " + IP_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction

function Scene_Stage takes nothing returns nothing
    local unit u
    local unit v
    local unit into
    set ms_n = 0
    call SetCameraPosition(ms_x, ms_y)
    if ip_stage >= 16 then
        call MS_Late()
    elseif ip_stage <= 5 or ip_stage == 11 then
        set into = MS_Mine('ngol', Player(PLAYER_NEUTRAL_PASSIVE))
        set u = MS_Put('hpea', 0.0, 0.0, "peasant")
        if ip_stage == 2 then
            set v = MS_Put('hpea', 0.0, 100.0, "second")
            call MS_Order(v, "harvest", into)
            call MS_Put('hfoo', 100.0, 0.0, "footman")
        endif
        if ip_stage != 5 then
            call MS_Order(u, "harvest", into)
        endif
    elseif ip_stage == 6 then
        set into = MS_Mine('egol', Player(0))
        call MS_Order(MS_Put('ewsp', 0.0, 0.0, "wisp"), "harvest", into)
    elseif ip_stage == 7 then
        set into = IP_Make(Player(0), 'nzep', ms_x - 200.0, ms_y, "zeppelin")
        call MS_Order(MS_Put('hfoo', 0.0, 0.0, "footman"), "smart", into)
    elseif ip_stage == 8 then
        set into = IP_Make(Player(0), 'otrb', ms_x - 320.0, ms_y, "burrow")
        call MS_Order(MS_Put('opeo', 0.0, 0.0, "peon"), "smart", into)
    elseif ip_stage == 9 then
        if IssueBuildOrderById(MS_Put('opeo', 0.0, 0.0, "peon"), 'otrb', ms_x - 320.0, ms_y) then
            call IP_Row("said true")
        else
            call IP_Row("said false")
        endif
    elseif ip_stage == 10 then
        set into = MS_Mine('ugol', Player(0))
        call MS_Order(MS_Put('uaco', 0.0, 0.0, "acolyte"), "harvest", into)
    elseif ip_stage >= 12 then
        if ip_stage == 14 then
            call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED_VISION)
            call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_ALLIED_VISION)
            set into = IP_Make(Player(1), 'nzep', ms_x - 200.0, ms_y, "zeppelin")
        else
            set into = IP_Make(Player(0), 'nzep', ms_x - 200.0, ms_y, "zeppelin")
        endif
        set u = MS_Put('hfoo', 0.0, 0.0, "footman")
        if ip_stage == 12 or ip_stage == 13 then
            set v = MS_Put('hfoo', 0.0, 100.0, "second")
            if ip_stage == 13 then
                call MS_Order(v, "smart", into)
            endif
        endif
        if ip_stage == 15 then
            call ClearSelection()
        endif
        call MS_Order(u, "smart", into)
    endif
endfunction

// The order of stages 5 and 16 comes with the chat line "go", once the group is set and the unit deselected.
function MS_Go takes nothing returns nothing
    call ClearSelection()
    if ip_stage == 16 then
        call IP_Row("said " + MS_Bool(IssueBuildOrderById(ms_u[0], 'otrb', ms_x - 320.0, ms_y)))
    else
        call MS_Order(ms_u[0], "harvest", ms_mine)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    set ms_x = GetStartLocationX(0)
    set ms_y = GetStartLocationY(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 2000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 2000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call TriggerRegisterPlayerChatEvent(t, Player(0), "go", true)
    call TriggerAddAction(t, function MS_Go)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SELECTED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SELECTED, null)
    call TriggerAddAction(t, function MS_Selected)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DESELECTED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DESELECTED, null)
    call TriggerAddAction(t, function MS_Deselected)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function MS_Issued)
    call TimerStart(CreateTimer(), 0.05, true, function MS_Poll)
    call SetCameraPosition(ms_x, ms_y)
    call IP_Begin(900.0)
endfunction
