// SCENE for input-probe.py (#3302): what an item does to the crosshair of a spell that waits for its target. A Mountain
// King with Storm Bolt, a Potion of Healing in slot 1 and a Wand of Negation in slot 2 stands 160 from a hostile Footman.
// The script (input-potion-aim.txt) opens a crosshair, uses an item, then clicks on the Footman:
//   s1 Storm Bolt alone                          s2 Storm Bolt, the potion by its key
//   s3 Storm Bolt, the potion by a click         s4 Storm Bolt, the potion at full life, which is refused
//   s5 Attack, the potion by its key             s6 Storm Bolt, the wand by its key, which opens a crosshair of its own
//   s7 Storm Bolt, the potion by its key, Escape
// Rows beside the lib's: EV with each order of the Mountain King, USE with each item used and CAST with each spell.
// globals
//     unit pa_hero = null
//     unit pa_aim = null
// endglobals

function PA_Order takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = OrderId2String(GetIssuedOrderId())
    if s == null or s == "" then
        set s = I2S(GetIssuedOrderId())
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = s + " at " + IP_Name(GetOrderTargetUnit())
    elseif e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = s + " at a point"
    endif
    call IP_Row("EV " + IP_Name(GetTriggerUnit()) + " " + s)
endfunction

function PA_Use takes nothing returns nothing
    call IP_Row("USE " + GetItemName(GetManipulatedItem()) + ", life " + I2S(R2I(GetWidgetLife(pa_hero))))
endfunction

function PA_Cast takes nothing returns nothing
    call IP_Row("CAST " + GetObjectName(GetSpellAbilityId()) + " at " + IP_Name(GetSpellTargetUnit()))
endfunction

function Scene_Stage takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    set pa_hero = IP_Make(Player(0), 'Hmkg', x, y, "king")
    call SelectHeroSkill(pa_hero, 'AHtb')
    call UnitAddItemById(pa_hero, 'phea')
    call UnitAddItemById(pa_hero, 'wneg')
    if ip_stage != 4 then
        call SetWidgetLife(pa_hero, 100.0)
    endif
    set pa_aim = IP_Make(Player(1), 'hfoo', x + 160.0, y, "foe")
    call PauseUnit(pa_aim, true)
    call SetWidgetLife(pa_aim, 400.0)
    call IP_Watch(pa_hero)
    call ClearSelection()
    call SelectUnit(pa_hero, true)
    call SetCameraPosition(x, y)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function PA_Order)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_USE_ITEM, null)
    call TriggerAddAction(t, function PA_Use)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function PA_Cast)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(75.0)
endfunction
