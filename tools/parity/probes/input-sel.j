// SCENE for input-probe.py: selection by mouse (rows: SEL names). Every stage sN builds the same layout, so each script
// step starts from nothing selected; the STAGE rows delimit the steps (input-sel.txt lists them). Units never acquire
// targets (IP_Make), so nothing moves while the script clicks. Row A (screen y 315, x 230 322 413 505 597 688 780):
// Footman F1, F2, Rifleman R1, R2, Knight K1, K2, Priest P. Row B (y 415): Footman F3 (x 313), Rifleman R3 (505), an
// allied Footman A (601), an enemy Footman E (217); a Barracks B1 (733, 445) and a Farm H1 (817, 445).
// Control groups, the idle worker key and Space are in input-groups.j.
// globals
//     real se_x = 0.0
//     real se_y = 0.0
// endglobals

function SE_Mk takes player p, integer id, real dx, real dy, string name returns nothing
    call IP_Make(p, id, se_x + dx, se_y + dy, name)
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraPosition(se_x, se_y)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
    call SE_Mk(Player(0), 'hfoo', -480.0, 0.0, "F1")
    call SE_Mk(Player(0), 'hfoo', -320.0, 0.0, "F2")
    call SE_Mk(Player(0), 'hrif', -160.0, 0.0, "R1")
    call SE_Mk(Player(0), 'hrif', 0.0, 0.0, "R2")
    call SE_Mk(Player(0), 'hkni', 160.0, 0.0, "K1")
    call SE_Mk(Player(0), 'hkni', 320.0, 0.0, "K2")
    call SE_Mk(Player(0), 'hmpr', 480.0, 0.0, "P")
    call SE_Mk(Player(0), 'hfoo', -320.0, -192.0, "F3")
    call SE_Mk(Player(0), 'hrif', 0.0, -192.0, "R3")
    call SE_Mk(Player(1), 'hfoo', 160.0, -192.0, "A")
    call SE_Mk(Player(2), 'hfoo', -480.0, -192.0, "E")
    call SE_Mk(Player(0), 'hbar', 380.0, -250.0, "B1")
    call SE_Mk(Player(0), 'hhou', 520.0, -250.0, "H1")
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set se_x = GetStartLocationX(0)
    set se_y = GetStartLocationY(0)
    call SetCameraPosition(se_x, se_y)
    call IP_Begin(900.0)
endfunction
