// PROBE (issue #1775): where 1.29.2 lets a Mercenary Camp's Forest Troll Berserker (nftb, collision 32) out. k2 and k3
// match ours; k1 does not: 1.29.2 passes over spots near that site's doodads (see unit-exit-spot.md).
//   k1  camp alone at tavern-hire-view.j's site (1800,-1000), buyer Footman north at (1792,-740)
//   k2  camp alone on open ground (2496,-1920), buyer north at (2496,-1700)
//   k3  camp at (3200,-1920) with a Tavern on its north side (3200,-1536), buyer east at (3420,-1920)
// Each camp sells one Troll, 4 s apart. Logged: "PROBE AT tag x y", "PROBE SOLD k x y" and "PROBE BUY k x y" (that
// camp's buyer) at the SELL event. Exact coordinates (R2I).
// Run: tools/oww.py parity tools/parity/probes/unit-exit-camp.j --record --import war3map.w3u=FILE, FILE as for
// tavern-hire-view.j (the Troll's Stock Start Delay usst set to 0).
// globals
//     unit array ce_camp
//     unit array ce_buy
//     integer ce_step = 0
//     integer ce_n = 0
// endglobals

function Ce_Pos takes unit u returns string
    return I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u)))
endfunction

function Ce_Sold takes nothing returns nothing
    local integer k = 1
    loop
        exitwhen k > 3
        if GetTriggerUnit() == ce_camp[k] then
            call Preload("PROBE SOLD k" + I2S(k) + " " + Ce_Pos(GetSoldUnit()))
            call Preload("PROBE BUY k" + I2S(k) + " " + Ce_Pos(ce_buy[k]))
        endif
        set k = k + 1
    endloop
    set ce_n = ce_n + 1
    if ce_n == 3 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-exit-camp.txt")
    endif
endfunction

function Ce_Sell takes nothing returns nothing
    set ce_step = ce_step + 1
    call IssueNeutralImmediateOrderById(Player(0), ce_camp[ce_step], 'nftb')
    if ce_step == 3 then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger s = CreateTrigger()
    local integer p = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call CreateUnit(Player(0), 'hcas', GetStartLocationX(GetPlayerStartLocation(Player(0))), GetStartLocationY(GetPlayerStartLocation(Player(0))), 270.0)
    call CreateUnit(Player(0), 'hhou', -5800.0, -1000.0, 270.0)
    set ce_camp[1] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', 1800.0, -1000.0, 270.0)
    set ce_camp[2] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', 2496.0, -1920.0, 270.0)
    set ce_camp[3] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', 3200.0, -1920.0, 270.0)
    call Preload("PROBE AT tavern3 " + Ce_Pos(CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', 3200.0, -1536.0, 270.0)))
    set ce_buy[1] = CreateUnit(Player(0), 'hfoo', 1792.0, -740.0, 270.0)
    set ce_buy[2] = CreateUnit(Player(0), 'hfoo', 2496.0, -1700.0, 270.0)
    set ce_buy[3] = CreateUnit(Player(0), 'hfoo', 3420.0, -1920.0, 180.0)
    call Preload("PROBE AT k1 " + Ce_Pos(ce_camp[1]))
    call Preload("PROBE AT k2 " + Ce_Pos(ce_camp[2]))
    call Preload("PROBE AT k3 " + Ce_Pos(ce_camp[3]))
    loop
        exitwhen p >= bj_MAX_PLAYER_SLOTS
        call TriggerRegisterPlayerUnitEvent(s, Player(p), EVENT_PLAYER_UNIT_SELL, null)
        set p = p + 1
    endloop
    call TriggerAddAction(s, function Ce_Sold)
    call TimerStart(CreateTimer(), 4.0, true, function Ce_Sell)
endfunction
