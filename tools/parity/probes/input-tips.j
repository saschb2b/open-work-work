// SCENE for input-probe.py: tooltips. Stage sN selects one unit (below) and the script hovers every cell of the command
// card, shooting each after 1.6 s; stage s7 hovers the top bar, the resource fields, the clock, the minimap buttons, the
// portrait, the Hero button and the idle worker button. Units: s1 Footman, s2 Peasant, s3 Barracks, s4 Town Hall, s5
// Paladin level 3 with two items (Claws of Attack, Boots of Speed), s6 Priest. Compare each pair of frames; the frame
// names say stage and cell (rXcY). Stage 7 has a Hero, a Peasant at work (so the idle button shows) and food 51/60.
// globals
//     real tp_x = 0.0
//     real tp_y = 0.0
// endglobals

function Scene_Stage takes nothing returns nothing
    local unit u = null
    local integer n = ip_stage
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1234)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 567)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 300)
    call IP_Make(Player(0), 'htow', tp_x + 700.0, tp_y + 300.0, "hall")
    call IP_Make(Player(0), 'hhou', tp_x + 900.0, tp_y + 300.0, "farm")
    if n == 1 then
        set u = IP_Make(Player(0), 'hfoo', tp_x, tp_y, "u")
    elseif n == 2 then
        set u = IP_Make(Player(0), 'hpea', tp_x, tp_y, "u")
    elseif n == 3 then
        set u = IP_Make(Player(0), 'hbar', tp_x, tp_y, "u")
    elseif n == 4 then
        set u = IP_Make(Player(0), 'htow', tp_x, tp_y, "u")
    elseif n == 5 then
        set u = IP_Make(Player(0), 'Hpal', tp_x, tp_y, "u")
        call SetHeroLevel(u, 3, false)
        call UnitAddItemById(u, 'rat6')
        call UnitAddItemById(u, 'bspd')
    elseif n == 6 then
        set u = IP_Make(Player(0), 'hmpr', tp_x, tp_y, "u")
    elseif n == 7 then
        set u = IP_Make(Player(0), 'Hpal', tp_x, tp_y, "hero")
        call SetHeroLevel(u, 2, false)
        call IP_Make(Player(0), 'hpea', tp_x - 300.0, tp_y, "idle")
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 51)
    endif
    call SetCameraPosition(tp_x, tp_y)
    call SelectUnit(u, true)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set tp_x = GetStartLocationX(0)
    set tp_y = GetStartLocationY(0)
    call SetCameraPosition(tp_x, tp_y)
    call IP_Begin(900.0)
endfunction
