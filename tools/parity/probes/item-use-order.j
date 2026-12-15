// PROBE (issue #1552): a script's targeted item use as the unit's current order, over time. One Paladin of player 0
// per case, a paused own Footman 300 east (or 900 east for wand-far) of each; at 1 s:
//   flare1    UnitUseItemPoint, a Flare Gun in slot 1, a point 300 south
//   flare3    the same with the Flare Gun in slot 3 (two Rings of Protection before it)
//   mine1     UnitUseItemPoint, Goblin Land Mines in slot 1, a point 200 south
//   straight  the same walk, already facing south
//   wand1     UnitUseItemTarget, a Wand of Illusion in slot 1, at the Footman 300 east
//   wandfar   the same at a Footman 900 east, beyond the wand's range
//   potion1   UnitUseItem, a Potion of Healing in slot 1, the Paladin at 100 life
// Logged per case: "NAME order N T" at every change of GetUnitCurrentOrder (10 ms samples, the first right after the
// call), "NAME issued KIND N T" for each issued-order event (KIND imm, point or target, N GetIssuedOrderId) and
// "NAME spell PHASE T" for SPELL_CAST, SPELL_EFFECT and SPELL_ENDCAST, T in hundredths of a second since the call.
// Also log both walks south and facing in degrees through the first half second (#1563).
// Run: tools/oww.py parity tools/parity/probes/item-use-order.j --record
// globals
//     unit array iu_unit
//     unit array iu_ally
//     item array iu_item
//     string array iu_name
//     integer array iu_last
//     integer iu_count = 0
//     timer iu_clock = null
//     integer iu_ticks = 0
//     boolean iu_started = false
//     real array iu_start_y
// endglobals

function Iu_Time takes nothing returns string
    return I2S(R2I(TimerGetElapsed(iu_clock) * 100.0 + 0.5))
endfunction

function Iu_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= iu_count
        if iu_unit[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Iu_Sample takes nothing returns nothing
    local integer i = 0
    local integer o
    loop
        exitwhen i >= iu_count
        if iu_ticks <= 50 and (iu_name[i] == "mine1" or iu_name[i] == "straight") then
            call Preload("PROBE " + iu_name[i] + " walk " + Iu_Time() + " " + R2S(iu_start_y[i] - GetUnitY(iu_unit[i])) + " " + R2S(GetUnitFacing(iu_unit[i])))
        endif
        set o = GetUnitCurrentOrder(iu_unit[i])
        if o != iu_last[i] then
            set iu_last[i] = o
            call Preload("PROBE " + iu_name[i] + " order " + I2S(o) + " " + Iu_Time())
        endif
        set i = i + 1
    endloop
endfunction

function Iu_Tick takes nothing returns nothing
    set iu_ticks = iu_ticks + 1
    call Iu_Sample()
    if iu_ticks == 250 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-use-order.txt")
    endif
endfunction

function Iu_Event takes string what returns nothing
    local integer i = Iu_Index(GetTriggerUnit())
    if i >= 0 and iu_started then
        call Preload("PROBE " + iu_name[i] + " " + what + " " + Iu_Time())
    endif
endfunction

function Iu_OnImm takes nothing returns nothing
    call Iu_Event("issued imm " + I2S(GetIssuedOrderId()))
endfunction

function Iu_OnPoint takes nothing returns nothing
    call Iu_Event("issued point " + I2S(GetIssuedOrderId()))
endfunction

function Iu_OnTarget takes nothing returns nothing
    call Iu_Event("issued target " + I2S(GetIssuedOrderId()))
endfunction

function Iu_OnCast takes nothing returns nothing
    call Iu_Event("spell cast")
endfunction

function Iu_OnEffect takes nothing returns nothing
    call Iu_Event("spell effect")
endfunction

function Iu_OnEnd takes nothing returns nothing
    call Iu_Event("spell endcast")
endfunction

function Iu_Go takes nothing returns nothing
    local real x
    local real y
    local integer i = 0
    call TimerStart(iu_clock, 1000.0, false, null)
    set iu_started = true
    loop
        exitwhen i >= iu_count
        set x = GetUnitX(iu_unit[i])
        set y = GetUnitY(iu_unit[i])
        if iu_name[i] == "mine1" or iu_name[i] == "straight" then
            set iu_start_y[i] = y
            call Preload("PROBE " + iu_name[i] + " turn " + R2S(GetUnitTurnSpeed(iu_unit[i])) + " " + R2S(GetUnitPropWindow(iu_unit[i])))
            call UnitUseItemPoint(iu_unit[i], iu_item[i], x, y - 200.0)
        elseif iu_name[i] == "wand1" or iu_name[i] == "wandfar" then
            call UnitUseItemTarget(iu_unit[i], iu_item[i], iu_ally[i])
        elseif iu_name[i] == "potion1" then
            call UnitUseItem(iu_unit[i], iu_item[i])
        else
            call UnitUseItemPoint(iu_unit[i], iu_item[i], x, y - 300.0)
        endif
        set i = i + 1
    endloop
    call Iu_Sample()
    call TimerStart(CreateTimer(), 0.01, true, function Iu_Tick)
endfunction

// A case: its Paladin, the paused Footman `ally` east of it, and the item it uses in slot `slot` (1-based).
function Iu_Case takes string name, integer id, integer slot, real ally returns nothing
    local integer i = iu_count
    local real x = -3700.0 + 1400.0 * (i / 3)
    local real y = -3480.0 + 400.0 * ModuloInteger(i, 3)
    local integer s = 1
    set iu_name[i] = name
    set iu_unit[i] = CreateUnit(Player(0), 'Hpal', x, y, 0.0)
    set iu_ally[i] = CreateUnit(Player(0), 'hfoo', x + ally, y, 180.0)
    call PauseUnit(iu_ally[i], true)
    loop
        exitwhen s >= slot
        call UnitAddItemById(iu_unit[i], 'rde1')
        set s = s + 1
    endloop
    set iu_item[i] = UnitAddItemById(iu_unit[i], id)
    set iu_last[i] = GetUnitCurrentOrder(iu_unit[i])
    set iu_count = iu_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger imm = CreateTrigger()
    local trigger pt = CreateTrigger()
    local trigger tg = CreateTrigger()
    local trigger c = CreateTrigger()
    local trigger e = CreateTrigger()
    local trigger f = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set iu_clock = CreateTimer()
    call Iu_Case("flare1", 'fgun', 1, 300.0)
    call Iu_Case("flare3", 'fgun', 3, 300.0)
    call Iu_Case("mine1", 'gobm', 1, 300.0)
    call Iu_Case("wand1", 'will', 1, 300.0)
    call Iu_Case("wandfar", 'will', 1, 900.0)
    call Iu_Case("potion1", 'phea', 1, 300.0)
    call Iu_Case("straight", 'gobm', 1, 300.0)
    call SetUnitFacing(iu_unit[6], 270.0)
    call SetWidgetLife(iu_unit[5], 100.0)
    call TriggerRegisterPlayerUnitEvent(imm, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(imm, function Iu_OnImm)
    call TriggerRegisterPlayerUnitEvent(pt, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerAddAction(pt, function Iu_OnPoint)
    call TriggerRegisterPlayerUnitEvent(tg, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(tg, function Iu_OnTarget)
    call TriggerRegisterPlayerUnitEvent(c, Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerAddAction(c, function Iu_OnCast)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(e, function Iu_OnEffect)
    call TriggerRegisterPlayerUnitEvent(f, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(f, function Iu_OnEnd)
    call TimerStart(CreateTimer(), 1.0, false, function Iu_Go)
endfunction
