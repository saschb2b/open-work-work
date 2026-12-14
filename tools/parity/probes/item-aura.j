// Item aura and area probe on Lost Temple (neutral hostiles removed), by Player 0's start. A Paladin H carries one
// aura item per 6 s case (none, Ancient Janggo, Lion Horn, Khadgar's Pipe, Warsong Drums, Boots of Speed); a Footman
// F (200 from H) and a Priest P (300 from H, mana 0 at the case start) are measured: getters at +2 s, the distance F
// and H walk from +2 s to +3 s, the life F loses to 100 normal damage at +3.5 s, P's mana gained from +1 to +5 s.
// At 40 s Paladin A uses a Scroll of Mana, at 46 s a Scroll of Healing, with Priests at 560-720 from it.
// Also the Blz weapon getters of F for weapon index 0 and 1.
// globals
//     timer probe_clock = null
//     unit probe_h = null
//     unit probe_f = null
//     unit probe_p = null
//     unit probe_e = null
//     unit probe_a = null
//     unit array probe_r
//     integer array probe_case
//     item probe_it = null
//     integer probe_k = 0
//     integer probe_sub = 0
//     real probe_fx = 0.0
//     real probe_fy = 0.0
//     real probe_hx = 0.0
//     real probe_hy = 0.0
//     real probe_pm = 0.0
//     boolean probe_side = false
// endglobals

function Probe_T takes nothing returns string
    return R2SW(TimerGetElapsed(probe_clock), 1, 2)
endfunction

function Probe_D takes real x, real y, unit u returns string
    return I2S(R2I(SquareRoot((GetUnitX(u) - x) * (GetUnitX(u) - x) + (GetUnitY(u) - y) * (GetUnitY(u) - y))))
endfunction

function Probe_Case takes nothing returns nothing
    local string c = I2S(probe_k)
    local real l
    set probe_sub = probe_sub + 1
    if probe_sub == 1 then
        // +0: swap the item
        if probe_it != null then
            call RemoveItem(probe_it)
            set probe_it = null
        endif
        if probe_case[probe_k] != 0 then
            set probe_it = UnitAddItemById(probe_h, probe_case[probe_k])
        endif
        call SetUnitState(probe_p, UNIT_STATE_MANA, 0.0)
        call TimerStart(GetExpiredTimer(), 1.0, false, function Probe_Case)
    elseif probe_sub == 2 then
        // +1
        set probe_pm = GetUnitState(probe_p, UNIT_STATE_MANA)
        call TimerStart(GetExpiredTimer(), 1.0, false, function Probe_Case)
    elseif probe_sub == 3 then
        // +2
        call Preload("PROBE a " + c + " " + Probe_T() + " F ms=" + I2S(R2I(GetUnitMoveSpeed(probe_f))) + " armor=" + R2SW(BlzGetUnitArmor(probe_f), 1, 2) + " H ms=" + I2S(R2I(GetUnitMoveSpeed(probe_h))) + " armor=" + R2SW(BlzGetUnitArmor(probe_h), 1, 2))
        set probe_fx = GetUnitX(probe_f)
        set probe_fy = GetUnitY(probe_f)
        set probe_hx = GetUnitX(probe_h)
        set probe_hy = GetUnitY(probe_h)
        set probe_side = not probe_side
        if probe_side then
            call IssuePointOrder(probe_f, "move", probe_fx + 600.0, probe_fy)
            call IssuePointOrder(probe_h, "move", probe_hx + 600.0, probe_hy)
        else
            call IssuePointOrder(probe_f, "move", probe_fx - 600.0, probe_fy)
            call IssuePointOrder(probe_h, "move", probe_hx - 600.0, probe_hy)
        endif
        call TimerStart(GetExpiredTimer(), 1.0, false, function Probe_Case)
    elseif probe_sub == 4 then
        // +3
        call Preload("PROBE a " + c + " " + Probe_T() + " walk F=" + Probe_D(probe_fx, probe_fy, probe_f) + " H=" + Probe_D(probe_hx, probe_hy, probe_h))
        call TimerStart(GetExpiredTimer(), 0.5, false, function Probe_Case)
    elseif probe_sub == 5 then
        // +3.5
        call IssueImmediateOrder(probe_f, "stop")
        call IssueImmediateOrder(probe_h, "stop")
        set l = GetUnitState(probe_f, UNIT_STATE_LIFE)
        call UnitDamageTarget(probe_e, probe_f, 100.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        call Preload("PROBE a " + c + " " + Probe_T() + " hit F lost=" + R2SW(l - GetUnitState(probe_f, UNIT_STATE_LIFE), 1, 2))
        call SetUnitState(probe_f, UNIT_STATE_LIFE, l)
        call TimerStart(GetExpiredTimer(), 1.5, false, function Probe_Case)
    else
        // +5
        call Preload("PROBE a " + c + " " + Probe_T() + " P mana=" + R2SW(GetUnitState(probe_p, UNIT_STATE_MANA) - probe_pm, 1, 2) + " dist=" + Probe_D(GetUnitX(probe_h), GetUnitY(probe_h), probe_p) + "/" + Probe_D(GetUnitX(probe_h), GetUnitY(probe_h), probe_f))
        set probe_sub = 0
        set probe_k = probe_k + 1
        if probe_case[probe_k] == -1 then
            call DestroyTimer(GetExpiredTimer())
        else
            call TimerStart(GetExpiredTimer(), 1.0, false, function Probe_Case)
        endif
    endif
endfunction

function Probe_Ring takes boolean heal returns nothing
    local integer k = 0
    loop
        exitwhen k > 6
        call Preload("PROBE r " + Probe_T() + " " + I2S(k) + " d=" + Probe_D(GetUnitX(probe_a), GetUnitY(probe_a), probe_r[k]) + " life=" + I2S(R2I(GetUnitState(probe_r[k], UNIT_STATE_LIFE))) + " mana=" + I2S(R2I(GetUnitState(probe_r[k], UNIT_STATE_MANA))))
        if heal then
            call SetUnitState(probe_r[k], UNIT_STATE_LIFE, 50.0)
            call SetUnitState(probe_r[k], UNIT_STATE_MANA, 0.0)
        endif
        set k = k + 1
    endloop
endfunction

function Probe_Area takes nothing returns nothing
    set probe_sub = probe_sub + 1
    if probe_sub == 1 then
        call Probe_Ring(true)
        call Preload("PROBE r " + Probe_T() + " sman ret=" + I2S(IntegerTertiaryOp(UnitUseItem(probe_a, UnitItemInSlot(probe_a, 0)), 1, 0)))
        call TimerStart(GetExpiredTimer(), 1.0, false, function Probe_Area)
    elseif probe_sub == 2 then
        call Probe_Ring(true)
        call Preload("PROBE r " + Probe_T() + " shea ret=" + I2S(IntegerTertiaryOp(UnitUseItem(probe_a, UnitItemInSlot(probe_a, 1)), 1, 0)))
        call TimerStart(GetExpiredTimer(), 1.0, false, function Probe_Area)
    else
        call Probe_Ring(false)
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-aura.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer k = 0
    local real ang
    local real d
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
    set probe_h = CreateUnit(Player(0), 'Hpal', 1000.0, -6200.0, 270.0)
    set probe_f = CreateUnit(Player(0), 'hfoo', 1200.0, -6200.0, 270.0)
    set probe_p = CreateUnit(Player(0), 'hmpr', 1000.0, -5900.0, 270.0)
    set probe_e = CreateUnit(Player(1), 'hfoo', 3000.0, -6800.0, 270.0)
    call Preload("PROBE w F cd0=" + R2SW(BlzGetUnitAttackCooldown(probe_f, 0), 1, 3) + " cd1=" + R2SW(BlzGetUnitAttackCooldown(probe_f, 1), 1, 3) + " dmg0=" + I2S(BlzGetUnitBaseDamage(probe_f, 0)) + " dmg1=" + I2S(BlzGetUnitBaseDamage(probe_f, 1)) + " dice0=" + I2S(BlzGetUnitDiceNumber(probe_f, 0)) + "x" + I2S(BlzGetUnitDiceSides(probe_f, 0)) + " dice1=" + I2S(BlzGetUnitDiceNumber(probe_f, 1)) + "x" + I2S(BlzGetUnitDiceSides(probe_f, 1)))
    set probe_case[0] = 0
    set probe_case[1] = 'ajen'
    set probe_case[2] = 'lhst'
    set probe_case[3] = 'kpin'
    set probe_case[4] = 'ward'
    set probe_case[5] = 'bspd'
    set probe_case[6] = -1
    set probe_a = CreateUnit(Player(0), 'Hpal', -6000.0, -2200.0, 270.0)
    call UnitAddItemById(probe_a, 'sman')
    call UnitAddItemById(probe_a, 'shea')
    loop
        exitwhen k > 6
        set ang = 0.9 * k
        set d = 560.0 + 25.0 * k
        if k == 6 then
            set d = 720.0
        endif
        set probe_r[k] = CreateUnit(Player(0), 'hmpr', GetUnitX(probe_a) + d * Cos(ang), GetUnitY(probe_a) + d * Sin(ang), 270.0)
        set k = k + 1
    endloop
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 2.0, false, function Probe_Case)
    call TimerStart(CreateTimer(), 40.0, false, function Probe_Area)
endfunction
