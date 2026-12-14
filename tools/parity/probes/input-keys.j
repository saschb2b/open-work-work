// SCENE for input-probe.py: what each letter key does on a command card. Stage sN selects the Nth unit below (a
// Footman, Peasant, Barracks, Town Hall, level 3 Paladin, Priest, Rifleman, Mortar Team, Knight, Blacksmith); the script
// presses a to z, one at a time, shooting the HUD 0.35 s after each key and pressing Escape after the shot. Compare the
// pairs of shots (`input-diff.py input-keys`): a key that opens a menu or arms a target mode in one engine only is a
// hotkey difference. The ORD rows show orders the keys gave, RES rows what they bought.
// globals
//     integer array ky_id
//     integer ky_n = 0
//     real ky_x = 0.0
//     real ky_y = 0.0
// endglobals

function KY_Add takes integer id returns nothing
    set ky_id[ky_n] = id
    set ky_n = ky_n + 1
endfunction

function Scene_Stage takes nothing returns nothing
    local unit u = CreateUnit(Player(0), ky_id[ip_stage - 1], ky_x, ky_y, 270.0)
    local integer i = 0
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 9000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 9000)
    call SetPlayerState(Player(0), PLAYER_STATE_FOOD_CAP_CEILING, 300)
    set ip_made[ip_mades] = u
    set ip_mades = ip_mades + 1
    call IP_Tag(u, I2S(ip_stage))
    if IsUnitType(u, UNIT_TYPE_HERO) then
        call SetHeroLevel(u, 3, false)
    endif
    call IP_Watch(u)
    call IP_Make(Player(0), 'hhou', ky_x + 700.0, ky_y + 300.0, "farm1")
    call IP_Make(Player(0), 'hhou', ky_x + 900.0, ky_y + 300.0, "farm2")
    call IP_Make(Player(0), 'hhou', ky_x + 1100.0, ky_y + 300.0, "farm3")
    call IP_Row("MADE " + GetUnitName(u))
    call SelectUnit(u, true)
    call SetCameraPosition(ky_x, ky_y)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ky_x = GetStartLocationX(0)
    set ky_y = GetStartLocationY(0)
    call KY_Add('hfoo')
    call KY_Add('hpea')
    call KY_Add('hbar')
    call KY_Add('htow')
    call KY_Add('Hpal')
    call KY_Add('hmpr')
    call KY_Add('hrif')
    call KY_Add('hmtm')
    call KY_Add('hkni')
    call KY_Add('hbla')
    call SetCameraPosition(ky_x, ky_y)
    call IP_Begin(900.0)
endfunction
