// What a Peasant's work does when he is paused or stunned at it (#3355, #3201). Five cases at once, each with a player of its
// own, the hold at 6.0 s:
//   0 mends a Farm that lacks 400 life, paused for 1.4 s         1 the same, stunned by a Storm Bolt
//   2 helps the builder of a Farm, paused for 1.4 s              3 the same, stunned
//   4 builds a Farm alone, stunned
// Rows: the case, the seconds to hundredths, then
//   spell NAME target U now ID    a spell event of his, the unit it names, the order he reads
//   order ID target U now ID      an order event of his
//   pay G L                       the gold and lumber spent since 5.0 s, when it changed after 5.9 s
//   life A                        the building's life every 0.25 s from A seconds on, twelve values
// Run: tools/oww.py parity work-held-events --ensure --timeout 300 --stock MAP (a flat map)
//
// globals
//     unit array whe_who
//     unit array whe_other
//     unit array whe_site
//     unit array whe_king
//     integer array whe_gold
//     integer array whe_wood
//     string array whe_life
//     timer whe_clock = null
//     boolean whe_on = false
//     integer whe_i = 0
//     integer whe_n = 0
// endglobals

function WHE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function WHE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function WHE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("work-held-events.txt")
endfunction

function WHE_Row takes integer i, string s returns nothing
    call Preload("PROBE " + I2S(i) + " " + s)
endfunction

function WHE_Time takes nothing returns string
    return R2SW(TimerGetElapsed(whe_clock), 1, 2)
endfunction

function WHE_Name takes unit u, integer i returns string
    if u == null then
        return "none"
    elseif u == whe_who[i] then
        return "self"
    elseif u == whe_site[i] then
        return "farm"
    elseif u == whe_king[i] then
        return "king"
    endif
    return "other"
endfunction

function WHE_Case takes nothing returns integer
    local integer i = 0
    loop
        exitwhen i == 5
        if GetTriggerUnit() == whe_who[i] then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function WHE_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "ENDCAST"
    local integer i = WHE_Case()
    if not whe_on or i < 0 then
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "CHANNEL"
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "CAST"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set s = "EFFECT"
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "FINISH"
    endif
    call WHE_Row(i, WHE_Time() + " spell " + s + " target " + WHE_Name(GetSpellTargetUnit(), i) + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
endfunction

function WHE_Order takes nothing returns nothing
    local integer i = WHE_Case()
    if whe_on and i >= 0 then
        call WHE_Row(i, WHE_Time() + " order " + I2S(GetIssuedOrderId()) + " target " + WHE_Name(GetOrderTargetUnit(), i) + " now " + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    endif
endfunction

function WHE_FindSite takes nothing returns nothing
    if IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        set whe_site[whe_i] = GetEnumUnit()
    endif
endfunction

function WHE_Help takes nothing returns nothing
    local group g
    set whe_i = 2
    loop
        exitwhen whe_i == 5
        set g = CreateGroup()
        call GroupEnumUnitsOfPlayer(g, Player(whe_i), null)
        call ForGroup(g, function WHE_FindSite)
        call DestroyGroup(g)
        if whe_i < 4 then
            call IssueTargetOrder(whe_who[whe_i], "repair", whe_site[whe_i])
        endif
        set whe_i = whe_i + 1
    endloop
    call IssueTargetOrder(whe_who[0], "repair", whe_site[0])
    call IssueTargetOrder(whe_who[1], "repair", whe_site[1])
endfunction

function WHE_Look takes nothing returns nothing
    local integer i = 0
    local player p
    loop
        exitwhen i == 5
        set p = Player(i)
        if whe_on and (GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD) != whe_gold[i] or GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER) != whe_wood[i]) then
            set whe_gold[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)
            set whe_wood[i] = GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)
            call WHE_Row(i, WHE_Time() + " pay " + I2S(20000 - whe_gold[i]) + " " + I2S(20000 - whe_wood[i]))
        endif
        set i = i + 1
    endloop
endfunction

function WHE_Lives takes nothing returns nothing
    local integer i = 0
    if whe_n == 0 then
        call TimerStart(GetExpiredTimer(), 0.25, true, function WHE_Lives)
    endif
    loop
        exitwhen i == 5
        if ModuloInteger(whe_n, 12) == 0 then
            if whe_n > 0 then
                call WHE_Row(i, whe_life[i])
            endif
            set whe_life[i] = "life " + R2SW(TimerGetElapsed(whe_clock), 1, 2)
        endif
        set whe_life[i] = whe_life[i] + " " + R2SW(GetUnitState(whe_site[i], UNIT_STATE_LIFE), 1, 1)
        set i = i + 1
    endloop
    set whe_n = whe_n + 1
endfunction

function WHE_Watch takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 5
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 20000)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 20000)
        set whe_gold[i] = 20000
        set whe_wood[i] = 20000
        set i = i + 1
    endloop
endfunction

function WHE_On takes nothing returns nothing
    set whe_on = true
endfunction

function WHE_Hold takes nothing returns nothing
    call PauseUnit(whe_who[0], true)
    call PauseUnit(whe_who[2], true)
    call IssueTargetOrder(whe_king[1], "thunderbolt", whe_who[1])
    call IssueTargetOrder(whe_king[3], "thunderbolt", whe_who[3])
    call IssueTargetOrder(whe_king[4], "thunderbolt", whe_who[4])
endfunction

function WHE_Free takes nothing returns nothing
    call PauseUnit(whe_who[0], false)
    call PauseUnit(whe_who[2], false)
endfunction

function WHE_Finish takes nothing returns nothing
    set whe_on = false
    call WHE_End()
endfunction

function WHE_King takes integer i, real x, real y returns nothing
    set whe_king[i] = CreateUnit(Player(11), 'Hmkg', x + 60.0, y + 420.0, 270.0)
    call SetUnitState(whe_king[i], UNIT_STATE_MANA, 200.0)
    call SelectHeroSkill(whe_king[i], 'AHtb')
    call SetUnitInvulnerable(whe_king[i], true)
endfunction

function WHE_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger o = CreateTrigger()
    local integer i = 0
    local real x
    local real y
    local player p
    loop
        exitwhen i == 5
        set p = Player(i)
        set x = -1500.0 + 1500.0 * ModuloInteger(i, 3)
        set y = 1000.0 - 2000.0 * (i / 3)
        call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 20000)
        call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 20000)
        call SetPlayerState(p, PLAYER_STATE_FOOD_CAP_CEILING, 100)
        call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
        call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
        call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_CAST, null)
        call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
        call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_FINISH, null)
        call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
        call TriggerRegisterPlayerUnitEvent(o, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(o, p, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(o, p, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        set whe_who[i] = CreateUnit(p, 'hpea', x - 160.0, y, 0.0)
        if i < 2 then
            set whe_site[i] = CreateUnit(p, 'hhou', x, y, 270.0)
            call SetUnitState(whe_site[i], UNIT_STATE_LIFE, 100.0)
        elseif i < 4 then
            set whe_other[i] = whe_who[i]
            set whe_who[i] = CreateUnit(p, 'hpea', x, y - 200.0, 90.0)
            call IssueBuildOrderById(whe_other[i], 'hhou', x, y)
        else
            call IssueBuildOrderById(whe_who[i], 'hhou', x, y)
        endif
        if i == 1 or i > 2 then
            call WHE_King(i, x, y)
        endif
        set i = i + 1
    endloop
    call TriggerAddAction(t, function WHE_Spell)
    call TriggerAddAction(o, function WHE_Order)
    set whe_clock = CreateTimer()
    call TimerStart(whe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.5, false, function WHE_Help)
    call TimerStart(CreateTimer(), 5.0, false, function WHE_Watch)
    call TimerStart(CreateTimer(), 5.25, false, function WHE_Lives)
    call TimerStart(CreateTimer(), 5.9, false, function WHE_On)
    call TimerStart(CreateTimer(), 6.0, false, function WHE_Hold)
    call TimerStart(CreateTimer(), 7.4, false, function WHE_Free)
    call TimerStart(CreateTimer(), 0.01, true, function WHE_Look)
    call TimerStart(CreateTimer(), 14.4, false, function WHE_Finish)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function WHE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function WHE_Run)
endfunction
