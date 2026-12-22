// What Upkeep and a player's counters do with each kind of gain (#2139). Lost Temple without creeps. Player 1 has a Town
// Hall and eight paused Mountain Giants, 56 food, and so Low Upkeep: 70 of 100 gold. One gain comes after the other:
//   gold     1 s: a Peasant on the Gold Mine; pillage 16 s: a Grunt with Pillage on a creep's Farm (80 gold, 20 lumber)
//   transmute 34 s: a Goblin Alchemist at a creep's Gnoll (105 gold, bounty 4 to 6), one at 37 s and one at 40 s; plain
//             43 s: at a Gnoll of Player 2, who gives no bounty; bounty 46 s: three of the creeps' Gnolls killed
//   lumber   50 s: SetPlayerState puts the lumber upkeep to 40, a Peasant on the nearest tree
//   adjust   80 s: 100 gold, a second later 100 lumber by AdjustPlayerStateBJ
//   counter  83 s: SetPlayerState puts the gathered gold up by 100, a second later the gathered lumber
//   rest     88 s: SetPlayerState puts gold and lumber to 0, then five Transmutes at Player 2's Gnolls, 58.8 gold each
//   lords    104 s: three of the creeps' Ogre Lords killed, bounty 55 to 65; coins 108 s: Gold Coins (250), then a Bundle
//            of Lumber with the lumber upkeep at 40; sale 113 s: Boots of Speed to a Goblin Merchant; cancel 118 s: a
//            Footman ordered and cancelled
//   high     124 s: sixteen Mountain Giants, High Upkeep: 40 of 100 gold; two Ogre Lords killed, a Transmute at Player 2's
//            Gnoll, a Peasant on the Gold Mine; raid 148 s: the Grunt on a Farm there
// Rows: "<t> <window> <gold owned> <gathered> <mined> <after upkeep> <lost to upkeep> <lumber owned> <gathered> <total>
// <lost to upkeep>", the changes since the last tenth of a second.
// Run with: python3 tools/oww.py parity upkeep-gains
// globals
//     timer ug_clock = null
//     string ug_win = "none"
//     integer ug_tick = 0
//     unit ug_mine = null
//     unit ug_foot = null
//     real ug_x = 0.0
//     real ug_y = 0.0
//     integer array ug_last
//     destructable ug_tree = null
//     real ug_near = 9000000.0
// endglobals

function UG_Row takes string s returns nothing
    call Preload("PROBE scene 1 " + R2SW(TimerGetElapsed(ug_clock), 1, 1) + " " + s)
endfunction

function UG_Count takes player p, integer c returns integer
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

function UG_Poll takes nothing returns nothing
    local integer c = 0
    local integer v
    local string s = ""
    local boolean changed = false
    loop
        exitwhen c > 8
        set v = UG_Count(Player(0), c)
        if v != ug_last[c] then
            set changed = true
        endif
        set s = s + " " + I2S(v - ug_last[c])
        set ug_last[c] = v
        set c = c + 1
    endloop
    if changed then
        call UG_Row(ug_win + s)
    endif
endfunction

function UG_Clear takes player p returns nothing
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

function UG_NearerTree takes nothing returns nothing
    local destructable d = GetEnumDestructable()
    local real dx = GetDestructableX(d) - ug_x
    local real dy = GetDestructableY(d) - ug_y
    if GetDestructableLife(d) > 0.0 and dx * dx + dy * dy < ug_near then
        set ug_near = dx * dx + dy * dy
        set ug_tree = d
    endif
endfunction

// The Town Hall and so many Mountain Giants, 7 food each, and nothing else of Player 1's.
function UG_Camp takes integer giants returns nothing
    local integer i = 0
    call UG_Clear(Player(0))
    call CreateUnit(Player(0), 'htow', ug_x, ug_y, 270.0)
    loop
        exitwhen i == giants
        call PauseUnit(CreateUnit(Player(0), 'emtg', ug_x, ug_y, 270.0), true)
        set i = i + 1
    endloop
endfunction

function UG_Base takes nothing returns nothing
    call UG_Camp(8)
endfunction

function UG_Worker takes real side, widget goal returns nothing
    call IssueTargetOrder(CreateUnit(Player(0), 'hpea', ug_x, ug_y + side, 270.0), "harvest", goal)
endfunction

function UG_Gnoll takes player p returns unit
    local unit u = CreateUnit(p, 'ngno', ug_x + 700.0, ug_y, 180.0)
    call PauseUnit(u, true)
    return u
endfunction

// The last Alchemist goes, so that his food does not reach High Upkeep.
function UG_Transmute takes player p returns nothing
    call RemoveUnit(ug_foot)
    set ug_foot = CreateUnit(Player(0), 'Nalc', ug_x + 400.0, ug_y, 0.0)
    call SetHeroLevel(ug_foot, 6, false)
    call SelectHeroSkill(ug_foot, 'ANtm')
    call IssueTargetOrder(ug_foot, "transmute", UG_Gnoll(p))
endfunction

// A creep of the type, killed by a Footman of Player 1's.
function UG_Kill takes integer id returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, ug_x + 700.0, ug_y, 180.0)
    local unit foot = CreateUnit(Player(0), 'hfoo', ug_x + 400.0, ug_y, 0.0)
    call UnitDamageTarget(foot, u, 5000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call RemoveUnit(foot)
endfunction

function UG_Pillage takes nothing returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hhou', ug_x + 700.0, ug_y, 270.0)
    call SetPlayerTechResearched(Player(0), 'Ropg', 1)
    call IssueTargetOrder(CreateUnit(Player(0), 'ogru', ug_x + 500.0, ug_y, 0.0), "attack", u)
endfunction

function UG_Upkeep takes player p returns nothing
    call UG_Row("food " + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED)) + " gold upkeep " + I2S(GetPlayerState(p, PLAYER_STATE_GOLD_UPKEEP_RATE)) + " lumber upkeep " + I2S(GetPlayerState(p, PLAYER_STATE_LUMBER_UPKEEP_RATE)))
endfunction

function UG_High takes player p returns nothing
    if ug_tick == 124 then
        set ug_win = "high"
        call UG_Camp(16)
        call UG_Upkeep(p)
    elseif ug_tick == 125 or ug_tick == 126 then
        call UG_Kill('nogl')
    elseif ug_tick == 127 then
        call UG_Transmute(Player(1))
    elseif ug_tick == 131 then
        call UG_Camp(16)
        call UG_Worker(-300.0, ug_mine)
    elseif ug_tick == 148 then
        set ug_win = "raid"
        call UG_Camp(16)
        call UG_Pillage()
    elseif ug_tick == 166 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("upkeep-gains.txt")
    endif
endfunction

function UG_Other takes player p returns nothing
    if ug_tick == 88 then
        set ug_win = "rest"
        call UG_Base()
        call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 0)
        call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 0)
        call UG_Transmute(Player(1))
    elseif ug_tick == 91 or ug_tick == 94 or ug_tick == 97 or ug_tick == 100 then
        call UG_Transmute(Player(1))
    elseif ug_tick == 104 then
        set ug_win = "lords"
        call UG_Base()
        call UG_Kill('nogl')
    elseif ug_tick == 105 or ug_tick == 106 then
        call UG_Kill('nogl')
    elseif ug_tick == 108 then
        set ug_win = "coins"
        set ug_foot = CreateUnit(p, 'Hpal', ug_x + 400.0, ug_y, 0.0)
        call SetPlayerState(p, PLAYER_STATE_LUMBER_UPKEEP_RATE, 40)
        call UG_Upkeep(p)
        call UnitAddItemById(ug_foot, 'gold')
    elseif ug_tick == 110 then
        call UnitAddItemById(ug_foot, 'lmbr')
    elseif ug_tick == 113 then
        set ug_win = "sale"
        call UnitDropItemTarget(ug_foot, UnitAddItemById(ug_foot, 'bspd'), CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', ug_x + 700.0, ug_y, 270.0))
    elseif ug_tick == 118 then
        set ug_win = "cancel"
        set ug_foot = CreateUnit(p, 'hbar', ug_x + 700.0, ug_y, 270.0)
        call IssueImmediateOrderById(ug_foot, 'hfoo')
    elseif ug_tick == 120 then
        call IssueImmediateOrderById(ug_foot, 851976)
    else
        call UG_High(p)
    endif
endfunction

function UG_Late takes player p returns nothing
    if ug_tick == 46 then
        set ug_win = "bounty"
        call UG_Base()
        set ug_foot = CreateUnit(p, 'hfoo', ug_x + 400.0, ug_y, 0.0)
    elseif ug_tick > 46 and ug_tick < 50 then
        call UnitDamageTarget(ug_foot, UG_Gnoll(Player(PLAYER_NEUTRAL_AGGRESSIVE)), 5000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    elseif ug_tick == 50 then
        set ug_win = "lumber"
        call SetPlayerState(p, PLAYER_STATE_LUMBER_UPKEEP_RATE, 40)
        call UG_Upkeep(p)
        call UG_Worker(300.0, ug_tree)
    elseif ug_tick == 80 then
        set ug_win = "adjust"
        call UG_Base()
        call AdjustPlayerStateBJ(100, p, PLAYER_STATE_RESOURCE_GOLD)
    elseif ug_tick == 81 then
        call AdjustPlayerStateBJ(100, p, PLAYER_STATE_RESOURCE_LUMBER)
    elseif ug_tick == 83 then
        set ug_win = "counter"
        call SetPlayerState(p, PLAYER_STATE_GOLD_GATHERED, GetPlayerState(p, PLAYER_STATE_GOLD_GATHERED) + 100)
    elseif ug_tick == 84 then
        call SetPlayerState(p, PLAYER_STATE_LUMBER_GATHERED, GetPlayerState(p, PLAYER_STATE_LUMBER_GATHERED) + 100)
    else
        call UG_Other(p)
    endif
endfunction

function UG_Step takes nothing returns nothing
    local player p = Player(0)
    set ug_tick = ug_tick + 1
    if ug_tick == 1 then
        set ug_win = "gold"
        call UG_Base()
        call UG_Upkeep(p)
        call UG_Worker(-300.0, ug_mine)
    elseif ug_tick == 16 then
        set ug_win = "pillage"
        call UG_Base()
        call UG_Pillage()
    elseif ug_tick == 34 then
        set ug_win = "transmute"
        call UG_Base()
        call UG_Transmute(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    elseif ug_tick == 37 or ug_tick == 40 then
        call UG_Transmute(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    elseif ug_tick == 43 then
        set ug_win = "plain"
        call UG_Transmute(Player(1))
    else
        call UG_Late(p)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local location l = GetPlayerStartLocationLoc(Player(0))
    set ug_clock = CreateTimer()
    call TimerStart(ug_clock, 1000.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call UG_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerState(Player(PLAYER_NEUTRAL_AGGRESSIVE), PLAYER_STATE_GIVES_BOUNTY, 1)
    set ug_x = GetLocationX(l)
    set ug_y = GetLocationY(l)
    set ug_mine = MeleeFindNearestMine(l, 2000.0)
    call EnumDestructablesInRect(bj_mapInitialPlayableArea, null, function UG_NearerTree)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 0)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 0)
    call TimerStart(CreateTimer(), 0.1, true, function UG_Poll)
    call TimerStart(CreateTimer(), 1.0, true, function UG_Step)
endfunction
