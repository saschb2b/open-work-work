// Scene for input-probe.py (issue #2957): what greys on the HUD while a window is open. A Mountain King with a passive,
// a spell cooling down, two items and an unspent point is selected; a Peon idles. CreateUnit, not IP_Make: the stage
// that opens the script's dialog removes IP_Make's units.
//
// globals
//     unit mg_hero = null
//     dialog mg_dialog = null
// endglobals
function Mg_Select takes nothing returns nothing
    call ClearSelection()
    call SelectUnit(mg_hero, true)
    call SetCameraPosition(GetUnitX(mg_hero), GetUnitY(mg_hero))
    call IssueImmediateOrder(mg_hero, "thunderclap")
endfunction

function Scene_Stage takes nothing returns nothing
    set mg_dialog = DialogCreate()
    call DialogSetMessage(mg_dialog, "Choose")
    call DialogAddButton(mg_dialog, "Go", 'G')
    call DialogDisplay(Player(0), mg_dialog, true)
endfunction

function Probe_Start takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    set mg_hero = CreateUnit(Player(0), 'Hmkg', x - 300.0, y + 100.0, 270.0)
    call SetHeroLevel(mg_hero, 4, false)
    call SelectHeroSkill(mg_hero, 'AHbh')
    call SelectHeroSkill(mg_hero, 'AHtc')
    call SelectHeroSkill(mg_hero, 'AHtb')
    call UnitAddItemById(mg_hero, 'phea')
    call UnitAddItemById(mg_hero, 'ratc')
    call CreateUnit(Player(0), 'hpea', x - 500.0, y + 300.0, 270.0)
    call TimerStart(CreateTimer(), 1.0, false, function Mg_Select)
    call IP_Begin(60.0)
endfunction
