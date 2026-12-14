// SCENE for input-probe.py: minimap pings and alerts, shot over time (the minimap is x 0 to 230, y 575 to 768 at 1024x768;
// the script reads it with input-diff.py or by eye). The camera stays on the start location; everything happens 3500
// east or 3500 north, off screen. Stages: s1 PingMinimap on a Town Hall (default colour, 3 s); s2 PingMinimapEx
// blue, 5 s, flashy; s3 an enemy Footman attacks an own Footman off screen (the under-attack alert: minimap blip, sound);
// s4 an own Footman dies; s5 a building is hit while a Peasant repairs nothing; s6 a Hero levels up off screen.
// globals
//     real al_x = 0.0
//     real al_y = 0.0
// endglobals

function Scene_Stage takes nothing returns nothing
    local unit u
    local unit e
    call SetCameraPosition(al_x, al_y)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
    set u = IP_Make(Player(0), 'hfoo', al_x, al_y - 300.0, "self")
    call SelectUnit(u, true)
    call IP_Make(Player(0), 'htow', al_x + 3500.0, al_y, "hall")
    if ip_stage == 1 then
        call PingMinimap(al_x + 3500.0, al_y, 3.0)
    elseif ip_stage == 2 then
        call PingMinimapEx(al_x + 3500.0, al_y + 600.0, 5.0, 40, 80, 255, true)
    elseif ip_stage == 3 then
        set u = IP_Make(Player(0), 'hfoo', al_x + 3500.0, al_y + 800.0, "victim")
        set e = IP_Make(Player(2), 'hfoo', al_x + 3560.0, al_y + 800.0, "attacker")
        call SetUnitAcquireRange(e, 800.0)
        call IssueTargetOrder(e, "attack", u)
    elseif ip_stage == 4 then
        set u = IP_Make(Player(0), 'hfoo', al_x + 3500.0, al_y + 800.0, "victim")
        call KillUnit(u)
    elseif ip_stage == 5 then
        set e = IP_Make(Player(2), 'hfoo', al_x + 3500.0, al_y - 400.0, "attacker")
        call SetUnitAcquireRange(e, 800.0)
        call IssueTargetOrder(e, "attack", ip_made[ip_mades - 2])
    elseif ip_stage == 6 then
        set u = IP_Make(Player(0), 'Hpal', al_x, al_y + 3500.0, "hero")
        call SetHeroXP(u, 400, true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set al_x = GetStartLocationX(0)
    set al_y = GetStartLocationY(0)
    call SetCameraPosition(al_x, al_y)
    call IP_Begin(900.0)
endfunction
