// Scene for input-probe.py (issue #2108): which parts of the picture go on while a single-player game stands still.
// A Priest with its autocast Heal on is selected (portrait, autocast border), a signal marks the minimap, a text tag
// climbs and a Fountain of Health plays in the world. The script then opens, one after the other, the game menu and a
// script dialog (chat line s1), and shoots both several times (docs/games/warcraft-3/pause-and-modal-ui.md).
//
// globals
//     unit ph_unit = null
// endglobals
function Ph_Signal takes nothing returns nothing
    local texttag t = CreateTextTag()
    call SetTextTagText(t, "climbing", 0.024)
    call SetTextTagPos(t, GetUnitX(ph_unit) + 200.0, GetUnitY(ph_unit), 0.0)
    call SetTextTagVelocity(t, 0.0, 0.004)
    call SetTextTagPermanent(t, false)
    call SetTextTagLifespan(t, 30.0)
    call SetTextTagVisibility(t, true)
    call PingMinimap(GetUnitX(ph_unit), GetUnitY(ph_unit), 30.0)
endfunction

function Scene_Stage takes nothing returns nothing
    local dialog d = DialogCreate()
    call Ph_Signal()
    call DialogSetMessage(d, "Choose")
    call DialogAddButton(d, "Go", 'G')
    call DialogDisplay(Player(0), d, true)
endfunction

function Ph_Select takes nothing returns nothing
    call ClearSelection()
    call SelectUnit(ph_unit, true)
    call SetCameraPosition(GetUnitX(ph_unit), GetUnitY(ph_unit))
    call IssueImmediateOrder(ph_unit, "healon")
    call Ph_Signal()
endfunction

function Probe_Start takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    set ph_unit = IP_Make(Player(0), 'hmpr', x - 300.0, y + 100.0, "priest")
    call CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nfoh', x - 600.0, y + 300.0, 270.0)
    call TimerStart(CreateTimer(), 1.0, false, function Ph_Select)
    call IP_Begin(20.0)
endfunction
