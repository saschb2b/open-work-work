//===========================================================================
// PROBE: where 1.29.2 puts a shop's Sellunits and Sellitems on its command card, and whether the stock slots
// (SetAllUnitTypeSlots / SetAllItemTypeSlots, 11 after InitBlizzard) cap them. Poke War's Tavern sold 12 Pokemon
// at their Buttonpos in 1.29.2; Open Work Work drew 11 in list order. Lost Temple with three custom shops made by
// maptool (docs/games/warcraft-3/neutral-shops.md has the commands):
//   n000 (Tavern)          Sellunits Nbst,Nplh,Npbm,Nbrn,Nngs,Nfir,Ntin,Nalc: the stock Tavern's list reversed
//   n001 (Tavern)          Sellunits Hpal,Hamg,Hmkg,Hblm,Obla,Ofar,Otch,Oshd,Udea,Ulic,Udre,Ucrl: 12, clashing
//   n003 (Tavern)          Sellunits Hpal,Otch,Nalc: Otch clashes with Hpal before Nalc takes the last cell
//   n002 (Goblin Merchant) Sellitems pinv,spro,shea,pnvl,stel,cnob,prvt,tret,dust,bspd,stwp,phea: 12, three of them
//                          with no Buttonpos
// Each phase selects one shop for player 0; phases D and E come after SetAllUnitTypeSlots(4) and
// SetAllItemTypeSlots(4).
//===========================================================================
globals
    integer step = 0
    unit array shop
endglobals

function Show takes string name, unit u returns nothing
    call ClearTextMessages()
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 30.0, name)
    call Preload("PR " + name)
    call ClearSelection()
    call SelectUnit(u, true)
endfunction

function Step takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call Show("A n000: the stock Tavern's heroes in reverse", shop[0])
    elseif step == 2 then
        call Show("B n001: 12 heroes, clashing Buttonpos", shop[1])
    elseif step == 3 then
        call Show("C n002: 12 items in reverse, three with no Buttonpos", shop[2])
    elseif step == 4 then
        call SetAllUnitTypeSlots(4)
        call SetAllItemTypeSlots(4)
        call Show("D n001 after SetAllUnitTypeSlots(4)", shop[1])
    elseif step == 5 then
        call Show("E n002 after SetAllItemTypeSlots(4)", shop[2])
    elseif step == 6 then
        call Show("F n003: Hpal, Otch on Hpal's cell, then Nalc on the last cell", shop[3])
    elseif step == 7 then
        call PreloadGenEnd("shop-button-positions.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    set shop[0] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'n000', -600.0, -300.0, 270.0)
    set shop[1] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'n001', -300.0, -300.0, 270.0)
    set shop[2] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'n002', 0.0, -300.0, 270.0)
    set shop[3] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'n003', 300.0, -300.0, 270.0)
    call SetCameraPosition(-300.0, -300.0)
    call TimerStart(CreateTimer(), 5.0, true, function Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
