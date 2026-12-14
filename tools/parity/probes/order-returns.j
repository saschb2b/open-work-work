// PROBE (issues #1525, #1532): what the order natives and the item-use natives return. One Paladin of player 0 per
// case, each given its order at 1 s; a paused Neutral Hostile Footman and a paused own Footman stand 300 east of
// each. Logged per case: the native's result, the Paladin's current order right after the call and 0.5 s later.
//   smart-ground   IssuePointOrder(u, "smart", a point 300 south)
//   smart-enemy    IssueTargetOrder(u, "smart", the hostile Footman)
//   smart-ally     IssueTargetOrder(u, "smart", the own Footman)
//   smart-item     IssueTargetOrder(u, "smart", a Potion of Healing on the ground 200 south)
//   attack-ground  IssuePointOrder(u, "attack", a point 300 south)
//   patrol-ground  IssuePointOrder(u, "patrol", a point 300 south)
//   flare-new      UnitUseItemPoint(u, UnitAddItemById(u, 'fgun'), a point 300 south)
//   flare-held     UnitUseItemPoint with a Flare Gun the Paladin got at the map's start
//   wards-held     UnitUseItemPoint with Sentry Wards ('shas'), a point 300 south
//   mine-held      UnitUseItemPoint with Goblin Land Mines ('gobm'), a point 200 south
//   potion-held    UnitUseItem with a Potion of Healing ('phea'), the Paladin at 100 life
//   wand-held      UnitUseItemTarget with a Wand of Illusion ('will') at the own Footman
// Run: tools/oww.py parity tools/parity/probes/order-returns.j --record
// globals
//     unit array or_unit
//     unit array or_foe
//     unit array or_ally
//     item array or_item
//     string array or_name
//     integer or_count = 0
// endglobals

function Or_Ok takes boolean ok returns string
    return I2S(IntegerTertiaryOp(ok, 1, 0))
endfunction

function Or_Later takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= or_count
        call Preload("PROBE " + or_name[i] + " later order=" + I2S(GetUnitCurrentOrder(or_unit[i])))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("order-returns.txt")
endfunction

function Or_Log takes integer i, boolean ok returns nothing
    call Preload("PROBE " + or_name[i] + " ok=" + Or_Ok(ok) + " order=" + I2S(GetUnitCurrentOrder(or_unit[i])))
endfunction

function Or_Go takes nothing returns nothing
    local real x
    local real y
    local integer i = 0
    loop
        exitwhen i >= or_count
        set x = GetUnitX(or_unit[i])
        set y = GetUnitY(or_unit[i])
        if or_name[i] == "smart-ground" then
            call Or_Log(i, IssuePointOrder(or_unit[i], "smart", x, y - 300.0))
        elseif or_name[i] == "smart-enemy" then
            call Or_Log(i, IssueTargetOrder(or_unit[i], "smart", or_foe[i]))
        elseif or_name[i] == "smart-ally" then
            call Or_Log(i, IssueTargetOrder(or_unit[i], "smart", or_ally[i]))
        elseif or_name[i] == "smart-item" then
            call Or_Log(i, IssueTargetOrder(or_unit[i], "smart", or_item[i]))
        elseif or_name[i] == "attack-ground" then
            call Or_Log(i, IssuePointOrder(or_unit[i], "attack", x, y - 300.0))
        elseif or_name[i] == "patrol-ground" then
            call Or_Log(i, IssuePointOrder(or_unit[i], "patrol", x, y - 300.0))
        elseif or_name[i] == "flare-new" then
            call Or_Log(i, UnitUseItemPoint(or_unit[i], UnitAddItemById(or_unit[i], 'fgun'), x, y - 300.0))
        elseif or_name[i] == "mine-held" then
            call Or_Log(i, UnitUseItemPoint(or_unit[i], or_item[i], x, y - 200.0))
        elseif or_name[i] == "potion-held" then
            call Or_Log(i, UnitUseItem(or_unit[i], or_item[i]))
        elseif or_name[i] == "wand-held" then
            call Or_Log(i, UnitUseItemTarget(or_unit[i], or_item[i], or_ally[i]))
        else
            call Or_Log(i, UnitUseItemPoint(or_unit[i], or_item[i], x, y - 300.0))
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.5, false, function Or_Later)
endfunction

// A case: its Paladin, the Footmen 300 east of it, and the item it holds (0 for none).
function Or_Case takes string name, integer held returns nothing
    local integer i = or_count
    local real x = -3700.0 + 900.0 * (i / 6)
    local real y = -3480.0 + 350.0 * ModuloInteger(i, 6)
    set or_name[i] = name
    set or_unit[i] = CreateUnit(Player(0), 'Hpal', x, y, 0.0)
    set or_foe[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', x + 300.0, y + 100.0, 180.0)
    set or_ally[i] = CreateUnit(Player(0), 'hfoo', x + 300.0, y - 100.0, 180.0)
    call PauseUnit(or_foe[i], true)
    call PauseUnit(or_ally[i], true)
    if held != 0 then
        set or_item[i] = UnitAddItemById(or_unit[i], held)
    endif
    set or_count = or_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Or_Case("smart-ground", 0)
    call Or_Case("smart-enemy", 0)
    call Or_Case("smart-ally", 0)
    call Or_Case("smart-item", 0)
    call Or_Case("attack-ground", 0)
    call Or_Case("patrol-ground", 0)
    call Or_Case("flare-new", 0)
    call Or_Case("flare-held", 'fgun')
    call Or_Case("wards-held", 'shas')
    call Or_Case("mine-held", 'gobm')
    call Or_Case("potion-held", 'phea')
    call Or_Case("wand-held", 'will')
    set or_item[3] = CreateItem('phea', GetUnitX(or_unit[3]), GetUnitY(or_unit[3]) - 200.0)
    call SetWidgetLife(or_unit[10], 100.0)
    call TimerStart(CreateTimer(), 1.0, false, function Or_Go)
endfunction
