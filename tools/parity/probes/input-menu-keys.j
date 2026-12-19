// Scene for input-probe.py (issue #2957): what F9 to F12 do while one of their windows is open. A Priest is selected,
// so the command card shows whether it is dimmed, and a quest enables F9.
//
// globals
//     unit mk_unit = null
// endglobals
function Mk_Select takes nothing returns nothing
    call ClearSelection()
    call SelectUnit(mk_unit, true)
    call SetCameraPosition(GetUnitX(mk_unit), GetUnitY(mk_unit))
endfunction

function Probe_Start takes nothing returns nothing
    local quest q = CreateQuest()
    call QuestSetTitle(q, "A quest")
    call QuestSetDescription(q, "It enables F9.")
    call QuestSetIconPath(q, "ReplaceableTextures\\CommandButtons\\BTNFootman.blp")
    call QuestSetRequired(q, true)
    call QuestSetDiscovered(q, true)
    set mk_unit = IP_Make(Player(0), 'hmpr', GetStartLocationX(0) - 300.0, GetStartLocationY(0) + 100.0, "priest")
    call TimerStart(CreateTimer(), 1.0, false, function Mk_Select)
    call IP_Begin(120.0)
endfunction
