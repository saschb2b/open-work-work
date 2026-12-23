// Whether an ally's hall takes a Gold Mine from a computer (#3392). The computer is Player(1), with a Town Hall at
// (3776,4928), and its ally Player(2). Of the map's five other mines the nearest is A (1920,2752), the next one
// B (-4288,6080). Each holds 12500. A row has the number of the site the computer would expand to, its place, the foe
// there, and the ally's building.
//   1, 2  the ally's Town Hall 1152 from A, paused; not paused
//   3     640 from A
//   4     the ally's Haunted Gold Mine at A
//   5     the ally's Barracks 640 from A
//   6     as 3, and only the computer is passive to the ally
//   7     as 3, and only the ally is passive to the computer
//   8, 9  a computer plays for the ally: its Town Hall 1984 from A; 1152 from it
//   10    as 9, and the ally does not answer the computer's calls for help
// Run with: python3 tools/oww.py parity ai-expansion-ally --timeout 700 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-next-expansion.ai=tools/parity/probes/ai-next-expansion.ai
// globals
//     integer xa_scene = 0
//     integer xa_step = 0
//     integer xa_next = 0
//     integer xa_x = 0
//     integer xa_y = 0
//     unit xa_hall = null
//     unit xa_ally = null
// endglobals

function XA_Make takes integer id, real x, real y returns nothing
    set xa_ally = CreateUnit(Player(2), id, x, y, 270.0)
    call SetUnitUserData(xa_ally, 1)
endfunction

function XA_Scene takes nothing returns nothing
    call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_PASSIVE, xa_scene != 7)
    call SetPlayerAlliance(Player(2), Player(1), ALLIANCE_PASSIVE, xa_scene != 6)
    call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_HELP_RESPONSE, xa_scene != 7)
    call SetPlayerAlliance(Player(2), Player(1), ALLIANCE_HELP_RESPONSE, xa_scene != 6 and xa_scene != 10)
    if xa_scene == 4 then
        call XA_Make('ugol', 1920.0, 2752.0)
    elseif xa_scene == 5 then
        call XA_Make('hbar', 1280.0, 2752.0)
    elseif xa_scene == 3 or xa_scene == 6 or xa_scene == 7 then
        call XA_Make('htow', 1280.0, 2752.0)
    elseif xa_scene == 8 then
        call StartMeleeAI(Player(2), "Scripts\\ai-next-expansion.ai")
        call XA_Make('htow', -64.0, 2752.0)
    else
        call XA_Make('htow', 768.0, 2752.0)
        call PauseUnit(xa_ally, xa_scene == 1)
    endif
endfunction

function XA_Answer takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD)
    local integer kind = n / 100000
    local string s
    if n == 0 then
        return
    endif
    set n = n - kind * 100000
    if kind == 2 then
        set xa_next = n - 1
    elseif kind == 3 then
        set xa_x = n - 20000
    elseif kind == 4 then
        set xa_y = n - 20000
    elseif kind == 5 then
        set s = "no foe"
        if n > 0 then
            set s = "foe " + I2S(n)
        endif
        set s = s + ", the ally's at (" + I2S(R2I(GetUnitX(xa_ally))) + "," + I2S(R2I(GetUnitY(xa_ally))) + ")"
        call Preload("PROBE scene " + I2S(xa_scene) + ": site " + I2S(xa_next) + " at (" + I2S(xa_x) + "," + I2S(xa_y) + "), " + s)
    endif
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
endfunction

// Seconds since the scene began. The computer keeps an answer for ten.
function XA_Step takes nothing returns nothing
    local integer t = xa_step
    set xa_step = xa_step + 1
    if t == 0 then
        set xa_scene = xa_scene + 1
        if xa_scene > 10 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-expansion-ally.txt")
            return
        endif
        call XA_Scene()
    elseif t == 1 then
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
        call CommandAI(Player(1), 1, 0)
    elseif t == 3 then
        call RemoveUnit(xa_ally)
    elseif t == 12 then
        set xa_step = 0
    endif
endfunction

function XA_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.0, true, function XA_Step)
    call TimerStart(CreateTimer(), 0.05, true, function XA_Answer)
endfunction

function XA_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngol' then
            call SetResourceAmount(u, 12500)
        else
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call XA_Clear()
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    set xa_hall = CreateUnit(Player(1), 'htow', 3776.0, 4928.0, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-next-expansion.ai")
    call TimerStart(CreateTimer(), 3.0, false, function XA_First)
endfunction
