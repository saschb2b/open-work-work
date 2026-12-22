// SCENE for input-probe.py (#3342): the selection while Mirror Image hides the Blademaster. Chat line sN makes a stage's
// units and selects them; the SEL rows tell the selection every 0.05 s and the ORD rows the orders.
// The map is a stock one whose Mirror Image waits 4 s (DataD) instead of 0.5, so that he is hidden from 0.3 s to about
// 4.5 s after the order. The order comes 0.6 s after the units, once SelectUnit's selection has arrived: 1.29.2 took 0.2
// to 0.35 s for it, and one that arrived while he was hidden did not select him.
//   maptool -objects "<game>/Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -data War3xLocal.mpq
//     -obj AOmi.Omi4:1=4 -save build/holds/mirror.w3m
//   python3 tools/parity/probes/input-probe.py tools/parity/probes/input-mirror-select.j
//     tools/parity/probes/input-mirror-select.txt --stock "$PWD/build/holds/mirror.w3m"
// Rows: "hidden NAME true|false x y" whenever IsUnitHidden of a watched unit changes, "said" what the order call
// returned, "issued NAME ORDER" the event of an order a unit of player 0 gets, "event selected|deselected NAME" the
// player's selection event, "at NAME x y order" 6 s after the cast, "script selected true|false" for IsUnitSelected.
//   s1 the Blademaster selected; s2 in group 1, deselected, 1 while he is hidden and 1 after it
//   s3 not selected, F1 while he is hidden and after it; s4 selected, a right-click on the ground while he is hidden
//   s5 S while he is hidden, s6 H, s7 a Shift right-click
//   s8 with a Footman selected; s9 not selected, a box round the place while he is hidden
//   s10 another player's Blademaster, looked at; s11 not selected, a script's SelectUnit while he is hidden
//   s12 selected and hidden by ShowUnit(false) for 3 s, no cast; s13 not selected, SelectUnit while ShowUnit hides him
//   s14 selected, the order windwalk (he has it) while Mirror Image hides him; s15 selected, W pressed (Wind Walk's key)
//   s16 with a Footman selected, S while he is hidden, s17 a right-click on the ground
//   s18 a click on his Potion of Healing while he is hidden, s19 the potion picked up and put on the ground; the rows
//     "potion carried true|false life N" while he is hidden and at the end
// globals
//     unit array mi_u
//     boolean array mi_in
//     integer mi_n = 0
//     unit mi_hero = null
//     timer mi_wait = null
//     timer mi_end = null
//     timer mi_go = null
//     item mi_item = null
//     real mi_x = 0.0
//     real mi_y = 0.0
// endglobals

function MI_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MI_At takes unit u returns string
    return " " + IP_Round(GetUnitX(u)) + " " + IP_Round(GetUnitY(u))
endfunction

function MI_Poll takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= mi_n
        if IsUnitHidden(mi_u[i]) != mi_in[i] then
            set mi_in[i] = not mi_in[i]
            call IP_Row("hidden " + IP_Name(mi_u[i]) + " " + MI_Bool(mi_in[i]) + MI_At(mi_u[i]))
        endif
        set i = i + 1
    endloop
endfunction

function MI_Put takes player p, integer id, real dx, string name returns unit
    local unit u = IP_Make(p, id, mi_x + dx, mi_y, name)
    set mi_u[mi_n] = u
    set mi_in[mi_n] = false
    set mi_n = mi_n + 1
    call IP_Watch(u)
    return u
endfunction

function MI_Bag takes nothing returns nothing
    call IP_Row("potion carried " + MI_Bool(UnitHasItem(mi_hero, mi_item)) + " life " + I2S(R2I(GetWidgetLife(mi_hero))))
endfunction

function MI_Report takes nothing returns nothing
    call IP_Row("at " + IP_Name(mi_hero) + MI_At(mi_hero) + " " + I2S(GetUnitCurrentOrder(mi_hero)))
    if ip_stage >= 18 then
        call MI_Bag()
    endif
endfunction

function MI_Cast takes nothing returns nothing
    call IP_Row("said " + MI_Bool(IssueImmediateOrder(mi_hero, "mirrorimage")))
    call TimerStart(mi_end, 6.0, false, function MI_Report)
endfunction

function MI_Selected takes nothing returns nothing
    call IP_Row("event selected " + IP_Name(GetTriggerUnit()))
endfunction

function MI_Deselected takes nothing returns nothing
    call IP_Row("event deselected " + IP_Name(GetTriggerUnit()))
endfunction

function MI_Issued takes nothing returns nothing
    call IP_Row("issued " + IP_Name(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction

function MI_Show takes nothing returns nothing
    call ShowUnit(mi_hero, true)
    call IP_Row("script selected " + MI_Bool(IsUnitSelected(mi_hero, Player(0))))
endfunction

function MI_While takes nothing returns nothing
    if ip_stage >= 18 then
        call MI_Bag()
    elseif ip_stage == 14 then
        call IP_Row("said " + MI_Bool(IssueImmediateOrder(mi_hero, "windwalk")))
    else
        call SelectUnit(mi_hero, true)
        call IP_Row("script selected " + MI_Bool(IsUnitSelected(mi_hero, Player(0))))
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local player p = Player(0)
    set mi_n = 0
    call SetCameraPosition(mi_x, mi_y)
    if ip_stage == 10 then
        set p = Player(1)
    endif
    set mi_hero = MI_Put(p, 'Obla', 0.0, "hero")
    call SetHeroLevel(mi_hero, 2, false)
    call SelectHeroSkill(mi_hero, 'AOmi')
    call SelectHeroSkill(mi_hero, 'AOwk')
    call SetUnitState(mi_hero, UNIT_STATE_MANA, GetUnitState(mi_hero, UNIT_STATE_MAX_MANA))
    if ip_stage == 8 or ip_stage == 16 or ip_stage == 17 then
        call SelectUnit(MI_Put(p, 'hfoo', 200.0, "footman"), true)
    endif
    if ip_stage != 3 and ip_stage != 9 and ip_stage != 11 and ip_stage != 13 then
        call SelectUnit(mi_hero, true)
    endif
    if ip_stage == 2 then
        return
    endif
    if ip_stage >= 18 then
        call SetWidgetLife(mi_hero, 300.0)
        set mi_item = UnitAddItemById(mi_hero, 'phea')
    endif
    if ip_stage == 12 or ip_stage == 13 then
        call ShowUnit(mi_hero, false)
        call IP_Row("script selected " + MI_Bool(IsUnitSelected(mi_hero, Player(0))))
        call TimerStart(mi_end, 3.0, false, function MI_Show)
    else
        call TimerStart(mi_go, 0.6, false, function MI_Cast)
    endif
    if ip_stage == 11 or ip_stage == 13 or ip_stage == 14 then
        call TimerStart(mi_wait, 1.5, false, function MI_While)
    elseif ip_stage >= 18 then
        call TimerStart(mi_wait, 4.0, false, function MI_While)
    endif
endfunction

// The cast of stage 2 comes with the chat line "go", once the group is set.
function MI_Go takes nothing returns nothing
    call ClearSelection()
    call MI_Cast()
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    set mi_wait = CreateTimer()
    set mi_end = CreateTimer()
    set mi_go = CreateTimer()
    set mi_x = GetStartLocationX(0)
    set mi_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TriggerRegisterPlayerChatEvent(t, Player(0), "go", true)
    call TriggerAddAction(t, function MI_Go)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SELECTED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SELECTED, null)
    call TriggerAddAction(t, function MI_Selected)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DESELECTED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DESELECTED, null)
    call TriggerAddAction(t, function MI_Deselected)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function MI_Issued)
    call TimerStart(CreateTimer(), 0.05, true, function MI_Poll)
    call SetCameraPosition(mi_x, mi_y)
    call IP_Begin(900.0)
endfunction
