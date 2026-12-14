// Whose shop shows its merchandise on the command card (#1875). Three Goblin Merchants ('ngme') 500 below player 0's
// start on Lost Temple, fog and black mask off (a unit under the mask cannot be selected): owned by Player(1) (an
// enemy), Player(15) (an empty slot since 1.29's 24 players) and Neutral Passive. Each is selected in turn for 10 s from 2 s, with its owner's name as a message on screen; shoot the card
// in each window. Rows "PROBE <owner> passive=<0/1> <0/1>" give the alliance both ways at the start.
// Build the map with tools/oww_parity.py's prepare() and run
// `tools/oww.py retail MAP --do "wait 30; key Space; wait 5; key Space; wait 5; shot a; wait 10; shot b; wait 10; shot c"`.
// globals
//     unit array sco_u
//     string array sco_name
//     integer sco_k = 0
// endglobals

function Sco_Next takes nothing returns nothing
    call ClearSelection()
    if sco_k > 2 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("shop-card-owner.txt")
        return
    endif
    call SelectUnit(sco_u[sco_k], true)
    call PanCameraToTimed(GetUnitX(sco_u[sco_k]), GetUnitY(sco_u[sco_k]), 0.0)
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 9.0, "shop of " + sco_name[sco_k])
    call Preload("PROBE select " + sco_name[sco_k])
    set sco_k = sco_k + 1
endfunction

function Sco_Add takes integer i, player p, string name returns nothing
    local location s = GetStartLocationLoc(GetPlayerStartLocation(Player(0)))
    set sco_u[i] = CreateUnit(p, 'ngme', GetLocationX(s) - 600.0 + 600.0 * I2R(i), GetLocationY(s) - 500.0, 270.0)
    call RemoveLocation(s)
    set sco_name[i] = name
    call Preload("PROBE " + name + " passive=" + I2S(IntegerTertiaryOp(GetPlayerAlliance(p, Player(0), ALLIANCE_PASSIVE), 1, 0)) + " " + I2S(IntegerTertiaryOp(GetPlayerAlliance(Player(0), p, ALLIANCE_PASSIVE), 1, 0)))
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call Sco_Add(0, Player(1), "Player1")
    call Sco_Add(1, Player(15), "Player15")
    call Sco_Add(2, Player(PLAYER_NEUTRAL_PASSIVE), "NeutralPassive")
    call TimerStart(CreateTimer(), 2.0, false, function Sco_Next)
    call TimerStart(CreateTimer(), 12.0, false, function Sco_Next)
    call TimerStart(CreateTimer(), 22.0, false, function Sco_Next)
    call TimerStart(CreateTimer(), 32.0, false, function Sco_Next)
endfunction
