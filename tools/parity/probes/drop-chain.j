// Creep-drop chain pieces (#1727): a death trigger, GetChangingUnit/GetChangingUnitPrevOwner inside it (null in 1.29.2,
// which every map's DropItems function relies on), ChooseRandomItemEx, UnitDropItem, EnumItemsInRect.
// globals
//     integer probe_n = 0
//     unit probe_u = null
// endglobals

function Probe_Item takes nothing returns nothing
    set probe_n = probe_n + 1
endfunction

function Probe_OnDeath takes nothing returns nothing
    local integer id = ChooseRandomItemEx(ITEM_TYPE_POWERUP, 2)
    call Preload("PROBE death fired lastDying=" + I2S(GetHandleId(bj_lastDyingWidget)) + " trig=" + I2S(GetHandleId(GetTriggerUnit())) + " choose=" + I2S(id))
    call Preload("PROBE hidden=" + I2S(IntegerTertiaryOp(IsUnitHidden(GetTriggerUnit()), 1, 0)) + " changing=" + I2S(GetHandleId(GetChangingUnit())) + " prev=" + I2S(GetPlayerId(GetChangingUnitPrevOwner())))
    call Preload("PROBE drop " + I2S(GetHandleId(UnitDropItem(GetTriggerUnit(), id))))
endfunction

function Probe_End takes nothing returns nothing
    set probe_n = 0
    call EnumItemsInRect(GetWorldBounds(), null, function Probe_Item)
    call Preload("PROBE items_end " + I2S(probe_n))
    call Preload("PROBE done S end")
    call PreloadGenEnd("drop-chain.txt")
endfunction

function Probe_Kill takes nothing returns nothing
    call KillUnit(probe_u)
    call TimerStart(GetExpiredTimer(), 2.0, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local item it
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE choose_p1 " + I2S(ChooseRandomItemEx(ITEM_TYPE_POWERUP, 1)) + " p2 " + I2S(ChooseRandomItemEx(ITEM_TYPE_POWERUP, 2)) + " perm3 " + I2S(ChooseRandomItemEx(ITEM_TYPE_PERMANENT, 3)) + " any3 " + I2S(ChooseRandomItemEx(ITEM_TYPE_ANY, 3)) + " c2 " + I2S(ChooseRandomItem(2)))
    set it = CreateItem('ratc', 0.0, -4000.0)
    call EnumItemsInRect(GetWorldBounds(), null, function Probe_Item)
    call Preload("PROBE items_start " + I2S(probe_n))
    set probe_u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', 300.0, -4000.0, 0.0)
    call TriggerRegisterUnitEvent(t, probe_u, EVENT_UNIT_DEATH)
    call TriggerAddAction(t, function Probe_OnDeath)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Kill)
endfunction
