// How much room the way of a computer's question needs, and which end of it may stand on ground nobody walks on (#2139).
// GetCreepCamp looks for a way from the attack captain to a camp, GetEnemyBase from a hall to an enemy. The computer is
// Player(1) with a Town Hall at (3776,4928) and its captain at (3488,4320). In every scene a Gnoll and a Footman of
// Player(0) stand at A (3344,1552) and another pair at B (3344,-496), 5200 on foot. All are paused. Round the pair at A
// runs a ring of path blockers, 64 units each and 576 from side to side. A row names the scene and who came back.
//   1  no ring
//   2  a ring without a gap
//   3  a ring with a gap of 64 to the north
//   4  a ring with a gap of 128
//   5  no ring, and a blocker on the very spot of each of the two at A
//   6  a ring without a gap, and a blocker on the captain's spot
// Run with: python3 tools/oww.py parity ai-ways --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-ways.ai=tools/parity/probes/ai-ways.ai
// globals
//     integer aw_scene = 0
//     integer aw_step = 0
//     integer aw_walls = 0
//     string aw_asked = ""
//     destructable array aw_wall
// endglobals

function AW_Wall takes real x, real y returns nothing
    set aw_walls = aw_walls + 1
    set aw_wall[aw_walls] = CreateDestructable('YTpb', x, y, 270.0, 1.0, 0)
endfunction

// The ring's cells are those four away from the one A is in, whose middle is (3360,1568).
function AW_Ring takes integer gap returns nothing
    local integer i = -4
    loop
        exitwhen i > 4
        call AW_Wall(3360.0 + 64.0 * I2R(i), 1568.0 - 256.0)
        if i < 0 or i >= gap then
            call AW_Wall(3360.0 + 64.0 * I2R(i), 1568.0 + 256.0)
        endif
        if i > -4 and i < 4 then
            call AW_Wall(3360.0 - 256.0, 1568.0 + 64.0 * I2R(i))
            call AW_Wall(3360.0 + 256.0, 1568.0 + 64.0 * I2R(i))
        endif
        set i = i + 1
    endloop
endfunction

function AW_Unit takes integer owner, integer id, real x, real y, integer n returns nothing
    local unit u = CreateUnit(Player(owner), id, x, y, 270.0)
    call SetUnitUserData(u, n)
    call PauseUnit(u, true)
    set u = null
endfunction

function AW_Scene takes nothing returns nothing
    call AW_Unit(PLAYER_NEUTRAL_AGGRESSIVE, 'ngno', 3360.0, 1568.0, 1)
    call AW_Unit(PLAYER_NEUTRAL_AGGRESSIVE, 'ngno', 3344.0, -496.0, 2)
    call AW_Unit(0, 'hfoo', 3360.0, 1696.0, 1)
    call AW_Unit(0, 'hfoo', 3472.0, -496.0, 2)
    if aw_scene == 2 or aw_scene == 6 then
        call AW_Ring(0)
    elseif aw_scene == 3 then
        call AW_Ring(1)
    elseif aw_scene == 4 then
        call AW_Ring(2)
    elseif aw_scene == 5 then
        call AW_Wall(3360.0, 1568.0)
        call AW_Wall(3360.0, 1696.0)
    endif
    if aw_scene == 6 then
        call AW_Wall(3488.0, 4320.0)
    endif
endfunction

function AW_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) != 'htow' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    loop
        exitwhen aw_walls == 0
        call RemoveDestructable(aw_wall[aw_walls])
        set aw_walls = aw_walls - 1
    endloop
endfunction

function AW_Ask takes string what, integer command returns nothing
    set aw_asked = what
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    call CommandAI(Player(1), command, 0)
endfunction

function AW_Answer takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = "none"
    if GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD) == 0 or aw_asked == "" then
        return
    endif
    if n == 1 then
        set s = "at A"
    elseif n == 2 then
        set s = "at B"
    elseif n != 0 then
        set s = "another unit"
    endif
    call Preload("PROBE scene " + I2S(aw_scene) + " " + aw_asked + ": " + s)
    set aw_asked = ""
endfunction

// Half seconds since the scene began. The base takes a tenth of a second for each enemy.
function AW_Step takes nothing returns nothing
    local integer t = aw_step
    set aw_step = aw_step + 1
    if t == 0 then
        set aw_scene = aw_scene + 1
        if aw_scene > 6 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-ways.txt")
            return
        endif
        call AW_Scene()
    elseif t == 3 then
        call AW_Ask("camp", 1)
    elseif t == 5 then
        call AW_Ask("base", 2)
    elseif t == 9 then
        call AW_Clear()
        set aw_step = 0
    endif
endfunction

function AW_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.5, true, function AW_Step)
    call TimerStart(CreateTimer(), 0.05, true, function AW_Answer)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call AW_Clear()
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    call CreateUnit(Player(1), 'htow', 3776.0, 4928.0, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-ways.ai")
    call TimerStart(CreateTimer(), 3.0, false, function AW_First)
endfunction
