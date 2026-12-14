// SCENE for input-probe.py: control groups, the idle worker key, Space. Stage s1: Footmen F1 F2 and Riflemen R1 R2 on a
// row (screen y 315, x 338 453 567 682), a Priest P below (y 415, x 510), a Knight KFAR 3500 east and a Footman FFAR
// 3000 west, 800 north; the script assigns, recalls, double-taps and appends groups. Stage s2: eight Peasants, four of
// them idle at once (W1..W4 far from each other), four moved, one more joins when it arrives; F8 is pressed ten
// times, 1.2 s apart. Stage s3: Space with no alert in the history, then a building finishing off screen, then Space.
// globals
//     real gp_x = 0.0
//     real gp_y = 0.0
//     unit array gp_u
// endglobals

function GP_Mk takes integer n, integer id, real dx, real dy, string name returns nothing
    set gp_u[n] = IP_Make(Player(0), id, gp_x + dx, gp_y + dy, name)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i
    call SetCameraPosition(gp_x, gp_y)
    if ip_stage == 1 then
        call GP_Mk(0, 'hfoo', -300.0, 0.0, "F1")
        call GP_Mk(1, 'hfoo', -100.0, 0.0, "F2")
        call GP_Mk(2, 'hrif', 100.0, 0.0, "R1")
        call GP_Mk(3, 'hrif', 300.0, 0.0, "R2")
        call GP_Mk(4, 'hmpr', 0.0, -190.0, "P")
        call GP_Mk(5, 'hkni', 3500.0, 0.0, "KFAR")
        call GP_Mk(6, 'hfoo', -3000.0, 800.0, "FFAR")
    elseif ip_stage == 2 then
        call GP_Mk(0, 'hpea', 2500.0, 2500.0, "W1")
        call GP_Mk(1, 'hpea', -2500.0, 2500.0, "W2")
        call GP_Mk(2, 'hpea', 2500.0, -2500.0, "W3")
        call GP_Mk(3, 'hpea', -2500.0, -2500.0, "W4")
        call GP_Mk(4, 'hpea', 0.0, 3000.0, "W5")
        call GP_Mk(5, 'hpea', 0.0, -3000.0, "W6")
        call GP_Mk(6, 'hpea', 3500.0, 0.0, "W7")
        call GP_Mk(7, 'hpea', -3500.0, 0.0, "W8")
        call GP_Mk(8, 'hfoo', 0.0, 0.0, "F")
        call IssuePointOrder(gp_u[4], "move", gp_x + 200.0, gp_y + 3000.0)
        call IssuePointOrder(gp_u[5], "move", gp_x + 200.0, gp_y - 3000.0)
        call IssuePointOrder(gp_u[6], "move", gp_x + 3300.0, gp_y)
        call IssuePointOrder(gp_u[7], "move", gp_x - 3300.0, gp_y)
        set i = 0
        loop
            exitwhen i > 7
            call IP_Watch(gp_u[i])
            set i = i + 1
        endloop
    elseif ip_stage == 3 then
        call GP_Mk(0, 'hfoo', 0.0, 0.0, "F")
        call GP_Mk(1, 'hbar', 3000.0, 0.0, "B")
        call SetUnitState(gp_u[1], UNIT_STATE_LIFE, 5.0)
        call GP_Mk(2, 'hpea', 3000.0, -400.0, "builder")
        call SelectUnit(gp_u[0], true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set gp_x = GetStartLocationX(0)
    set gp_y = GetStartLocationY(0)
    call SetCameraPosition(gp_x, gp_y)
    call IP_Begin(900.0)
endfunction
