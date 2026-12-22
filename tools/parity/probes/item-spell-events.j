// PROBE (issue #3291): the spell events of an item used without a target, in order with the item's other events. Each case
// is a fresh Paladin with 300 life and 10 mana who gets one item and uses it 0.5 s later with UnitUseItem. The map's own
// units go first. A line per event of the Paladin has
//   the event: order (immediate), point (a point order), channel, cast, effect, finish, endcast, use (EVENT_PLAYER_UNIT_USE_ITEM),
//   unituse (EVENT_UNIT_USE_ITEM), summon, death; `now` the current order; `ch` the item's charges, -1 once he does not
//   carry it; `hp` and `mp` his life and mana, whole points
// then what the call returned, with the same values, and those values 1 s later. The cases:
//   plain      nothing else
//   full       at full life and mana
//   twice      a second use of a second item of the type inside the same moment
//   walk       while he walks
//   CMD@EVENT  a trigger of that event gives him that order (stop, move), kills him, or removes the item or him (drop)
//   stopagain@EVENT, moveagain@EVENT  the same, and he uses the item once more right after the call
// Run: tools/oww.py parity item-spell-events --ensure --timeout 300
//
// globals
//     integer ise_n = 0
//     integer ise_case = -1
//     integer array ise_type
//     string array ise_how
//     string array ise_at
//     unit ise_u = null
//     item ise_it = null
//     timer ise_wait = null
//     timer ise_act = null
//     trigger ise_unituse = null
//     real ise_x = 0.0
//     real ise_y = 0.0
// endglobals

function Ise_Add takes integer id, string how, string at returns nothing
    set ise_type[ise_n] = id
    set ise_how[ise_n] = how
    set ise_at[ise_n] = at
    set ise_n = ise_n + 1
endfunction

function Ise_State takes nothing returns string
    local integer ch = -1
    if UnitHasItem(ise_u, ise_it) then
        set ch = GetItemCharges(ise_it)
    endif
    return " now " + I2S(GetUnitCurrentOrder(ise_u)) + " ch " + I2S(ch) + " hp " + I2S(R2I(GetWidgetLife(ise_u))) + " mp " + I2S(R2I(GetUnitState(ise_u, UNIT_STATE_MANA)))
endfunction

function Ise_React takes string what returns nothing
    local string how = ise_how[ise_case]
    if ise_at[ise_case] != what then
        return
    endif
    set ise_at[ise_case] = ""
    if how == "stop" or how == "stopagain" then
        call IssueImmediateOrder(ise_u, "stop")
    elseif how == "move" or how == "moveagain" then
        call IssuePointOrder(ise_u, "move", ise_x + 500.0, ise_y)
    elseif how == "kill" then
        call KillUnit(ise_u)
    elseif how == "removeitem" then
        call RemoveItem(ise_it)
    elseif how == "removeunit" then
        call RemoveUnit(ise_u)
    endif
endfunction

function Ise_Log takes string what returns nothing
    local string s = ""
    if ise_u == null or GetTriggerUnit() != ise_u then
        return
    endif
    call Preload("PROBE " + what + Ise_State())
    call Ise_React(what)
endfunction

function Ise_Order takes nothing returns nothing
    call Ise_Log("order")
endfunction

function Ise_Point takes nothing returns nothing
    call Ise_Log("point")
endfunction

function Ise_Channel takes nothing returns nothing
    call Ise_Log("channel")
endfunction

function Ise_Cast takes nothing returns nothing
    call Ise_Log("cast")
endfunction

function Ise_Effect takes nothing returns nothing
    call Ise_Log("effect")
endfunction

function Ise_Finish takes nothing returns nothing
    call Ise_Log("finish")
endfunction

function Ise_EndCast takes nothing returns nothing
    call Ise_Log("endcast")
endfunction

function Ise_UseEvent takes nothing returns nothing
    call Ise_Log("use")
endfunction

function Ise_UnitUse takes nothing returns nothing
    call Ise_Log("unituse")
endfunction

function Ise_Summon takes nothing returns nothing
    call Ise_Log("summon")
endfunction

function Ise_Death takes nothing returns nothing
    call Ise_Log("death")
endfunction

function Ise_Later takes nothing returns nothing
    call Preload("PROBE later" + Ise_State())
endfunction

function Ise_Go takes nothing returns nothing
    local string s = "refused"
    local item second = null
    if ise_how[ise_case] == "twice" then
        set second = UnitAddItemById(ise_u, ise_type[ise_case])
    elseif ise_how[ise_case] == "stopagain" or ise_how[ise_case] == "moveagain" then
        set second = ise_it
    endif
    if UnitUseItem(ise_u, ise_it) then
        set s = "taken"
    endif
    call Preload("PROBE " + s + Ise_State())
    if second != null then
        set s = "again refused"
        if UnitUseItem(ise_u, second) then
            set s = "again taken"
        endif
        call Preload("PROBE " + s + Ise_State())
    endif
    set second = null
    call TimerStart(ise_act, 1.0, false, function Ise_Later)
endfunction

function Ise_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Ise_Clear takes nothing returns nothing
    local group g = CreateGroup()
    set ise_u = null
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Ise_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Ise_Next takes nothing returns nothing
    call PauseTimer(ise_act)
    call Ise_Clear()
    set ise_case = ise_case + 1
    if ise_case >= ise_n then
        call PauseTimer(ise_wait)
        call Preload("PROBE done S end")
        call PreloadGenEnd("itemspellevents.txt")
        return
    endif
    call Preload("PROBE case " + I2S(ise_case) + " " + I2S(ise_type[ise_case]) + " " + ise_how[ise_case] + "@" + ise_at[ise_case])
    set ise_u = CreateUnit(Player(0), 'Hpal', ise_x, ise_y, 270.0)
    set ise_it = UnitAddItemById(ise_u, ise_type[ise_case])
    if ise_how[ise_case] != "full" then
        call SetWidgetLife(ise_u, 300.0)
        call SetUnitState(ise_u, UNIT_STATE_MANA, 10.0)
    endif
    if ise_how[ise_case] == "walk" then
        call IssuePointOrder(ise_u, "move", ise_x + 900.0, ise_y)
    endif
    set ise_unituse = CreateTrigger()
    call TriggerRegisterUnitEvent(ise_unituse, ise_u, EVENT_UNIT_USE_ITEM)
    call TriggerAddAction(ise_unituse, function Ise_UnitUse)
    call TimerStart(ise_act, 0.5, false, function Ise_Go)
endfunction

function Ise_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Ise_Cases takes nothing returns nothing
    call Ise_Add('phea', "plain", "")
    call Ise_Add('phea', "full", "")
    call Ise_Add('phea', "twice", "")
    call Ise_Add('phea', "walk", "")
    call Ise_Add('phea', "stop", "channel")
    call Ise_Add('phea', "stop", "effect")
    call Ise_Add('phea', "stop", "endcast")
    call Ise_Add('phea', "move", "order")
    call Ise_Add('phea', "move", "channel")
    call Ise_Add('phea', "move", "effect")
    call Ise_Add('phea', "move", "endcast")
    call Ise_Add('phea', "kill", "channel")
    call Ise_Add('phea', "kill", "effect")
    call Ise_Add('phea', "removeitem", "order")
    call Ise_Add('phea', "removeitem", "channel")
    call Ise_Add('phea', "removeitem", "effect")
    call Ise_Add('phea', "removeunit", "effect")
    call Ise_Add('pman', "plain", "")
    call Ise_Add('pman', "full", "")
    call Ise_Add('pclr', "plain", "")
    call Ise_Add('pnvu', "plain", "")
    call Ise_Add('pinv', "plain", "")
    call Ise_Add('shea', "plain", "")
    call Ise_Add('spro', "walk", "")
    call Ise_Add('fgsk', "plain", "")
    call Ise_Add('mcri', "plain", "")
    call Ise_Add('moon', "plain", "")
    call Ise_Add('srrc', "plain", "")
    call Ise_Add('ankh', "plain", "")
    call Ise_Add('rhe1', "plain", "")
    call Ise_Add('phea', "stopagain", "effect")
    call Ise_Add('phea', "moveagain", "effect")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set ise_wait = CreateTimer()
    set ise_act = CreateTimer()
    set ise_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set ise_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call Ise_Cases()
    call Ise_On(EVENT_PLAYER_UNIT_ISSUED_ORDER, function Ise_Order)
    call Ise_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Ise_Point)
    call Ise_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Ise_Channel)
    call Ise_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Ise_Cast)
    call Ise_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Ise_Effect)
    call Ise_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Ise_Finish)
    call Ise_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Ise_EndCast)
    call Ise_On(EVENT_PLAYER_UNIT_USE_ITEM, function Ise_UseEvent)
    call Ise_On(EVENT_PLAYER_UNIT_SUMMON, function Ise_Summon)
    call Ise_On(EVENT_PLAYER_UNIT_DEATH, function Ise_Death)
    call Ise_Next()
    call TimerStart(ise_wait, 2.5, true, function Ise_Next)
endfunction
