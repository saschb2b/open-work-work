// The creep camps of a melee map as GetCreepCamp gives them to a computer's script (#2139). The computer is Player(1) with a
// Town Hall at its start and nobody else. The map's creeps stand where the map puts them, without those within 1500 of that
// start, whom a melee game takes away as well. They have numbers by how far they are from it as the crow flies. Each round
// asks six questions: for a camp of level 0 to 9 without flyers (minor), for one of 10 to 99 (major) and for any with
// flyers, with the attack captain where it stands by itself (home) and then on the farthest start location (away). Then the
// three nearest creeps go, whatever the answers were, so that one odd answer changes no other. A row has the round, the
// captain's place, the question, and who came back.
// Run with: python3 tools/oww.py parity ai-creep-camps-map --timeout 400 --stock "Maps/FrozenThrone/(4)TwistedMeadows.w3x" --import Scripts/ai-creep-camps.ai=tools/parity/probes/ai-creep-camps.ai
// globals
//     integer cn_round = 0
//     integer cn_part = 0
//     integer cn_count = 0
//     integer cn_made = 0
//     integer cn_gone = 0
//     integer cn_away = 0
//     boolean cn_ask = false
//     real cn_x = 0.0
//     real cn_y = 0.0
//     real array cn_far
//     unit array cn_unit
//     unit array cn_creep
// endglobals

// The square of the way from the computer's start.
function CN_Far takes real x, real y returns real
    return (x - cn_x) * (x - cn_x) + (y - cn_y) * (y - cn_y)
endfunction

function CN_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) and CN_Far(GetUnitX(u), GetUnitY(u)) > 1500.0 * 1500.0 then
            set cn_count = cn_count + 1
            set cn_unit[cn_count] = u
            set cn_far[cn_count] = CN_Far(GetUnitX(u), GetUnitY(u))
        elseif GetOwningPlayer(u) != Player(PLAYER_NEUTRAL_PASSIVE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

// The nearest creep without a number gets the next one.
function CN_Number takes nothing returns nothing
    local integer i = 1
    local integer best = 0
    loop
        exitwhen i > cn_count
        if cn_far[i] >= 0.0 and (best == 0 or cn_far[i] < cn_far[best]) then
            set best = i
        endif
        set i = i + 1
    endloop
    if best == 0 then
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set cn_made = cn_made + 1
    set cn_creep[cn_made] = cn_unit[best]
    set cn_far[best] = -1.0
    call SetUnitUserData(cn_unit[best], cn_made)
endfunction

function CN_Farthest takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == GetPlayers()
        if CN_Far(GetStartLocationX(i), GetStartLocationY(i)) > CN_Far(GetStartLocationX(cn_away), GetStartLocationY(cn_away)) then
            set cn_away = i
        endif
        set i = i + 1
    endloop
endfunction

function CN_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ai-creep-camps-map.txt")
endfunction

// The question as the AI script reads it: 1000 times the smallest level, 10 times the largest and 1 for flyers.
function CN_Ask takes nothing returns nothing
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    set cn_ask = true
    if cn_part == 0 or cn_part == 3 then
        call CommandAI(Player(1), 1, 90)
    elseif cn_part == 1 or cn_part == 4 then
        call CommandAI(Player(1), 1, 10990)
    else
        call CommandAI(Player(1), 1, 991)
    endif
endfunction

function CN_Row takes nothing returns nothing
    local integer n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    local string s = I2S(cn_round) + " home "
    if cn_part > 2 then
        set s = I2S(cn_round) + " away "
    endif
    if cn_part == 0 or cn_part == 3 then
        set s = s + "minor "
    elseif cn_part == 1 or cn_part == 4 then
        set s = s + "major "
    else
        set s = s + "any "
    endif
    if n == 0 then
        call Preload("PROBE " + s + "none")
    else
        call Preload("PROBE " + s + I2S(n) + " " + GetUnitName(cn_creep[n]))
    endif
endfunction

function CN_Next takes nothing returns nothing
    local integer i = 0
    set cn_part = cn_part + 1
    if cn_part == 3 then
        call CommandAI(Player(1), 4, cn_away)
    elseif cn_part == 6 then
        loop
            exitwhen i == 3 or cn_gone == cn_made
            set i = i + 1
            set cn_gone = cn_gone + 1
            call RemoveUnit(cn_creep[cn_gone])
        endloop
        call CommandAI(Player(1), 4, -1)
        set cn_round = cn_round + 1
        set cn_part = 0
    endif
endfunction

function CN_Look takes nothing returns nothing
    if GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD) == 0 or not cn_ask then
        return
    endif
    set cn_ask = false
    call CN_Row()
    if cn_part == 5 and cn_gone == cn_made then
        call PauseTimer(GetExpiredTimer())
        call CN_End()
        return
    endif
    call CN_Next()
    call TimerStart(CreateTimer(), 0.1, false, function CN_Ask)
endfunction

function CN_First takes nothing returns nothing
    call CN_Farthest()
    call CN_Ask()
    call TimerStart(CreateTimer(), 0.05, true, function CN_Look)
endfunction

function CN_Captains takes nothing returns nothing
    call CommandAI(Player(1), 2, 0)
    call TimerStart(CreateTimer(), 2.0, false, function CN_First)
endfunction

function CN_Computer takes nothing returns nothing
    call CreateUnit(Player(1), 'htow', cn_x, cn_y, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-creep-camps.ai")
    call TimerStart(CreateTimer(), 4.0, false, function CN_Captains)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    set cn_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set cn_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    call CN_Clear()
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    call TimerStart(CreateTimer(), 0.02, true, function CN_Number)
    call TimerStart(CreateTimer(), 1.0, false, function CN_Computer)
endfunction
