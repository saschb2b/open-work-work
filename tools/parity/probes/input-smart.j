// SCENE for input-probe.py: what a right-click resolves to. Each stage (chat line sN) builds one actor of player 0 at
// the left of the screen (selected by script) and one target at the right; the script right-clicks the target and
// waits. The rows are the actor's order changes (ORD name order x y) and, for a Barracks, its rally point (RALLY).
// Actors: P Peasant, F Footman, H Paladin, K Barracks. Targets: T tree, M gold mine, F own Footman, A allied Footman,
// E enemy Footman, B enemy Barracks, O own Barracks, D own Barracks at 40% life, U own Footman at 40% life, H own
// Town Hall, S Goblin Merchant, C sheep (neutral passive), I Claws of Attack on the ground, G bare ground, P own
// Peasant, W own Footman that is asleep (paused).
// globals
//     string array sa_actor
//     string array sa_target
//     real sa_x = 0.0
//     real sa_y = 0.0
//     unit sa_k = null
//     string sa_rally = ""
// endglobals

function SA_Actor takes string kind, real x, real y returns unit
    local unit u = null
    if kind == "P" then
        set u = IP_Make(Player(0), 'hpea', x, y, "actor")
    elseif kind == "F" then
        set u = IP_Make(Player(0), 'hfoo', x, y, "actor")
    elseif kind == "H" then
        set u = IP_Make(Player(0), 'Hpal', x, y, "actor")
    else
        set u = IP_Make(Player(0), 'hbar', x, y, "actor")
        set sa_k = u
        set sa_rally = ""
    endif
    return u
endfunction

function SA_Target takes string kind, real x, real y returns nothing
    local unit u = null
    if kind == "T" then
        call IP_Tree(x, y)
    elseif kind == "M" then
        set u = CreateUnit(Player(15), 'ngol', x, y, 270.0)
        set ip_made[ip_mades] = u
        set ip_mades = ip_mades + 1
        call IP_Tag(u, "mine")
    elseif kind == "F" or kind == "U" or kind == "W" then
        set u = IP_Make(Player(0), 'hfoo', x, y, "target")
        if kind == "U" then
            call SetWidgetLife(u, 168.0)
        endif
        if kind == "W" then
            call PauseUnit(u, true)
        endif
    elseif kind == "P" then
        set u = IP_Make(Player(0), 'hpea', x, y, "target")
    elseif kind == "A" then
        set u = IP_Make(Player(1), 'hfoo', x, y, "target")
    elseif kind == "E" then
        set u = IP_Make(Player(2), 'hfoo', x, y, "target")
        call SetUnitAcquireRange(u, 0.0)
    elseif kind == "B" then
        set u = IP_Make(Player(2), 'hbar', x, y, "target")
    elseif kind == "O" or kind == "D" then
        set u = IP_Make(Player(0), 'hbar', x, y, "target")
        if kind == "D" then
            call SetWidgetLife(u, 0.4 * GetUnitState(u, UNIT_STATE_MAX_LIFE))
        endif
    elseif kind == "H" then
        set u = IP_Make(Player(0), 'htow', x, y, "target")
    elseif kind == "S" then
        set u = CreateUnit(Player(15), 'ngme', x, y, 270.0)
        set ip_made[ip_mades] = u
        set ip_mades = ip_mades + 1
        call IP_Tag(u, "shop")
    elseif kind == "C" then
        set u = CreateUnit(Player(15), 'nshe', x, y, 270.0)
        set ip_made[ip_mades] = u
        set ip_mades = ip_mades + 1
        call IP_Tag(u, "sheep")
    elseif kind == "I" then
        call IP_Item('rat6', x, y)
    endif
endfunction

// Stage 36 keeps the follow order. Sample it again after the Footman has walked so the last click
// can be checked independently of the order-change poll and the file's done marker.
function SA_Follow takes nothing returns nothing
    local unit u = ip_watch[0]
    if ip_stage == 36 then
        call IP_Row("FOLLOW " + I2S(GetUnitCurrentOrder(u)) + " " + IP_Round(GetUnitX(u)) + " " + IP_Round(GetUnitY(u)))
    endif
    call DestroyTimer(GetExpiredTimer())
endfunction

function Scene_Stage takes nothing returns nothing
    local unit a = SA_Actor(sa_actor[ip_stage], sa_x - 384.0, sa_y)
    call SA_Target(sa_target[ip_stage], sa_x + 256.0, sa_y)
    call SetUnitInvulnerable(a, true)
    call IP_Watch(a)
    call SetCameraPosition(sa_x, sa_y)
    call SelectUnit(a, true)
    if ip_stage == 36 then
        call TimerStart(CreateTimer(), 3.2, false, function SA_Follow)
    endif
endfunction

function SA_Rally takes nothing returns nothing
    local string now = ""
    local unit r
    local location l
    if sa_k != null and GetUnitTypeId(sa_k) == 'hbar' then
        set r = GetUnitRallyUnit(sa_k)
        set l = GetUnitRallyPoint(sa_k)
        set now = IP_Round(GetLocationX(l)) + " " + IP_Round(GetLocationY(l)) + " " + IP_Name(r)
        call RemoveLocation(l)
        if GetUnitRallyDestructable(sa_k) != null then
            set now = now + " dest"
        endif
        if now != sa_rally then
            set sa_rally = now
            call IP_Row("RALLY " + now)
        endif
    endif
endfunction

function SA_Set takes integer n, string a, string t returns nothing
    set sa_actor[n] = a
    set sa_target[n] = t
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    set sa_x = GetStartLocationX(0)
    set sa_y = GetStartLocationY(0)
    call SA_Set(1, "P", "T")
    call SA_Set(2, "P", "M")
    call SA_Set(3, "P", "D")
    call SA_Set(4, "P", "H")
    call SA_Set(5, "P", "E")
    call SA_Set(6, "P", "A")
    call SA_Set(7, "P", "U")
    call SA_Set(8, "P", "B")
    call SA_Set(9, "P", "O")
    call SA_Set(10, "P", "C")
    call SA_Set(11, "F", "T")
    call SA_Set(12, "F", "M")
    call SA_Set(13, "F", "F")
    call SA_Set(14, "F", "A")
    call SA_Set(15, "F", "E")
    call SA_Set(16, "F", "B")
    call SA_Set(17, "F", "C")
    call SA_Set(18, "F", "S")
    call SA_Set(19, "F", "I")
    call SA_Set(20, "F", "O")
    call SA_Set(21, "F", "H")
    call SA_Set(22, "H", "I")
    call SA_Set(23, "H", "S")
    call SA_Set(24, "H", "A")
    call SA_Set(25, "H", "E")
    call SA_Set(26, "H", "T")
    call SA_Set(27, "K", "G")
    call SA_Set(28, "K", "T")
    call SA_Set(29, "K", "M")
    call SA_Set(30, "K", "F")
    call SA_Set(31, "K", "E")
    call SA_Set(32, "K", "I")
    call SA_Set(33, "K", "W")
    call SA_Set(34, "F", "W")
    call SA_Set(35, "F", "U")
    call SA_Set(36, "F", "P")
    call TimerStart(CreateTimer(), 0.1, true, function SA_Rally)
    call SetCameraPosition(sa_x, sa_y)
    call IP_Begin(200.0)
endfunction
