// What a computer's script gets from GetEnemyBase, GetEnemyExpansion, GetMegaTarget and IsTowered (#2139). The computer is
// Player(1), its Town Hall at (3776,4928); the units of a scene are numbered in the order they are made. Every Gold Mine
// holds 12500 unless the scene says otherwise.
//   GetEnemyBase and, of the unit it returns, IsTowered, asked 1 s into the scene:
//   1         a Farm far off, a Barracks nearer, a Footman nearest
//   2         a Footman near across the cliffs (3066 straight, 6600 on foot), one far off (5441, 5200 on foot)
//   3, 4      a Footman behind trees 1900 away whom nobody can walk to, with a Farm far off and alone
//   5 to 11   a Farm far off, and nearer a Shade, a hidden Footman, a Gryphon Rider, a creep and a shop, an invulnerable
//             Footman, a paused one, a Healing Ward
//   12        a Footman near the computer's second Town Hall in the north-west, a Barracks not as near to its first
//   13        the computer has a Barracks and no hall;  14  the enemy is its ally
//   15 to 20  a Farm with 1 Guard Tower 600 behind it; 2, 600 and 1100; 2, 600 and 1300; 2 Scout Towers; 2 Footmen; 1 Guard
//             Tower and 1 of the enemy's ally
//   GetEnemyExpansion, asked 1 s in. The Gold Mines of 21 to 29 can be hit, unlike the game's own:
//   21, 22    a Town Hall at the main mine; one more at the natural mine
//   23, 24    the same with 5000 gold left in the main mine; in the natural one
//   25        a Town Hall at the main mine, a Farm at the natural one;  26  a Guard Tower and a Farm there
//   27        three Town Halls, the corner mine with 10000 gold and the natural one with 8000
//   28        another enemy with two Town Halls nearer to the computer;  29  the natural Town Hall 1100 from the mine
//   30        as 22 with the mines as the game makes them, invulnerable
//   31        two Haunted Gold Mines and nothing else;  32  two Entangled Gold Mines, each with a Tree of Life
//   GetMegaTarget, asked 11 s in; the computer has 10 Footmen where nothing else is said:
//   33 to 36  a Town Hall and 3 Footmen; 5 Footmen; 3 Footmen and 2 Guard Towers; no hall, 3 Farms
//   37 to 40  the computer has 9 Footmen, 20 Peasants, 4 Paladins, 4 Paladins of level 2; the enemy a Town Hall alone
//   41        12 Footmen; an enemy with a Town Hall and 8, another with a Town Hall and 2
//   42        an ally has 10 Footmen too; an enemy with a Town Hall and 15, another with a Town Hall and 2
//   43        as 42, and the computer has 9
//   44        as 33 with SetWatchMegaTargets(false)
// The Town Hall stands when the script starts, so its attack captain's home is where a melee computer's is.
// Run with: python3 tools/oww.py parity ai-enemy-targets --timeout 700 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-enemy-targets.ai=tools/parity/probes/ai-enemy-targets.ai
// globals
//     integer ce_scene = 0
//     integer ce_step = 0
//     integer ce_made = 0
//     boolean ce_ask = false
//     unit array ce_unit
//     unit ce_main = null
//     unit ce_natural = null
//     unit ce_corner = null
// endglobals

function CE_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngol' then
            call SetResourceAmount(u, 12500)
            call SetUnitInvulnerable(u, true)
        else
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function CE_Row takes string s returns nothing
    call Preload("PROBE scene " + I2S(ce_scene) + " " + s)
endfunction

function CE_Number takes unit u returns unit
    set ce_made = ce_made + 1
    set ce_unit[ce_made] = u
    call SetUnitUserData(u, ce_made)
    return u
endfunction

function CE_MakeFor takes integer p, integer id, real x, real y returns unit
    return CE_Number(CreateUnit(Player(p), id, x, y, 270.0))
endfunction

function CE_Make takes integer id, real x, real y returns unit
    return CE_MakeFor(0, id, x, y)
endfunction

function CE_Line takes integer p, integer id, integer n, real x, real y returns nothing
    loop
        exitwhen n <= 0
        call CE_MakeFor(p, id, x + 100.0 * I2R(n), y)
        set n = n - 1
    endloop
endfunction

function CE_Ally takes integer a, integer b, boolean on returns nothing
    call SetPlayerAlliance(Player(a), Player(b), ALLIANCE_PASSIVE, on)
    call SetPlayerAlliance(Player(b), Player(a), ALLIANCE_PASSIVE, on)
    call SetPlayerAlliance(Player(a), Player(b), ALLIANCE_HELP_RESPONSE, on)
    call SetPlayerAlliance(Player(b), Player(a), ALLIANCE_HELP_RESPONSE, on)
endfunction

// Units of the computer itself carry no number.
function CE_Own takes integer id, integer n, real x, real y returns nothing
    local unit u
    loop
        exitwhen n <= 0
        set u = CreateUnit(Player(1), id, x - 100.0 * I2R(n), y, 270.0)
        if ce_scene == 40 then
            call SetHeroLevel(u, 2, false)
        endif
        set n = n - 1
    endloop
endfunction

function CE_Base takes nothing returns nothing
    if ce_scene == 1 then
        call CE_Make('hhou', -3520.0, -5632.0)
        call CE_Make('hbar', -3520.0, 0.0)
        call CE_Make('hfoo', 3344.0, 1552.0)
    elseif ce_scene == 2 then
        call CE_Make('hfoo', 1808.0, 2576.0)
        call CE_Make('hfoo', 3344.0, -496.0)
    elseif ce_scene == 3 then
        call CE_Make('hfoo', 5136.0, 3600.0)
        call CE_Make('hhou', -3520.0, -5632.0)
    elseif ce_scene == 4 then
        call CE_Make('hfoo', 5136.0, 3600.0)
    elseif ce_scene == 12 then
        call CreateUnit(Player(1), 'htow', -3648.0, 6080.0, 270.0)
        call CE_Make('hbar', 3344.0, 0.0)
        call CE_Make('hfoo', -3520.0, 4500.0)
    elseif ce_scene < 15 then
        call CE_Make('hhou', -3520.0, -5632.0)
        if ce_scene == 5 then
            call CE_Make('ushd', 3344.0, 1552.0)
        elseif ce_scene == 6 then
            call ShowUnit(CE_Make('hfoo', 3344.0, 1552.0), false)
        elseif ce_scene == 7 then
            call CE_Make('hgry', 3344.0, 1552.0)
        elseif ce_scene == 8 then
            call CE_MakeFor(PLAYER_NEUTRAL_AGGRESSIVE, 'nogr', 3344.0, 1552.0)
            call CE_MakeFor(PLAYER_NEUTRAL_PASSIVE, 'ngme', 2500.0, 1000.0)
        elseif ce_scene == 9 then
            call SetUnitInvulnerable(CE_Make('hfoo', 3344.0, 1552.0), true)
        elseif ce_scene == 10 then
            call PauseUnit(CE_Make('hfoo', 3344.0, 1552.0), true)
        elseif ce_scene == 11 then
            call CE_Make('ohwd', 3344.0, 1552.0)
        elseif ce_scene == 14 then
            call CE_Ally(0, 1, true)
        endif
    else
        call CE_Make('hhou', -3520.0, -4800.0)
        if ce_scene == 15 then
            call CE_Make('hgtw', -3520.0, -5400.0)
        elseif ce_scene == 16 then
            call CE_Make('hgtw', -3520.0, -5400.0)
            call CE_Make('hgtw', -3520.0, -5900.0)
        elseif ce_scene == 17 then
            call CE_Make('hgtw', -3520.0, -5400.0)
            call CE_Make('hgtw', -3520.0, -6100.0)
        elseif ce_scene == 18 then
            call CE_Make('hwtw', -3520.0, -5400.0)
            call CE_Make('hwtw', -3520.0, -5900.0)
        elseif ce_scene == 19 then
            call CE_Make('hfoo', -3520.0, -5400.0)
            call CE_Make('hfoo', -3520.0, -5900.0)
        elseif ce_scene == 20 then
            call CE_Ally(0, 2, true)
            call CE_Make('hgtw', -3520.0, -5400.0)
            call CE_MakeFor(2, 'hgtw', -3520.0, -5900.0)
        endif
    endif
endfunction

function CE_Expansion takes nothing returns nothing
    call SetUnitInvulnerable(ce_main, ce_scene == 30)
    call SetUnitInvulnerable(ce_natural, ce_scene == 30)
    call SetUnitInvulnerable(ce_corner, ce_scene == 30)
    call CE_Make('htow', -3520.0, -5632.0)
    if ce_scene == 25 then
        call CE_Make('hhou', -1216.0, -2944.0)
    elseif ce_scene == 26 then
        call CE_Make('hgtw', -1216.0, -2944.0)
        call CE_Make('hhou', -1216.0, -3300.0)
    elseif ce_scene == 29 then
        call CE_Make('htow', -768.0, -2944.0)
    elseif ce_scene != 21 then
        call CE_Make('htow', -1216.0, -2944.0)
    endif
    if ce_scene == 23 then
        call SetResourceAmount(ce_main, 5000)
    elseif ce_scene == 24 then
        call SetResourceAmount(ce_natural, 5000)
    elseif ce_scene == 27 then
        call CE_Make('htow', -3648.0, 6080.0)
        call SetResourceAmount(ce_natural, 8000)
        call SetResourceAmount(ce_corner, 10000)
    elseif ce_scene == 28 then
        call CE_MakeFor(2, 'htow', 1280.0, 2752.0)
        call CE_MakeFor(2, 'htow', 3840.0, -6400.0)
    endif
endfunction

function CE_Haunted takes nothing returns nothing
    call RemoveUnit(ce_main)
    call RemoveUnit(ce_natural)
    call SetResourceAmount(CE_Number(CreateBlightedGoldmine(Player(0), -4160.0, -6080.0, 270.0)), 12500)
    call SetResourceAmount(CE_Number(CreateBlightedGoldmine(Player(0), -1856.0, -2944.0, 270.0)), 12500)
endfunction

function CE_Entangled takes nothing returns nothing
    call CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', -4160.0, -6080.0, 270.0)
    call CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', -1856.0, -2944.0, 270.0)
    call CE_Make('egol', -4160.0, -6080.0)
    call CE_Make('egol', -1856.0, -2944.0)
    call CE_Make('etol', -3520.0, -5632.0)
    call CE_Make('etol', -1216.0, -2944.0)
endfunction

function CE_Mega takes nothing returns nothing
    if ce_scene == 36 then
        call CE_Line(0, 'hhou', 3, -3520.0, -5632.0)
    else
        call CE_Make('htow', -3520.0, -5632.0)
    endif
    if ce_scene == 33 or ce_scene == 35 or ce_scene == 44 then
        call CE_Line(0, 'hfoo', 3, -3000.0, -5000.0)
    elseif ce_scene == 34 then
        call CE_Line(0, 'hfoo', 5, -3000.0, -5000.0)
    elseif ce_scene == 41 then
        call CE_Line(0, 'hfoo', 8, -3000.0, -5000.0)
    elseif ce_scene == 42 or ce_scene == 43 then
        call CE_Line(0, 'hfoo', 15, -3000.0, -5000.0)
    endif
    if ce_scene == 35 then
        call CE_Make('hgtw', -3000.0, -5400.0)
        call CE_Make('hgtw', -2800.0, -5400.0)
    elseif ce_scene >= 41 and ce_scene <= 43 then
        call CE_MakeFor(2, 'htow', -3648.0, 6080.0)
        call CE_Line(2, 'hfoo', 2, -3648.0, 5500.0)
    endif
    if ce_scene == 37 or ce_scene == 43 then
        call CE_Own('hfoo', 9, 3500.0, 4000.0)
    elseif ce_scene == 38 then
        call CE_Own('hpea', 20, 3500.0, 4000.0)
    elseif ce_scene == 39 or ce_scene == 40 then
        call CE_Own('Hpal', 4, 3500.0, 4000.0)
    elseif ce_scene == 41 then
        call CE_Own('hfoo', 12, 3500.0, 4000.0)
    else
        call CE_Own('hfoo', 10, 3500.0, 4000.0)
    endif
    if ce_scene == 42 or ce_scene == 43 then
        call CE_Ally(3, 1, true)
        call CE_Line(3, 'hfoo', 10, 1500.0, 3500.0)
    elseif ce_scene == 44 then
        call CommandAI(Player(1), 2, 0)
    endif
endfunction

function CE_Scene takes nothing returns nothing
    set ce_made = 0
    call CE_Ally(0, 1, false)
    call CE_Ally(0, 2, false)
    call CE_Ally(3, 1, false)
    if ce_scene == 13 then
        call CreateUnit(Player(1), 'hbar', 3776.0, 4928.0, 270.0)
    else
        call CreateUnit(Player(1), 'htow', 3776.0, 4928.0, 270.0)
    endif
    if ce_scene <= 20 then
        call CE_Base()
    elseif ce_scene <= 30 then
        call CE_Expansion()
    elseif ce_scene == 31 then
        call CE_Haunted()
    elseif ce_scene == 32 then
        call CE_Entangled()
    else
        call CE_Mega()
    endif
endfunction

function CE_Name takes integer n returns string
    if n == 0 then
        return "none"
    elseif n == 99 then
        return "a unit without a number"
    endif
    return I2S(n) + " " + GetUnitName(ce_unit[n]) + " of " + I2S(GetPlayerId(GetOwningPlayer(ce_unit[n])))
endfunction

function CE_Answer takes nothing returns nothing
    local integer n
    local string s
    if GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD) == 0 or not ce_ask then
        return
    endif
    set ce_ask = false
    set n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    if ce_scene <= 20 then
        set s = "base " + CE_Name(n / 10000)
        if GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD) == 2 then
            set s = s + ", towered"
        endif
    elseif ce_scene <= 32 then
        set s = "expansion " + CE_Name(n / 100 - n / 10000 * 100)
    else
        set s = "mega target " + CE_Name(n - n / 100 * 100)
    endif
    call CE_Row(s)
endfunction

// Seconds since the scene began. A base is known a tenth of a second for each enemy unit after the question. The gold is 0
// at the question, whatever the computer's Peasants brought until then: the answer sets it.
function CE_Step takes nothing returns nothing
    local integer t = ce_step
    local integer ask = 1
    if ce_scene > 32 then
        set ask = 11
    endif
    set ce_step = ce_step + 1
    if t == 0 then
        set ce_scene = ce_scene + 1
        if ce_scene > 44 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-enemy-targets.txt")
            return
        endif
        call CE_Scene()
    elseif t == ask then
        call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
        set ce_ask = true
        call CommandAI(Player(1), 1, 0)
    elseif t == ask + 4 then
        call CE_Clear()
        set ce_step = 0
    endif
endfunction

function CE_First takes nothing returns nothing
    call CE_Clear()
    call TimerStart(CreateTimer(), 1.0, true, function CE_Step)
    call TimerStart(CreateTimer(), 0.05, true, function CE_Answer)
endfunction

function CE_Mines takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngol' then
            if IsUnitInRangeXY(u, -4160.0, -6080.0, 300.0) then
                set ce_main = u
            elseif IsUnitInRangeXY(u, -1856.0, -2944.0, 300.0) then
                set ce_natural = u
            elseif IsUnitInRangeXY(u, -4288.0, 6080.0, 300.0) then
                set ce_corner = u
            endif
        endif
    endloop
    call DestroyGroup(g)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call CE_Clear()
    call CE_Mines()
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    call CreateUnit(Player(1), 'htow', 3776.0, 4928.0, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-enemy-targets.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CE_First)
endfunction
