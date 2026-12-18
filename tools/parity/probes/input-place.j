// SCENE for input-probe.py: the pointer, the building ghost and its green and red squares while a player places a
// building (#2769). Player 0 stands at the start location with a Town Hall west, a Gold Mine east, and own and enemy
// Footmen south, one of each paused. Each chat line sN selects a unit that places something: s1 a Peasant (Farm, Town Hall), s2 an Acolyte
// (Haunted Gold Mine, Ziggurat), s3 an uprooted Tree of Life (Root), s4 a Paladin with a Tiny Great Hall. The script
// then presses the build keys, moves the pointer and takes a shot of each case; s1 also takes Attack's pointer as the
// reference. The pictures are the result; the rows only say that every stage came.
// globals
//     unit array pl_u
//     boolean pl_made = false
// endglobals

function Scene_Units takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    set pl_u[0] = IP_Make(Player(0), 'htow', x - 448.0, y + 128.0, "hall")
    set pl_u[0] = IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', x + 576.0, y + 128.0, "mine")
    call SetResourceAmount(pl_u[0], 12500)
    set pl_u[0] = IP_Make(Player(0), 'hfoo', x - 250.0, y - 350.0, "own")
    call PauseUnit(pl_u[0], true)
    set pl_u[0] = IP_Make(Player(1), 'hfoo', x + 250.0, y - 350.0, "enemy")
    call PauseUnit(pl_u[0], true)
    set pl_u[0] = IP_Make(Player(0), 'hfoo', x, y - 350.0, "own-free")
    set pl_u[0] = IP_Make(Player(1), 'hfoo', x + 120.0, y - 350.0, "enemy-free")
    set pl_u[1] = IP_Make(Player(0), 'hpea', x - 60.0, y - 500.0, "peasant")
    set pl_u[2] = IP_Make(Player(0), 'uaco', x + 60.0, y - 500.0, "acolyte")
    set pl_u[3] = IP_Make(Player(0), 'etol', x - 200.0, y + 700.0, "tree")
    call IssueImmediateOrder(pl_u[3], "unroot")
    set pl_u[4] = IP_Make(Player(0), 'Hpal', x + 150.0, y - 500.0, "paladin")
    call UnitAddItem(pl_u[4], IP_Item('tgrh', x, y))
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call ClearSelection()
    call SelectUnit(pl_u[ip_stage], true)
    call IP_Row("STAGE " + I2S(ip_stage))
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call Scene_Units()
    call IP_Begin(900.0)
endfunction
