// Which Gold Mine a computer takes for its next expansion, and whom it finds in the way there (#3392). The computer is
// Player(1), with a Town Hall at (3776,4928) by the mine at (4288,5504). The map has five more mines: A (1920,2752),
// B (-4288,6080), C (4480,-6656), D (-1856,-2944) and E (-4160,-6080). Each holds 12500, or 100 where the scene has none
// of it. An enemy is a unit of Player(0), an ally's hall one of Player(2), a creep a Gnoll. All of them are paused. A mine
// or a creep is shut in by a ring of path blockers. A row has the seconds since the scene began, the number of the site,
// its place and the foe.
//   1       all mines
//   2       A is shut in
//   3       A and B alone have gold, both shut in
//   4, 5    an enemy 1400 from A; 1600 from it
//   6       A and B alone have gold, with an enemy at each
//   7       the same with A shut in and no enemy there
//   8       a creep at A
//   9, 10   A holds 600; 601
//   11, 12  an ally's Town Hall 1152 from A; 1280 from it
//   13      A alone has gold, and an enemy's Town Hall stands at it
//   14      A alone is empty, and a new mine 1280 west of it has gold
//   15      two creeps at A, the first 704 from it and shut in, the second 1120 from it
//   16      the first of them alone
//   17      as 15 with a gap in the ring on the far side
//   18      A has no gold until 2.5 s. Asked once a second
//   19      no mine has gold, and A gets some at 2.5 s. Asked once a second
//   20      the computer has a Haunted Gold Mine at A
//   21, 22  the computer has a second Town Hall 1984 from A; 1152 from it
// Run with: python3 tools/oww.py parity ai-next-expansion --timeout 700 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-next-expansion.ai=tools/parity/probes/ai-next-expansion.ai
// globals
//     integer nx_scene = 0
//     integer nx_step = 0
//     integer nx_walls = 0
//     integer nx_made = 0
//     integer nx_next = 0
//     integer nx_x = 0
//     integer nx_y = 0
//     string nx_time = ""
//     unit nx_hall = null
//     unit nx_home = null
//     unit array nx_mine
//     destructable array nx_wall
// endglobals

function NX_Wall takes real x, real y returns nothing
    set nx_walls = nx_walls + 1
    set nx_wall[nx_walls] = CreateDestructable('YTpb', x, y, 270.0, 1.0, 0)
endfunction

// A square of n cells of 64 each way from the point. The gap is in the middle of its south side.
function NX_Ring takes real x, real y, integer n, integer gap returns nothing
    local integer i = -n
    loop
        exitwhen i >= n
        if i < -gap / 2 or i >= gap / 2 then
            call NX_Wall(x + 64.0 * I2R(i) + 32.0, y - 64.0 * I2R(n) + 32.0)
        endif
        call NX_Wall(x + 64.0 * I2R(i) + 32.0, y + 64.0 * I2R(n) - 32.0)
        if i > -n and i < n - 1 then
            call NX_Wall(x - 64.0 * I2R(n) + 32.0, y + 64.0 * I2R(i) + 32.0)
            call NX_Wall(x + 64.0 * I2R(n) - 32.0, y + 64.0 * I2R(i) + 32.0)
        endif
        set i = i + 1
    endloop
endfunction

function NX_Make takes integer p, integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(p), id, x, y, 270.0)
    set nx_made = nx_made + 1
    call SetUnitUserData(u, nx_made)
    call PauseUnit(u, true)
    set u = null
endfunction

function NX_Gold takes integer n, integer gold returns nothing
    call SetResourceAmount(nx_mine[n], gold)
endfunction

function NX_All takes integer gold returns nothing
    local integer i = 1
    loop
        exitwhen i > 5
        call NX_Gold(i, gold)
        set i = i + 1
    endloop
endfunction

function NX_Ally takes boolean on returns nothing
    call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_PASSIVE, on)
    call SetPlayerAlliance(Player(2), Player(1), ALLIANCE_PASSIVE, on)
    call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_HELP_RESPONSE, on)
    call SetPlayerAlliance(Player(2), Player(1), ALLIANCE_HELP_RESPONSE, on)
endfunction

function NX_Scene takes nothing returns nothing
    call NX_All(12500)
    if nx_scene == 2 then
        call NX_Ring(1920.0, 2752.0, 8, 0)
    elseif nx_scene == 3 or nx_scene == 6 or nx_scene == 7 then
        call NX_All(100)
        call NX_Gold(1, 12500)
        call NX_Gold(2, 12500)
        if nx_scene != 6 then
            call NX_Ring(1920.0, 2752.0, 8, 0)
        endif
        if nx_scene == 3 then
            call NX_Ring(-4288.0, 6080.0, 8, 0)
        else
            call NX_Make(0, 'hfoo', -3520.0, 5500.0)
        endif
        if nx_scene == 6 then
            call NX_Make(0, 'hfoo', 1920.0, 1952.0)
        endif
    elseif nx_scene == 4 then
        call NX_Make(0, 'hfoo', 520.0, 2752.0)
    elseif nx_scene == 5 then
        call NX_Make(0, 'hfoo', 320.0, 2752.0)
    elseif nx_scene == 8 then
        call NX_Make(PLAYER_NEUTRAL_AGGRESSIVE, 'ngno', 1920.0, 1952.0)
    elseif nx_scene == 9 then
        call NX_Gold(1, 600)
    elseif nx_scene == 10 then
        call NX_Gold(1, 601)
    elseif nx_scene == 11 then
        call NX_Make(2, 'htow', 768.0, 2752.0)
    elseif nx_scene == 12 then
        call NX_Make(2, 'htow', 640.0, 2752.0)
    elseif nx_scene == 13 then
        call NX_All(100)
        call NX_Gold(1, 12500)
        call NX_Make(0, 'htow', 1344.0, 2240.0)
    elseif nx_scene == 14 then
        call NX_Gold(1, 100)
        call SetResourceAmount(CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', 640.0, 2752.0, 270.0), 12500)
    elseif nx_scene >= 15 and nx_scene <= 17 then
        call NX_Make(PLAYER_NEUTRAL_AGGRESSIVE, 'ngno', 1920.0, 2048.0)
        if nx_scene == 17 then
            call NX_Ring(1920.0, 2048.0, 4, 2)
        else
            call NX_Ring(1920.0, 2048.0, 4, 0)
        endif
        if nx_scene != 16 then
            call NX_Make(PLAYER_NEUTRAL_AGGRESSIVE, 'ngno', 800.0, 2752.0)
        endif
    elseif nx_scene == 18 then
        call NX_Gold(1, 100)
    elseif nx_scene == 19 then
        call NX_All(100)
    elseif nx_scene == 20 then
        call CreateUnit(Player(1), 'ugol', 1920.0, 2752.0, 270.0)
    elseif nx_scene == 21 then
        call CreateUnit(Player(1), 'htow', -64.0, 2752.0, 270.0)
    elseif nx_scene == 22 then
        call CreateUnit(Player(1), 'htow', 768.0, 2752.0, 270.0)
    endif
endfunction

function NX_IsMine takes unit u returns boolean
    local integer i = 1
    loop
        exitwhen i > 5
        if u == nx_mine[i] then
            return true
        endif
        set i = i + 1
    endloop
    return u == nx_home
endfunction

function NX_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if u != nx_hall and not NX_IsMine(u) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    loop
        exitwhen nx_walls == 0
        call RemoveDestructable(nx_wall[nx_walls])
        set nx_walls = nx_walls - 1
    endloop
    set nx_made = 0
endfunction

function NX_Ask takes nothing returns nothing
    set nx_time = I2S(nx_step - 1)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    call CommandAI(Player(1), 1, 0)
endfunction

function NX_Answer takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD)
    local integer kind = n / 100000
    local string s
    if n == 0 then
        return
    endif
    set n = n - kind * 100000
    if kind == 2 then
        set nx_next = n - 1
    elseif kind == 3 then
        set nx_x = n - 20000
    elseif kind == 4 then
        set nx_y = n - 20000
    elseif kind == 5 then
        set s = "no foe"
        if n == 99 then
            set s = "a foe without a number"
        elseif n > 0 then
            set s = "foe " + I2S(n)
        endif
        call Preload("PROBE scene " + I2S(nx_scene) + " " + nx_time + " s: site " + I2S(nx_next) + " at (" + I2S(nx_x) + "," + I2S(nx_y) + "), " + s)
    endif
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
endfunction

function NX_Fill takes nothing returns nothing
    call NX_Gold(1, 12500)
endfunction

// Seconds since the scene began.
function NX_Step takes nothing returns nothing
    local integer t = nx_step
    local boolean slow = nx_scene == 18 or nx_scene == 19
    set nx_step = nx_step + 1
    if t == 0 then
        set nx_scene = nx_scene + 1
        if nx_scene > 22 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-next-expansion.txt")
            return
        endif
        call NX_Scene()
        if nx_scene == 18 or nx_scene == 19 then
            call TimerStart(CreateTimer(), 2.5, false, function NX_Fill)
        endif
    elseif t == 1 or (slow and t < 15) then
        call NX_Ask()
    elseif (slow and t == 16) or (not slow and t == 3) then
        call NX_Clear()
    elseif (slow and t == 27) or (not slow and t == 12) then
        set nx_step = 0
    endif
endfunction

function NX_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.0, true, function NX_Step)
    call TimerStart(CreateTimer(), 0.05, true, function NX_Answer)
endfunction

function NX_Mines takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngol' then
            if IsUnitInRangeXY(u, 1920.0, 2752.0, 300.0) then
                set nx_mine[1] = u
            elseif IsUnitInRangeXY(u, -4288.0, 6080.0, 300.0) then
                set nx_mine[2] = u
            elseif IsUnitInRangeXY(u, 4480.0, -6656.0, 300.0) then
                set nx_mine[3] = u
            elseif IsUnitInRangeXY(u, -1856.0, -2944.0, 300.0) then
                set nx_mine[4] = u
            elseif IsUnitInRangeXY(u, -4160.0, -6080.0, 300.0) then
                set nx_mine[5] = u
            else
                set nx_home = u
            endif
        endif
    endloop
    call DestroyGroup(g)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call NX_Mines()
    call NX_Clear()
    call NX_Ally(true)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    set nx_hall = CreateUnit(Player(1), 'htow', 3776.0, 4928.0, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-next-expansion.ai")
    call TimerStart(CreateTimer(), 3.0, false, function NX_First)
endfunction
