// How long an aura's bonus stays after the aura is gone (#1695). Five pairs on Lost Temple, 2500 apart: a Paladin H
// carrying the Ancient Janggo of Endurance (+10% movement speed) and a Footman F 200 from it. The Janggo of pairs 0, 1
// and 2 is removed (RemoveItem) at 1.0, 1.3 and 1.6 s on the probe's clock; the Footman of pair 3 walks 2000 away from
// 1.0 s, out of the aura's reach, its distance to H in a row each second. Pair 4's Paladin has no item but learns
// Devotion Aura, which UnitRemoveAbility takes at 1.0 s; its Footman's row has buff=<BHad 0/1>. Every 0.1 s to 12 s a
// row "PROBE p<i> t=<s> ms=<GetUnitMoveSpeed> buff=<BOae 0/1>" is written for each Footman whose speed or buff
// changed since its last row: the rows are the times the bonus ends.
// `python3 tools/oww.py parity tools/parity/probes/item-aura-linger.j --record` splices it into (4)LostTemple.w3m.
// globals
//     timer ial_clock = null
//     unit array ial_h
//     unit array ial_f
//     item array ial_it
//     integer array ial_last
//     integer ial_tick = 0
// endglobals

function Ial_T takes nothing returns string
    return R2SW(TimerGetElapsed(ial_clock), 1, 1)
endfunction

function Ial_Tick takes nothing returns nothing
    local integer i = 0
    local integer ms
    local integer b
    set ial_tick = ial_tick + 1
    loop
        exitwhen i > 2
        if ial_tick == 10 + 3 * i then
            call RemoveItem(ial_it[i])
            call Preload("PROBE p" + I2S(i) + " t=" + Ial_T() + " removed")
        endif
        set i = i + 1
    endloop
    if ial_tick == 10 then
        call IssuePointOrder(ial_f[3], "move", GetUnitX(ial_f[3]), GetUnitY(ial_f[3]) + 2000.0)
        call Preload("PROBE p3 t=" + Ial_T() + " walks")
        call UnitRemoveAbility(ial_h[4], 'AHad')
        call Preload("PROBE p4 t=" + Ial_T() + " unlearned")
    endif
    if ModuloInteger(ial_tick, 10) == 0 then
        call Preload("PROBE p3 t=" + Ial_T() + " d=" + I2S(R2I(SquareRoot((GetUnitX(ial_f[3]) - GetUnitX(ial_h[3])) * (GetUnitX(ial_f[3]) - GetUnitX(ial_h[3])) + (GetUnitY(ial_f[3]) - GetUnitY(ial_h[3])) * (GetUnitY(ial_f[3]) - GetUnitY(ial_h[3]))))))
    endif
    set i = 0
    loop
        exitwhen i > 4
        set ms = R2I(GetUnitMoveSpeed(ial_f[i]))
        set b = IntegerTertiaryOp(UnitHasBuffBJ(ial_f[i], 'BOae'), 1, 0)
        if i == 4 then
            set b = IntegerTertiaryOp(UnitHasBuffBJ(ial_f[i], 'BHad'), 1, 0)
        endif
        if ms * 2 + b != ial_last[i] then
            set ial_last[i] = ms * 2 + b
            call Preload("PROBE p" + I2S(i) + " t=" + Ial_T() + " ms=" + I2S(ms) + " buff=" + I2S(b))
        endif
        set i = i + 1
    endloop
    if ial_tick == 120 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-aura-linger.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer i = 0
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
    loop
        exitwhen i > 4
        set ial_h[i] = CreateUnit(Player(0), 'Hpal', -2750.0 + 2500.0 * I2R(ModuloInteger(i, 3)), -6200.0 + 2500.0 * I2R(i / 3), 270.0)
        set ial_f[i] = CreateUnit(Player(0), 'hfoo', GetUnitX(ial_h[i]) + 200.0, GetUnitY(ial_h[i]), 270.0)
        if i < 4 then
            set ial_it[i] = UnitAddItemById(ial_h[i], 'ajen')
        else
            call SelectHeroSkill(ial_h[i], 'AHad')
        endif
        set ial_last[i] = -1
        set i = i + 1
    endloop
    set ial_clock = CreateTimer()
    call TimerStart(ial_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function Ial_Tick)
endfunction
