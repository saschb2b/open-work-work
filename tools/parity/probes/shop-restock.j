// Restock probe on Lost Temple (neutral hostiles removed), Player 0 with 50000 gold and lumber (#1767).
// Paladin A stands by the south-west Goblin Merchant (-5376,-4288). Every 0.1 s it buys one dust, cnob and prvt each;
// a buy that took gold logs "restock <id> <t>", so the first row is when the shop first sells and the next ones are
// the restock times. At 10 s Paladin B and a new Goblin Merchant are made in the north-east, and B buys dust from
// that merchant every 0.1 s until one is sold ("first b <t>"): a first sale held from the game start or from the
// shop's creation. A Mercenary Camp made at the start beside A sells mercenaries the same way ("merc <id> <t>"; a
// Town Hall gives the food). The game runs 130 s.
// globals
//     timer probe_clock = null
//     unit probe_a = null
//     unit probe_shop = null
//     unit probe_shop3 = null
//     unit probe_b = null
//     unit probe_mer = null
//     integer array probe_merc
//     integer probe_tick = 0
//     integer array probe_id
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Clear takes unit u returns nothing
    local integer k = 0
    loop
        exitwhen k > 5
        if UnitItemInSlot(u, k) != null then
            call RemoveItem(UnitItemInSlot(u, k))
        endif
        set k = k + 1
    endloop
endfunction

// Buys id once; true when the gold went down.
function Probe_Buy takes unit shop, unit buyer, integer id returns boolean
    local integer g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    call IssueNeutralImmediateOrderById(Player(0), shop, id)
    call Probe_Clear(buyer)
    return GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) < g
endfunction

function Probe_Tick takes nothing returns nothing
    local integer k = 0
    set probe_tick = probe_tick + 1
    if probe_tick == 1 then
        call Preload("PROBE dist shop=" + I2S(R2I(SquareRoot((GetUnitX(probe_a) - GetUnitX(probe_shop)) * (GetUnitX(probe_a) - GetUnitX(probe_shop)) + (GetUnitY(probe_a) - GetUnitY(probe_shop)) * (GetUnitY(probe_a) - GetUnitY(probe_shop))))))
    endif
    loop
        exitwhen k > 2
        if Probe_Buy(probe_shop, probe_a, probe_id[k]) then
            call Preload("PROBE restock " + I2S(probe_id[k]) + " " + Probe_T())
        endif
        set k = k + 1
    endloop
    set k = 0
    loop
        exitwhen k > 2
        if Probe_Buy(probe_mer, probe_a, probe_merc[k]) then
            call Preload("PROBE merc " + I2S(probe_merc[k]) + " " + Probe_T())
        endif
        set k = k + 1
    endloop
    if probe_tick == 100 then
        set probe_shop3 = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', 4600.0, 2600.0, 270.0)
        set probe_b = CreateUnit(Player(0), 'Hpal', 4600.0, 2850.0, 270.0)
    elseif probe_tick > 100 and probe_b != null then
        if Probe_Buy(probe_shop3, probe_b, 'dust') then
            call Preload("PROBE first b " + Probe_T())
            set probe_b = null
        endif
    endif
    if probe_tick >= 1300 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("shop-restock.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngme' and GetUnitX(u) < 0.0 then
            set probe_shop = u
        endif
    endloop
    call DestroyGroup(g)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 50000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 50000)
    set probe_a = CreateUnit(Player(0), 'Hpal', -5200.0, -4450.0, 270.0)
    set probe_mer = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', -5200.0, -4720.0, 270.0)
    call CreateUnit(Player(0), 'htow', 1280.0, -6848.0, 270.0)
    set probe_merc[0] = 'nkob'
    set probe_merc[1] = 'nfsp'
    set probe_merc[2] = 'nftb'
    set probe_id[0] = 'dust'
    set probe_id[1] = 'cnob'
    set probe_id[2] = 'prvt'
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function Probe_Tick)
endfunction
