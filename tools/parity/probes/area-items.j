//===========================================================================
// PROBE: whether 1.29.2's other area items reach a unit by its collision, as Scroll of Mana and Healing do (#2302).
// On (4)LostTemple five player-0 Paladins each carry one item amid six player-0 Footmen (collision 31) at Area - 20,
// + 10, + 20, + 30, + 40 and + 60, one every 60 degrees, every unit's pathing off and put on its exact spot with
// SetUnitX/Y. Scenes: 0 Scroll of Regeneration (sreg, AIsl, Area 600); 1 Scroll of Restoration (sres, AIra, 600);
// 2 Scroll of Speed (shas, AIsa, 600); 3 Rune of Shielding (rsps, ANse, 1400; picked up); 4 Scroll of Resurrection
// (srrc, AIrs, 900; its Footmen killed at 1 s). At 1 s the other Footmen are set to 100 life. At 3 s each Paladin uses
// its item. Logged at 3.5 s per Footman: its distance, life, alive, and its levels of BIrg, Bspe and BNss; for scene 0
// also at 4, 5 and 7 s its life and its levels of BIrg, BIrl and BIrm.
// `python3 tools/oww.py parity tools/parity/probes/area-items.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer ai_tick = 0
//     unit array ai_h
//     integer array ai_item
//     unit array ai_u
//     integer array ai_s
//     integer ai_n = 0
// endglobals
//===========================================================================
function AI_Put takes unit u, real x, real y returns nothing
    call SetUnitPathing(u, false)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call SetUnitAcquireRange(u, 0.0)
endfunction

function AI_Dist takes integer i returns integer
    local real dx = GetUnitX(ai_u[i]) - GetUnitX(ai_h[ai_s[i]])
    local real dy = GetUnitY(ai_u[i]) - GetUnitY(ai_h[ai_s[i]])
    return R2I(SquareRoot(dx * dx + dy * dy) + 0.5)
endfunction

// Scene S: a Paladin with item IT at (X, Y) amid six Footmen at AREA - 20 .. AREA + 60.
function AI_Ring takes integer s, integer it, real x, real y, real area returns nothing
    local integer k = 0
    local real r
    local unit u
    set ai_h[s] = CreateUnit(Player(0), 'Hpal', x, y, 90.0)
    call AI_Put(ai_h[s], x, y)
    set ai_item[s] = it
    if it != 'rsps' then
        call UnitAddItemById(ai_h[s], it)
    endif
    loop
        exitwhen k >= 6
        if k == 0 then
            set r = area - 20.0
        elseif k == 5 then
            set r = area + 60.0
        else
            set r = area + 10.0 * k
        endif
        set u = CreateUnit(Player(0), 'hfoo', x + r * Cos(k * 1.0471976), y + r * Sin(k * 1.0471976), 270.0)
        call AI_Put(u, x + r * Cos(k * 1.0471976), y + r * Sin(k * 1.0471976))
        set ai_u[ai_n] = u
        set ai_s[ai_n] = s
        set ai_n = ai_n + 1
        set k = k + 1
    endloop
endfunction

function AI_Tick takes nothing returns nothing
    local integer i = 0
    local integer s = 0
    set ai_tick = ai_tick + 1
    if ai_tick == 10 then
        loop
            exitwhen i >= ai_n
            if ai_s[i] == 4 then
                call KillUnit(ai_u[i])
            else
                call SetUnitState(ai_u[i], UNIT_STATE_LIFE, 100.0)
            endif
            set i = i + 1
        endloop
    elseif ai_tick == 30 then
        loop
            exitwhen s >= 5
            if ai_item[s] == 'rsps' then
                call Preload("PROBE s" + I2S(s) + " use=" + I2S(IntegerTertiaryOp(UnitAddItem(ai_h[s], CreateItem('rsps', GetUnitX(ai_h[s]), GetUnitY(ai_h[s]))), 1, 0)))
            else
                call Preload("PROBE s" + I2S(s) + " use=" + I2S(IntegerTertiaryOp(UnitUseItem(ai_h[s], UnitItemInSlot(ai_h[s], 0)), 1, 0)))
            endif
            set s = s + 1
        endloop
    elseif ai_tick == 35 then
        loop
            exitwhen i >= ai_n
            call Preload("PROBE s" + I2S(ai_s[i]) + " d=" + I2S(AI_Dist(i)) + " life=" + I2S(R2I(GetWidgetLife(ai_u[i]) + 0.5)) + " alive=" + I2S(IntegerTertiaryOp(GetWidgetLife(ai_u[i]) >= 0.405, 1, 0)) + " BIrg=" + I2S(GetUnitAbilityLevel(ai_u[i], 'BIrg')) + " Bspe=" + I2S(GetUnitAbilityLevel(ai_u[i], 'Bspe')) + " BNss=" + I2S(GetUnitAbilityLevel(ai_u[i], 'BNss')))
            set i = i + 1
        endloop
    elseif ai_tick == 40 or ai_tick == 50 or ai_tick == 70 then
        loop
            exitwhen i >= ai_n
            if ai_s[i] == 0 then
                call Preload("PROBE s0 t=" + I2S(ai_tick) + " d=" + I2S(AI_Dist(i)) + " life=" + I2S(R2I(GetWidgetLife(ai_u[i]) + 0.5)) + " BIrg=" + I2S(GetUnitAbilityLevel(ai_u[i], 'BIrg')) + " BIrl=" + I2S(GetUnitAbilityLevel(ai_u[i], 'BIrl')) + " BIrm=" + I2S(GetUnitAbilityLevel(ai_u[i], 'BIrm')))
            endif
            set i = i + 1
        endloop
    endif
    if ai_tick == 70 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("area-items.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function AI_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function AI_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call AI_Ring(0, 'sreg', -2600.0, -2400.0, 600.0)
    call AI_Ring(1, 'sres', 0.0, -2400.0, 600.0)
    call AI_Ring(2, 'shas', 2600.0, -2400.0, 600.0)
    call AI_Ring(3, 'rsps', 0.0, 2200.0, 1400.0)
    call AI_Ring(4, 'srrc', -2600.0, 300.0, 900.0)
    call TimerStart(CreateTimer(), 0.1, true, function AI_Tick)
endfunction
