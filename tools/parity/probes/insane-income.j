// What a computer's level adds to its income (#2139). Lost Temple without creeps, Player 1 the user's and Players 2 to 4
// computers without a script, each at a level of its own. Every player gets the same units at its start location and its
// nearest Gold Mine, in one window after the other:
//   peasants  1 s: a Town Hall, a Peasant on the mine and one on the nearest tree
//   low       30 s: eight Mountain Giants more, 58 food (Low Upkeep); high 55 s: four more, 86 food (High Upkeep)
//   undead    80 s: an Acolyte in the Haunted Gold Mine, a Ghoul on the tree, a Necropolis
//   elves     110 s: a Wisp in the Entangled Gold Mine, one on the tree
//   bounty    140 s: five Gnolls killed; coins 147 s: Gold Coins, then a Bundle of Lumber picked up
//   transmute 152 s: a Gnoll (105 gold); pillage 158 s: a Grunt with Pillage on a creep's Farm
//   sale      185 s: Boots of Speed to a Goblin Merchant; cancel 190 s: a Footman ordered and cancelled
//   given     197 s: 100 gold by SetPlayerState, 100 by AdjustPlayerStateBJ; last 200 s: a Peasant on a mine with 5 left
// Rows: each player's level, then "<t> <window> <player> <gold owned> <gathered> <mined> <after upkeep> <lost to upkeep>
// <lumber owned> <gathered> <total> <lost to upkeep> mine <left>", the changes since the last tenth of a second.
// The level comes from a lobby alone, so the map starts from the menu, each computer at a level of its own:
//   python3 tools/oww.py retail MAP --menu --result insane-income.txt --do-file tools/parity/probes/insane-income.txt
// globals
//     timer ii_clock = null
//     string ii_win = "none"
//     integer ii_tick = 0
//     unit array ii_mine
//     unit array ii_unit
//     real array ii_mx
//     real array ii_my
//     real array ii_x
//     real array ii_y
//     integer array ii_last
//     destructable ii_tree = null
//     real ii_near = 0.0
//     real ii_fx = 0.0
//     real ii_fy = 0.0
// endglobals

function II_Row takes string s returns nothing
    call Preload("PROBE scene 1 " + R2SW(TimerGetElapsed(ii_clock), 1, 1) + " " + s)
endfunction

function II_Level takes player p returns string
    if GetPlayerController(p) != MAP_CONTROL_COMPUTER then
        return "a user"
    elseif GetAIDifficulty(p) == AI_DIFFICULTY_NEWBIE then
        return "a computer (Easy)"
    elseif GetAIDifficulty(p) == AI_DIFFICULTY_NORMAL then
        return "a computer (Normal)"
    elseif GetAIDifficulty(p) == AI_DIFFICULTY_INSANE then
        return "a computer (Insane)"
    endif
    return "a computer of no level"
endfunction

function II_Playing takes integer i returns boolean
    return GetPlayerSlotState(Player(i)) == PLAYER_SLOT_STATE_PLAYING
endfunction

function II_Count takes player p, integer c returns integer
    if c == 0 then
        return GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)
    elseif c == 1 then
        return GetPlayerState(p, PLAYER_STATE_GOLD_GATHERED)
    elseif c == 2 then
        return GetPlayerScore(p, PLAYER_SCORE_GOLD_MINED_TOTAL)
    elseif c == 3 then
        return GetPlayerScore(p, PLAYER_SCORE_GOLD_MINED_UPKEEP)
    elseif c == 4 then
        return GetPlayerScore(p, PLAYER_SCORE_GOLD_LOST_UPKEEP)
    elseif c == 5 then
        return GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)
    elseif c == 6 then
        return GetPlayerState(p, PLAYER_STATE_LUMBER_GATHERED)
    elseif c == 7 then
        return GetPlayerScore(p, PLAYER_SCORE_LUMBER_TOTAL)
    endif
    return GetPlayerScore(p, PLAYER_SCORE_LUMBER_LOST_UPKEEP)
endfunction

function II_Poll takes nothing returns nothing
    local integer i = 0
    local integer c
    local integer v
    local string s
    local boolean changed
    loop
        exitwhen i > 3
        set c = 0
        set s = ""
        set changed = false
        loop
            exitwhen c > 8 or not II_Playing(i)
            set v = II_Count(Player(i), c)
            if v != ii_last[i * 10 + c] then
                set changed = true
            endif
            set s = s + " " + I2S(v - ii_last[i * 10 + c])
            set ii_last[i * 10 + c] = v
            set c = c + 1
        endloop
        if changed then
            call II_Row(ii_win + " " + I2S(i + 1) + s + " mine " + I2S(GetResourceAmount(ii_mine[i])))
        endif
        set i = i + 1
    endloop
endfunction

function II_NearerTree takes nothing returns nothing
    local destructable d = GetEnumDestructable()
    local real dx = GetDestructableX(d) - ii_fx
    local real dy = GetDestructableY(d) - ii_fy
    if GetDestructableLife(d) > 0.0 and dx * dx + dy * dy < ii_near then
        set ii_near = dx * dx + dy * dy
        set ii_tree = d
    endif
endfunction

function II_Tree takes integer i returns destructable
    set ii_fx = ii_x[i]
    set ii_fy = ii_y[i]
    set ii_near = 9000000.0
    set ii_tree = null
    call EnumDestructablesInRect(bj_mapInitialPlayableArea, null, function II_NearerTree)
    return ii_tree
endfunction

// Removes every unit of the player.
function II_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

function II_Worker takes integer i, integer id, real side, widget goal returns nothing
    local unit u = CreateUnit(Player(i), id, ii_x[i], ii_y[i] + side, 270.0)
    call IssueTargetOrder(u, "harvest", goal)
endfunction

function II_Giants takes integer i, integer count returns nothing
    loop
        exitwhen count == 0
        call PauseUnit(CreateUnit(Player(i), 'emtg', ii_x[i], ii_y[i], 270.0), true)
        set count = count - 1
    endloop
endfunction

function II_Base takes integer i returns nothing
    call CreateUnit(Player(i), 'htow', ii_x[i], ii_y[i], 270.0)
    call II_Worker(i, 'hpea', -300.0, ii_mine[i])
endfunction

function II_NewMine takes integer i, integer gold returns nothing
    call RemoveUnit(ii_mine[i])
    set ii_mine[i] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', ii_mx[i], ii_my[i], 270.0)
    call SetResourceAmount(ii_mine[i], gold)
endfunction

function II_Undead takes integer i returns nothing
    call II_Clear(Player(i))
    set ii_mine[i] = BlightGoldMineForPlayerBJ(ii_mine[i], Player(i))
    call CreateUnit(Player(i), 'unpl', ii_x[i], ii_y[i], 270.0)
    call II_Worker(i, 'uaco', -300.0, ii_mine[i])
    call II_Worker(i, 'ugho', 300.0, II_Tree(i))
endfunction

function II_Elves takes integer i returns nothing
    local real dx = ii_x[i] - ii_mx[i]
    local real dy = ii_y[i] - ii_my[i]
    local real far = SquareRoot(dx * dx + dy * dy)
    local group g = CreateGroup()
    local unit u
    call II_Clear(Player(i))
    call II_NewMine(i, 10000)
    set u = CreateUnit(Player(i), 'etol', ii_mx[i] + 600.0 * dx / far, ii_my[i] + 600.0 * dy / far, 270.0)
    call IssueTargetOrder(u, "entangleinstant", ii_mine[i])
    call GroupEnumUnitsOfPlayer(g, Player(i), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'egol' then
            set ii_mine[i] = u
        endif
    endloop
    call DestroyGroup(g)
    call II_Worker(i, 'ewsp', -300.0, ii_mine[i])
    call II_Worker(i, 'ewsp', 300.0, II_Tree(i))
endfunction

function II_Bounty takes integer i returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', ii_x[i] + 200.0, ii_y[i], 270.0)
    call UnitDamageTarget(ii_unit[i], u, 5000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
endfunction

function II_Transmute takes integer i returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ngno', ii_x[i] + 300.0, ii_y[i], 270.0)
    call II_Clear(Player(i))
    set ii_unit[i] = CreateUnit(Player(i), 'Nalc', ii_x[i], ii_y[i], 0.0)
    call PauseUnit(u, true)
    call SetHeroLevel(ii_unit[i], 6, false)
    call SelectHeroSkill(ii_unit[i], 'ANtm')
    call IssueTargetOrder(ii_unit[i], "transmute", u)
endfunction

function II_Pillage takes integer i returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hhou', ii_x[i] + 256.0, ii_y[i], 270.0)
    call II_Clear(Player(i))
    call SetPlayerTechResearched(Player(i), 'Ropg', 1)
    call IssueTargetOrder(CreateUnit(Player(i), 'ogru', ii_x[i], ii_y[i], 0.0), "attack", u)
endfunction

function II_Sale takes integer i returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', ii_x[i] - 256.0, ii_y[i], 270.0)
    call II_Clear(Player(i))
    set ii_unit[i] = CreateUnit(Player(i), 'Hpal', ii_x[i], ii_y[i], 180.0)
    call UnitDropItemTarget(ii_unit[i], UnitAddItemById(ii_unit[i], 'bspd'), u)
endfunction

function II_Train takes integer i returns nothing
    call II_Clear(Player(i))
    call CreateUnit(Player(i), 'htow', ii_x[i], ii_y[i], 270.0)
    set ii_unit[i] = CreateUnit(Player(i), 'hbar', ii_x[i] + 512.0, ii_y[i], 270.0)
    call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 500)
    call IssueImmediateOrderById(ii_unit[i], 'hfoo')
endfunction

function II_Do takes integer i returns nothing
    local player p = Player(i)
    if ii_tick == 1 then
        call II_Row("player " + I2S(i + 1) + " is " + II_Level(p))
        call II_Base(i)
        call II_Worker(i, 'hpea', 300.0, II_Tree(i))
    elseif ii_tick == 30 then
        call II_Giants(i, 8)
    elseif ii_tick == 55 then
        call II_Giants(i, 4)
    elseif ii_tick == 80 then
        call II_Undead(i)
    elseif ii_tick == 110 then
        call II_Elves(i)
    elseif ii_tick == 140 then
        call II_Clear(p)
        set ii_unit[i] = CreateUnit(p, 'hfoo', ii_x[i], ii_y[i], 0.0)
    elseif ii_tick > 140 and ii_tick < 146 then
        call II_Bounty(i)
    elseif ii_tick == 147 then
        set ii_unit[i] = CreateUnit(p, 'Hpal', ii_x[i], ii_y[i], 0.0)
        call UnitAddItemById(ii_unit[i], 'gold')
    elseif ii_tick == 149 then
        call UnitAddItemById(ii_unit[i], 'lmbr')
    elseif ii_tick == 152 then
        call II_Transmute(i)
    elseif ii_tick == 158 then
        call II_Pillage(i)
    elseif ii_tick == 185 then
        call II_Sale(i)
    elseif ii_tick == 190 then
        call II_Train(i)
    elseif ii_tick == 193 then
        call IssueImmediateOrderById(ii_unit[i], 851976)
    elseif ii_tick == 197 then
        call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD) + 100)
    elseif ii_tick == 198 then
        call AdjustPlayerStateBJ(100, p, PLAYER_STATE_RESOURCE_GOLD)
    elseif ii_tick == 200 then
        call II_Clear(p)
        call II_NewMine(i, 5)
        call II_Base(i)
    endif
endfunction

function II_Window takes nothing returns nothing
    if ii_tick == 1 then
        set ii_win = "peasants"
    elseif ii_tick == 30 then
        set ii_win = "low"
    elseif ii_tick == 55 then
        set ii_win = "high"
    elseif ii_tick == 80 then
        set ii_win = "undead"
    elseif ii_tick == 110 then
        set ii_win = "elves"
    elseif ii_tick == 140 then
        set ii_win = "bounty"
    elseif ii_tick == 147 then
        set ii_win = "coins"
    elseif ii_tick == 152 then
        set ii_win = "transmute"
    elseif ii_tick == 158 then
        set ii_win = "pillage"
    elseif ii_tick == 185 then
        set ii_win = "sale"
    elseif ii_tick == 190 then
        set ii_win = "cancel"
    elseif ii_tick == 197 then
        set ii_win = "given"
    elseif ii_tick == 200 then
        set ii_win = "last"
    endif
endfunction

function II_Step takes nothing returns nothing
    local integer i = 0
    set ii_tick = ii_tick + 1
    call II_Window()
    loop
        exitwhen i > 3
        if II_Playing(i) then
            call II_Do(i)
        endif
        set i = i + 1
    endloop
    if ii_tick == 220 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("insane-income.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local location l
    set ii_clock = CreateTimer()
    call TimerStart(ii_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call II_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerState(Player(PLAYER_NEUTRAL_AGGRESSIVE), PLAYER_STATE_GIVES_BOUNTY, 1)
    loop
        exitwhen i > 3
        set l = GetPlayerStartLocationLoc(Player(i))
        set ii_x[i] = GetLocationX(l)
        set ii_y[i] = GetLocationY(l)
        set ii_mine[i] = MeleeFindNearestMine(l, 2000.0)
        set ii_mx[i] = GetUnitX(ii_mine[i])
        set ii_my[i] = GetUnitY(ii_mine[i])
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_GOLD, 0)
        call SetPlayerState(Player(i), PLAYER_STATE_RESOURCE_LUMBER, 0)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.1, true, function II_Poll)
    call TimerStart(CreateTimer(), 1.0, true, function II_Step)
endfunction
