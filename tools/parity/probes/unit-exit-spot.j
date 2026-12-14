// PROBE (issue #1775): where does 1.29.2 put a unit that leaves a building: trained Footmen (collision 31), a trained
// Peasant (16) and sold Heroes (32)? Exact coordinates (R2I), no rounding. Player 0 has gold, three Farms and an Altar
// for food and Heroes; the producers stand on Lost Temple's open ground:
//   castle      hcas at player 0's start location, trains a Peasant (16x16 pathing texture)
//   barracks A  hbar at (1472,-1792), facing 270, trains two Footmen in a row (the second leaves while the first stands)
//   barracks B  hbar at (2496,-1920), facing 0, trains two Footmen in a row (12x12 texture)
//   tavern      ntav at (1472,-960), facing 270, sells three Heroes 4 s apart (Npbm, Nngs, Nbrn), none moved, to a
//               Footman of player 0 north of it (a buyer east of it walked onto the exit row and moved Hero 2)
// Logged: "PROBE TRAIN producer n x y" at EVENT_PLAYER_UNIT_TRAIN_FINISH, "PROBE SOLD tavern n x y" at the SELL event
// with "PROBE FOOT n x y" (the buyer) and "PROBE PREV n k x y" (the Heroes sold before), "PROBE AT producer x y" for
// each producer after creation. Barracks A and the Castle stand elsewhere in ours (#2125); their units' offsets match.
// Run: tools/oww.py parity tools/parity/probes/unit-exit-spot.j --record --import war3map.w3u=FILE, FILE as for
// tavern-hire-view.j (the four Heroes' and the Troll's Stock Start Delay usst set to 0).
// globals
//     unit ex_bara = null
//     unit ex_barb = null
//     unit ex_tav = null
//     integer ex_na = 0
//     integer ex_nb = 0
//     integer ex_ns = 0
//     integer ex_step = 0
//     unit ex_cas = null
//     integer ex_nc = 0
//     unit array ex_hero
//     unit ex_foot = null
// endglobals

function Ex_Pos takes unit u returns string
    return I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u)))
endfunction

function Ex_Trained takes nothing returns nothing
    local unit p = GetTriggerUnit()
    local unit u = GetTrainedUnit()
    if p == ex_bara then
        set ex_na = ex_na + 1
        call Preload("PROBE TRAIN a " + I2S(ex_na) + " " + Ex_Pos(u))
    elseif p == ex_barb then
        set ex_nb = ex_nb + 1
        call Preload("PROBE TRAIN b " + I2S(ex_nb) + " " + Ex_Pos(u))
    elseif p == ex_cas then
        set ex_nc = ex_nc + 1
        call Preload("PROBE TRAIN castle " + I2S(ex_nc) + " " + Ex_Pos(u))
    endif
    if ex_na == 2 and ex_nb == 2 and ex_nc == 1 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-exit-spot.txt")
    endif
    set p = null
    set u = null
endfunction

function Ex_Sold takes nothing returns nothing
    local integer k = 1
    set ex_ns = ex_ns + 1
    set ex_hero[ex_ns] = GetSoldUnit()
    call Preload("PROBE SOLD tavern " + I2S(ex_ns) + " " + Ex_Pos(GetSoldUnit()))
    call Preload("PROBE FOOT " + I2S(ex_ns) + " " + Ex_Pos(ex_foot))
    loop
        exitwhen k >= ex_ns
        call Preload("PROBE PREV " + I2S(ex_ns) + " " + I2S(k) + " " + Ex_Pos(ex_hero[k]))
        set k = k + 1
    endloop
endfunction

function Ex_Sell takes nothing returns nothing
    set ex_step = ex_step + 1
    if ex_step == 1 then
        call IssueNeutralImmediateOrderById(Player(0), ex_tav, 'Npbm')
    elseif ex_step == 2 then
        call IssueNeutralImmediateOrderById(Player(0), ex_tav, 'Nngs')
    else
        call IssueNeutralImmediateOrderById(Player(0), ex_tav, 'Nbrn')
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Ex_Go takes nothing returns nothing
    call IssueImmediateOrderById(ex_bara, 'hfoo')
    call IssueImmediateOrderById(ex_bara, 'hfoo')
    call IssueImmediateOrderById(ex_barb, 'hfoo')
    call IssueImmediateOrderById(ex_barb, 'hfoo')
    call IssueImmediateOrderById(ex_cas, 'hpea')
    call TimerStart(CreateTimer(), 4.0, true, function Ex_Sell)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger s = CreateTrigger()
    local integer p = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    set ex_cas = CreateUnit(Player(0), 'hcas', GetStartLocationX(GetPlayerStartLocation(Player(0))), GetStartLocationY(GetPlayerStartLocation(Player(0))), 270.0)
    call CreateUnit(Player(0), 'hhou', -5800.0, -1000.0, 270.0)
    call CreateUnit(Player(0), 'hhou', -5600.0, -1000.0, 270.0)
    call CreateUnit(Player(0), 'hhou', -5400.0, -1000.0, 270.0)
    call CreateUnit(Player(0), 'halt', -5800.0, -1400.0, 270.0)
    set ex_bara = CreateUnit(Player(0), 'hbar', 1472.0, -1792.0, 270.0)
    set ex_barb = CreateUnit(Player(0), 'hbar', 2496.0, -1920.0, 0.0)
    set ex_tav = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', 1472.0, -960.0, 270.0)
    // A neutral shop sells only to a player with a unit in reach: a Footman east of the Tavern, off its south side.
    set ex_foot = CreateUnit(Player(0), 'hfoo', 1472.0, -740.0, 270.0)
    call Preload("PROBE AT castle " + Ex_Pos(ex_cas))
    call Preload("PROBE AT a " + Ex_Pos(ex_bara))
    call Preload("PROBE AT b " + Ex_Pos(ex_barb))
    call Preload("PROBE AT tavern " + Ex_Pos(ex_tav))
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_TRAIN_FINISH, null)
    call TriggerAddAction(t, function Ex_Trained)
    loop
        exitwhen p >= bj_MAX_PLAYER_SLOTS
        call TriggerRegisterPlayerUnitEvent(s, Player(p), EVENT_PLAYER_UNIT_SELL, null)
        set p = p + 1
    endloop
    call TriggerAddAction(s, function Ex_Sold)
    call TimerStart(CreateTimer(), 3.0, false, function Ex_Go)
endfunction
