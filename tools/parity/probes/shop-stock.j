// Shop probe on Lost Temple (neutral hostiles removed), Player 0 with 50000 gold and lumber and a Town Hall.
// Buyer Paladin A by the south-west Goblin Merchant (-5376,-4288), a Tavern and a Mercenary Camp made beside it.
// 1 s: buy each Goblin Merchant item once; 2 s: dust again; then every second dust, cnob, prvt (restock times), and
// every 5 s each Tavern hero and each camp mercenary until one is bought. Paladin B by the north-east merchant
// (5568,3456) pawns cnob, a 3-charge and a 1-charge Healing Salve, ratc, pghe and a Tome of Strength from 5 s.
// Paladin C at the Fountain of Health and D at a Fountain of Mana with 100 life / 0 mana from 2 s.
// Rows: "buy <t> <shop> <id> dg=<gold change> dw=<lumber change> items=<n> units=<n>", "pawn <t> <id> dg=..",
// "fnt <t> <name> life mana".
// globals
//     timer probe_clock = null
//     unit probe_a = null
//     unit probe_b = null
//     unit probe_c = null
//     unit probe_d = null
//     unit probe_shop = null
//     unit probe_shop2 = null
//     unit probe_tav = null
//     unit probe_mer = null
//     integer probe_tick = 0
//     integer array probe_pawn
//     item array probe_pawnit
//     boolean probe_tavok = false
//     boolean probe_merok = false
//     integer probe_lastunits = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_Units takes nothing returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        set n = n + 1
    endloop
    call DestroyGroup(g)
    set g = null
    return n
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

// Buys id at shop and logs what changed. Returns true when the gold went down.
function Probe_Buy takes unit shop, string name, integer id returns boolean
    local integer g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    local integer w = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
    local integer n = Probe_Units()
    local boolean ok = IssueNeutralImmediateOrderById(Player(0), shop, id)
    local integer dg = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) - g
    call Preload("PROBE buy " + Probe_T() + " " + name + " " + I2S(id) + " ret=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " dg=" + I2S(dg) + " dw=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER) - w) + " items=" + I2S(UnitInventoryCount(probe_a)) + " units=" + I2S(Probe_Units() - n))
    call Probe_Clear(probe_a)
    return dg < 0
endfunction

function Probe_Fnt takes nothing returns nothing
    call Preload("PROBE fnt " + Probe_T() + " health life=" + R2SW(GetUnitState(probe_c, UNIT_STATE_LIFE), 1, 1) + " mana=" + R2SW(GetUnitState(probe_c, UNIT_STATE_MANA), 1, 1))
    call Preload("PROBE fnt " + Probe_T() + " mana life=" + R2SW(GetUnitState(probe_d, UNIT_STATE_LIFE), 1, 1) + " mana=" + R2SW(GetUnitState(probe_d, UNIT_STATE_MANA), 1, 1))
endfunction

function Probe_Pawn takes integer k returns nothing
    local integer g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
    local boolean ok = UnitDropItemTarget(probe_b, probe_pawnit[k], probe_shop2)
    call Preload("PROBE pawn " + Probe_T() + " " + I2S(probe_pawn[k]) + " ch=" + I2S(GetItemCharges(probe_pawnit[k])) + " ret=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " order=" + I2S(GetUnitCurrentOrder(probe_b)))
endfunction

function Probe_PawnLog takes nothing returns nothing
    call Preload("PROBE pawngold " + Probe_T() + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " items=" + I2S(UnitInventoryCount(probe_b)))
endfunction

function Probe_Tick takes nothing returns nothing
    local integer t
    set probe_tick = probe_tick + 1
    set t = probe_tick
    if t == 1 then
        call Preload("PROBE dist shop=" + I2S(R2I(SquareRoot((GetUnitX(probe_a) - GetUnitX(probe_shop)) * (GetUnitX(probe_a) - GetUnitX(probe_shop)) + (GetUnitY(probe_a) - GetUnitY(probe_shop)) * (GetUnitY(probe_a) - GetUnitY(probe_shop))))) + " pawn=" + I2S(R2I(SquareRoot((GetUnitX(probe_b) - GetUnitX(probe_shop2)) * (GetUnitX(probe_b) - GetUnitX(probe_shop2)) + (GetUnitY(probe_b) - GetUnitY(probe_shop2)) * (GetUnitY(probe_b) - GetUnitY(probe_shop2)))))))
        call Probe_Buy(probe_shop, "ngme", 'dust')
        call Probe_Buy(probe_shop, "ngme", 'prvt')
        call Probe_Buy(probe_shop, "ngme", 'cnob')
        call Probe_Buy(probe_shop, "ngme", 'stwp')
        call Probe_Buy(probe_shop, "ngme", 'bspd')
        call Probe_Buy(probe_shop, "ngme", 'stel')
        call Probe_Buy(probe_shop, "ngme", 'tret')
        call Probe_Buy(probe_shop, "ngme", 'pnvl')
        call Probe_Buy(probe_shop, "ngme", 'shea')
        call Probe_Buy(probe_shop, "ngme", 'spro')
        call Probe_Buy(probe_shop, "ngme", 'pinv')
        call Probe_Buy(probe_shop, "ngme", 'ratc')
        call Probe_Buy(probe_tav, "ntav", 'Nngs')
        call Probe_Buy(probe_mer, "nmer", 'nkob')
    elseif t == 2 then
        call Probe_Buy(probe_shop, "ngme", 'dust')
        call SetUnitState(probe_c, UNIT_STATE_LIFE, 100.0)
        call SetUnitState(probe_c, UNIT_STATE_MANA, 0.0)
        call SetUnitState(probe_d, UNIT_STATE_LIFE, 100.0)
        call SetUnitState(probe_d, UNIT_STATE_MANA, 0.0)
    else
        if Probe_Buy(probe_shop, "ngme", 'dust') then
            call Preload("PROBE restock dust " + Probe_T())
        endif
        if Probe_Buy(probe_shop, "ngme", 'cnob') then
            call Preload("PROBE restock cnob " + Probe_T())
        endif
        if Probe_Buy(probe_shop, "ngme", 'prvt') then
            call Preload("PROBE restock prvt " + Probe_T())
        endif
        if ModuloInteger(t, 5) == 0 then
            if not probe_tavok then
                set probe_tavok = Probe_Buy(probe_tav, "ntav", 'Nngs')
                if not probe_tavok then
                    set probe_tavok = Probe_Buy(probe_tav, "ntav", 'Nbrn')
                endif
            endif
            if not probe_merok then
                set probe_merok = Probe_Buy(probe_mer, "nmer", 'nkob')
                if not probe_merok then
                    set probe_merok = Probe_Buy(probe_mer, "nmer", 'nfsp')
                endif
                if not probe_merok then
                    set probe_merok = Probe_Buy(probe_mer, "nmer", 'nftb')
                endif
            endif
        endif
    endif
    if t >= 2 and t <= 14 then
        call Probe_Fnt()
    endif
    if t >= 5 and t <= 10 then
        call Probe_Pawn(t - 5)
    endif
    if t >= 5 and t <= 12 then
        call Probe_PawnLog()
    endif
    if t >= 200 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("shop-stock.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer k = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 50000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 50000)
    call CreateUnit(Player(0), 'htow', 1280.0, -6848.0, 270.0)
    call CreateUnit(Player(0), 'hhou', 1280.0, -6100.0, 270.0)
    call CreateUnit(Player(0), 'hhou', 1500.0, -6100.0, 270.0)
    call CreateUnit(Player(0), 'hhou', 1720.0, -6100.0, 270.0)
    call CreateUnit(Player(0), 'hhou', 1940.0, -6100.0, 270.0)
    set g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) == 'ngme' and GetUnitX(u) < 0.0 then
            set probe_shop = u
        elseif GetUnitTypeId(u) == 'ngme' then
            set probe_shop2 = u
        endif
    endloop
    call Preload("PROBE shops " + UnitId2String(GetUnitTypeId(probe_shop)) + " " + UnitId2String(GetUnitTypeId(probe_shop2)))
    set probe_tav = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', -4900.0, -4700.0, 270.0)
    set probe_mer = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', -5300.0, -4900.0, 270.0)
    set probe_a = CreateUnit(Player(0), 'Hpal', -5200.0, -4450.0, 270.0)
    set probe_b = CreateUnit(Player(0), 'Hpal', 5568.0, 3150.0, 270.0)
    set probe_c = CreateUnit(Player(0), 'Hpal', -64.0, -300.0, 270.0)
    set probe_d = CreateUnit(Player(0), 'Hpal', 3000.0, -1000.0, 270.0)
    call CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nfom', 3000.0, -1300.0, 270.0)
    set probe_pawn[0] = 'cnob'
    set probe_pawn[1] = 'hslv'
    set probe_pawn[2] = 'hslv'
    set probe_pawn[3] = 'ratc'
    set probe_pawn[4] = 'pghe'
    set probe_pawn[5] = 'tstr'
    loop
        exitwhen k > 5
        set probe_pawnit[k] = UnitAddItemById(probe_b, probe_pawn[k])
        set k = k + 1
    endloop
    call SetItemCharges(probe_pawnit[2], 1)
    call DestroyGroup(g)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
endfunction
