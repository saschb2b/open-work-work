// SCENE for input-probe.py: queues. Stage s1: a Footman is Shift-right-clicked along a line of 44 screen points; its
// position (POS, every second, rounded to 16) shows how many of them it walked to (the last one reached is where it
// stops). Stage s2: Shift-attack-move clicks (A, then Shift-clicks) the same way. Stage s3: a Barracks, whose first
// button the script clicks plain, with Shift, with Ctrl and with Shift+Ctrl; the gold falls by 135 for each Footman
// queued (RES rows), then Escape cancels from the back (the gold comes back). Stage s4 the same at a Town Hall
// (Peasant, 75 gold) with the queue filled past the 7 slots. Stage s5: a Peasant is Shift-ordered to build Farms at
// four points, then its order and the gold are logged as they run.
// globals
//     unit qu_a = null
//     string qu_last = ""
//     real qu_x = 0.0
//     real qu_y = 0.0
// endglobals

function QU_Pos takes nothing returns nothing
    local string now
    if qu_a != null then
        set now = IP_Round(GetUnitX(qu_a)) + " " + IP_Round(GetUnitY(qu_a))
        if now != qu_last then
            set qu_last = now
            call IP_Row("POS " + now)
        endif
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local unit u
    set qu_last = ""
    set qu_a = null
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 3000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 300)
    call SetCameraPosition(qu_x, qu_y)
    if ip_stage == 1 or ip_stage == 2 then
        set qu_a = IP_Make(Player(0), 'hfoo', qu_x - 900.0, qu_y, "foot")
        call SelectUnit(qu_a, true)
    elseif ip_stage == 3 then
        set u = IP_Make(Player(0), 'hbar', qu_x, qu_y, "barracks")
        call SelectUnit(u, true)
        call IP_Make(Player(0), 'hhou', qu_x + 500.0, qu_y + 500.0, "farm1")
        call IP_Make(Player(0), 'hhou', qu_x + 700.0, qu_y + 500.0, "farm2")
        call IP_Make(Player(0), 'hhou', qu_x + 900.0, qu_y + 500.0, "farm3")
    elseif ip_stage == 4 then
        set u = IP_Make(Player(0), 'htow', qu_x, qu_y, "hall")
        call SelectUnit(u, true)
    elseif ip_stage == 5 then
        set qu_a = IP_Make(Player(0), 'hpea', qu_x - 600.0, qu_y, "peasant")
        call IP_Watch(qu_a)
        call SelectUnit(qu_a, true)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set qu_x = GetStartLocationX(0)
    set qu_y = GetStartLocationY(0)
    call TimerStart(CreateTimer(), 1.0, true, function QU_Pos)
    call SetCameraPosition(qu_x, qu_y)
    call IP_Begin(600.0)
endfunction
