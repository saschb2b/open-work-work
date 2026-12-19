// SCENE for input-probe.py: the "Select Target" line (GlobalStrings SELECTTARGET) while a command waits for its target.
// Player 0 stands at the start location with one unit of each kind of target mode; enemies, a tree and a gold mine are
// in view. Each chat line sN selects one of them, the script then presses the command's key and takes a shot. The
// pictures are the result.
// globals
//     unit array th_u
// endglobals

function Scene_Units takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    local unit u
    set th_u[1] = IP_Make(Player(0), 'hfoo', x - 400.0, y + 100.0, "footman")
    set th_u[2] = IP_Make(Player(0), 'hpea', x - 300.0, y + 100.0, "peasant")
    set th_u[3] = IP_Make(Player(0), 'Hpal', x - 200.0, y + 100.0, "paladin")
    call SetHeroLevel(th_u[3], 6, false)
    call SelectHeroSkill(th_u[3], 'AHhb')
    call UnitAddItem(th_u[3], IP_Item('whwd', x, y))
    call UnitAddItem(th_u[3], IP_Item('phea', x, y))
    call UnitAddItem(th_u[3], IP_Item('stel', x, y))
    call UnitAddItem(th_u[3], IP_Item('ofir', x, y))
    set th_u[4] = IP_Make(Player(0), 'Hamg', x - 100.0, y + 100.0, "archmage")
    call SetHeroLevel(th_u[4], 6, false)
    call SelectHeroSkill(th_u[4], 'AHbz')
    call SelectHeroSkill(th_u[4], 'AHmt')
    set th_u[5] = IP_Make(Player(0), 'hbar', x - 600.0, y - 300.0, "barracks")
    set th_u[6] = IP_Make(Player(0), 'hmtm', x, y + 100.0, "mortar")
    set th_u[7] = IP_Make(Player(0), 'nzep', x + 100.0, y + 100.0, "zeppelin")
    set th_u[9] = IP_Make(Player(0), 'etol', x + 500.0, y + 500.0, "tree")
    call IssueImmediateOrder(th_u[9], "unroot")
    set th_u[10] = IP_Make(Player(0), 'hmpr', x + 300.0, y + 100.0, "priest")
    set u = IP_Make(Player(1), 'hfoo', x + 400.0, y - 150.0, "enemy")
    call PauseUnit(u, true)
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call ClearTextMessages()
    call ClearSelection()
    call SelectUnit(th_u[ip_stage], true)
    if ip_stage == 1 then
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 600.0, "A game message: DisplayTimedTextToPlayer")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call Scene_Units()
    call IP_Begin(900.0)
endfunction
