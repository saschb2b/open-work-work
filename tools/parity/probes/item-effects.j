// Item probe: what each player item does to a level 1 Paladin. Each case gets its own Paladin (Player 0) in a grid
// near Player 0's start on Lost Temple, neutral hostiles removed. Permanent items are added at 1 s; usable items are
// used at 2 s by UnitUseItem on a Paladin set to 100 life and 0 mana, then used again at 2.5 s (cooldown, charges).
// Rows "s <case> <t> str agi int life/max mana/max armor ms cd dmg charges has inv xp lvl" at 0.5 s (bare), 1.5 s
// (carrying), 2.4, 3, 6, 12 and 30 s.
// globals
//     timer probe_clock = null
//     unit array probe_u
//     item array probe_it
//     integer array probe_id
//     boolean array probe_use
//     integer probe_n = 0
//     integer probe_step = 0
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_Stat takes integer n returns nothing
    local unit u = probe_u[n]
    call Preload("PROBE s " + UnitId2String(probe_id[n]) + "#" + I2S(n) + " " + Probe_T() + " str=" + I2S(GetHeroStr(u, true)) + " agi=" + I2S(GetHeroAgi(u, true)) + " int=" + I2S(GetHeroInt(u, true)) + " life=" + I2S(R2I(GetUnitState(u, UNIT_STATE_LIFE))) + "/" + I2S(R2I(GetUnitState(u, UNIT_STATE_MAX_LIFE))) + " mana=" + I2S(R2I(GetUnitState(u, UNIT_STATE_MANA))) + "/" + I2S(R2I(GetUnitState(u, UNIT_STATE_MAX_MANA))) + " armor=" + R2SW(BlzGetUnitArmor(u), 1, 2) + " ms=" + I2S(R2I(GetUnitMoveSpeed(u))) + " cd=" + R2SW(BlzGetUnitAttackCooldown(u, 0), 1, 3) + " dmg=" + I2S(BlzGetUnitBaseDamage(u, 0)) + " ch=" + I2S(GetItemCharges(probe_it[n])) + " has=" + Probe_B(UnitHasItem(u, probe_it[n])) + " inv=" + I2S(UnitInventoryCount(u)) + " xp=" + I2S(GetHeroXP(u)) + " lvl=" + I2S(GetHeroLevel(u)) + " invul=" + Probe_B(BlzIsUnitInvulnerable(u)) + " alive=" + Probe_B(GetWidgetLife(u) > 0.405))
    set u = null
endfunction

function Probe_All takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n >= probe_n
        call Probe_Stat(n)
        set n = n + 1
    endloop
endfunction

function Probe_Case takes integer id, boolean use returns nothing
    local integer n = probe_n
    set probe_id[n] = id
    set probe_use[n] = use
    set probe_u[n] = CreateUnit(Player(0), 'Hpal', 200.0 + 160.0 * ModuloInteger(n, 10), -5800.0 - 200.0 * (n / 10), 270.0)
    set probe_n = n + 1
endfunction

function Probe_Step takes nothing returns nothing
    local integer n = 0
    set probe_step = probe_step + 1
    if probe_step == 1 then
        // 0.5 s: bare
        call Probe_All()
        call TimerStart(GetExpiredTimer(), 0.5, false, function Probe_Step)
    elseif probe_step == 2 then
        // 1 s: add items
        loop
            exitwhen n >= probe_n
            set probe_it[n] = UnitAddItemById(probe_u[n], probe_id[n])
            set n = n + 1
        endloop
        call TimerStart(GetExpiredTimer(), 0.5, false, function Probe_Step)
    elseif probe_step == 3 then
        // 1.5 s: carrying; hurt the users
        call Probe_All()
        loop
            exitwhen n >= probe_n
            if probe_use[n] then
                call SetUnitState(probe_u[n], UNIT_STATE_LIFE, 100.0)
                call SetUnitState(probe_u[n], UNIT_STATE_MANA, 0.0)
            endif
            set n = n + 1
        endloop
        call TimerStart(GetExpiredTimer(), 0.5, false, function Probe_Step)
    elseif probe_step == 4 or probe_step == 6 then
        // 2 s and 2.5 s: use
        loop
            exitwhen n >= probe_n
            if probe_use[n] then
                call Preload("PROBE u " + UnitId2String(probe_id[n]) + "#" + I2S(n) + " " + Probe_T() + " ret=" + Probe_B(UnitUseItem(probe_u[n], probe_it[n])))
            endif
            set n = n + 1
        endloop
        call TimerStart(GetExpiredTimer(), 0.4, false, function Probe_Step)
    elseif probe_step == 5 then
        call Probe_All()
        call TimerStart(GetExpiredTimer(), 0.1, false, function Probe_Step)
    elseif probe_step == 7 then
        call Probe_All()
        call TimerStart(GetExpiredTimer(), 3.1, false, function Probe_Step)
    elseif probe_step == 8 then
        call Probe_All()
        call TimerStart(GetExpiredTimer(), 6.0, false, function Probe_Step)
    elseif probe_step == 9 then
        call Probe_All()
        call TimerStart(GetExpiredTimer(), 18.0, false, function Probe_Step)
    else
        call Probe_All()
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-effects.txt")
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
    call DestroyGroup(g)
    // permanent
    call Probe_Case('rst1', false)
    call Probe_Case('rag1', false)
    call Probe_Case('rin1', false)
    call Probe_Case('cnob', false)
    call Probe_Case('bgst', false)
    call Probe_Case('belv', false)
    call Probe_Case('ciri', false)
    call Probe_Case('hval', false)
    call Probe_Case('rde1', false)
    call Probe_Case('rde4', false)
    call Probe_Case('prvt', false)
    call Probe_Case('rhth', false)
    call Probe_Case('penr', false)
    call Probe_Case('pmna', false)
    call Probe_Case('bspd', false)
    call Probe_Case('gcel', false)
    call Probe_Case('ratc', false)
    call Probe_Case('rat6', false)
    call Probe_Case('rlif', false)
    call Probe_Case('rwiz', false)
    call Probe_Case('ckng', false)
    call Probe_Case('ram3', false)
    call Probe_Case('ajen', false)
    call Probe_Case('lhst', false)
    call Probe_Case('brac', false)
    call Probe_Case('evtl', false)
    call Probe_Case('ward', false)
    call Probe_Case('kpin', false)
    call Probe_Case('clsd', false)
    call Probe_Case('sksh', false)
    // usable
    call Probe_Case('phea', true)
    call Probe_Case('pghe', true)
    call Probe_Case('pman', true)
    call Probe_Case('pgma', true)
    call Probe_Case('hslv', true)
    call Probe_Case('pres', true)
    call Probe_Case('rej1', true)
    call Probe_Case('rej3', true)
    call Probe_Case('shea', true)
    call Probe_Case('sman', true)
    call Probe_Case('sres', true)
    call Probe_Case('spro', true)
    call Probe_Case('pnvl', true)
    call Probe_Case('pnvu', true)
    call Probe_Case('pdiv', true)
    call Probe_Case('pspd', true)
    call Probe_Case('shas', true)
    call Probe_Case('tstr', true)
    call Probe_Case('tst2', true)
    call Probe_Case('tdex', true)
    call Probe_Case('tint', true)
    call Probe_Case('tpow', true)
    call Probe_Case('manh', true)
    call Probe_Case('texp', true)
    call Probe_Case('tkno', true)
    call Probe_Case('tgxp', true)
    call Probe_Case('hlst', true)
    call Probe_Case('mnst', true)
    call Probe_Case('moon', true)
    call Probe_Case('pinv', true)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Step)
endfunction
