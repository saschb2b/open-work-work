// PROBE (#3315): how long 1.29.2 refuses a spell that is on. input-own-buff.j had Wind Walk, Divine Shield, Avatar and
// Chemical Rage refused and dark. Here the buff is taken away early, a second ability of the same kind is there, or a
// potion gave the shield. Every unit casts at 0.1 s. Cooldowns are reset every 0.1 s, after the orders of that moment: an
// order in the same moment as UnitResetCooldown is refused. Mana is filled ahead of each order.
// Rows: the case, the second, the step with its answer, then mana spent by it, life and most life, the level of the
// buff, the move speed.
//   walk, shield, avatar, rage, creepshield (ACds), garithos (ANav): the order at 1 s, the buff removed at 2 s, the
//     order at 2.2 and 2.7 s; the shielded Paladin takes 100 damage at 2.1 s
//   rage-own, shield-own: the order shortly before and after the spell's own end
//   walks: a Blademaster with AOwk and ANwk; shields: a Paladin with AHds and ACds; the order at 1 and 2 s
//   potion: a Paladin's own shield (15 s), a Potion of Divinity (25 s) at 1 s, the order at 2 s and at 16 s
//   charges: a Potion of Divinity with 3 charges, used at 0.1 and 1 s
//   broken: a Blademaster that attacks a Footman at 1 s, the order at 4 s
//   revived: a Paladin killed at 2 s and revived at 3 s, the order at 4 s
//   shield-potion, potion-shield: the one at 0.1 s and the other at 2 s, no cooldown reset
// Run: tools/oww.py parity own-buff-recast --ensure --timeout 300
//
// globals
//     timer obr_clock = null
//     unit array obr_u
//     string array obr_name
//     string array obr_order
//     integer array obr_buff
//     item array obr_item
//     unit obr_foe = null
//     integer obr_n = 0
//     integer obr_step = 0
//     real obr_x = 0.0
//     real obr_y = 0.0
// endglobals

function OBR_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function OBR_Unit takes string name, integer id, string order, integer abil, integer buff returns nothing
    local unit u = CreateUnit(Player(0), id, obr_x + 250.0 * ModuloInteger(obr_n, 5), obr_y + 250.0 * (obr_n / 5), 270.0)
    set obr_u[obr_n] = u
    set obr_name[obr_n] = name
    set obr_order[obr_n] = order
    set obr_buff[obr_n] = buff
    set obr_n = obr_n + 1
    if IsUnitType(u, UNIT_TYPE_HERO) then
        call SetHeroLevel(u, 10, false)
        call SelectHeroSkill(u, abil)
    else
        call UnitAddAbility(u, abil)
    endif
endfunction

function OBR_Row takes integer i, string what, boolean said returns nothing
    local string s = "PROBE " + obr_name[i] + " " + R2SW(TimerGetElapsed(obr_clock), 1, 1) + " " + what
    if said then
        set s = s + " true"
    else
        set s = s + " false"
    endif
    set s = s + " mana " + I2S(R2I(GetUnitState(obr_u[i], UNIT_STATE_MAX_MANA) - GetUnitState(obr_u[i], UNIT_STATE_MANA) + 0.5))
    set s = s + " life " + I2S(R2I(GetUnitState(obr_u[i], UNIT_STATE_LIFE) + 0.5)) + "/" + I2S(R2I(GetUnitState(obr_u[i], UNIT_STATE_MAX_LIFE) + 0.5))
    call Preload(s + " buff " + I2S(GetUnitAbilityLevel(obr_u[i], obr_buff[i])) + " speed " + I2S(R2I(GetUnitMoveSpeed(obr_u[i]) + 0.5)))
endfunction

function OBR_Order takes integer i returns nothing
    call SetUnitState(obr_u[i], UNIT_STATE_MANA, GetUnitState(obr_u[i], UNIT_STATE_MAX_MANA))
    call OBR_Row(i, obr_order[i], IssueImmediateOrder(obr_u[i], obr_order[i]))
endfunction

function OBR_Item takes integer i returns nothing
    call SetUnitState(obr_u[i], UNIT_STATE_MANA, GetUnitState(obr_u[i], UNIT_STATE_MAX_MANA))
    call OBR_Row(i, "item", UnitUseItem(obr_u[i], obr_item[i]))
endfunction

function OBR_Orders takes integer first, integer last returns nothing
    loop
        exitwhen first > last
        call OBR_Order(first)
        set first = first + 1
    endloop
endfunction

function OBR_Second takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 6
        call OBR_Row(i, "remove", UnitRemoveAbility(obr_u[i], obr_buff[i]))
        set i = i + 1
    endloop
    call OBR_Orders(8, 10)
    call KillUnit(obr_u[13])
    call OBR_Item(14)
    call OBR_Order(15)
endfunction

function OBR_Reset takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 14
        call UnitResetCooldown(obr_u[i])
        set i = i + 1
    endloop
endfunction

// Every 0.1 s; step 0 is 0.1 s on the clock.
function OBR_Tick takes nothing returns nothing
    if obr_step == 0 then
        call OBR_Orders(0, 10)
        call OBR_Item(11)
        call OBR_Orders(12, 14)
        call OBR_Item(15)
    elseif obr_step == 9 then
        call OBR_Orders(0, 5)
        call OBR_Orders(8, 9)
        call OBR_Item(10)
        call OBR_Item(11)
        call IssueTargetOrder(obr_u[12], "attack", obr_foe)
    elseif obr_step == 19 then
        call OBR_Second()
    elseif obr_step == 20 then
        call OBR_Row(1, "hit", UnitDamageTarget(obr_u[0], obr_u[1], 100.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null))
    elseif obr_step == 21 or obr_step == 26 then
        call OBR_Orders(0, 5)
    elseif obr_step == 29 then
        call OBR_Row(13, "revive", ReviveHero(obr_u[13], obr_x, obr_y + 1000.0, false))
    elseif obr_step == 39 then
        call OBR_Orders(12, 13)
    elseif obr_step == 148 or obr_step == 152 or obr_step == 155 or obr_step == 159 then
        call OBR_Orders(6, 7)
        if obr_step == 159 then
            call OBR_Order(10)
        endif
    elseif obr_step == 165 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("own-buff-recast.txt")
        call PauseTimer(GetExpiredTimer())
    endif
    call OBR_Reset()
    set obr_step = obr_step + 1
endfunction

function OBR_Run takes nothing returns nothing
    set obr_clock = CreateTimer()
    set obr_x = GetStartLocationX(0) - 500.0
    set obr_y = GetStartLocationY(0) - 300.0
    call OBR_Unit("walk", 'Obla', "windwalk", 'AOwk', 'BOwk')
    call OBR_Unit("shield", 'Hpal', "divineshield", 'AHds', 'BHds')
    call OBR_Unit("avatar", 'Hmkg', "avatar", 'AHav', 'BHav')
    call OBR_Unit("rage", 'Nalc', "chemicalrage", 'ANcr', 'BNcr')
    call OBR_Unit("creepshield", 'hsor', "divineshield", 'ACds', 'BHds')
    call OBR_Unit("garithos", 'hsor', "avatar", 'ANav', 'BHav')
    call OBR_Unit("rage-own", 'Nalc', "chemicalrage", 'ANcr', 'BNcr')
    call OBR_Unit("shield-own", 'Hpal', "divineshield", 'AHds', 'BHds')
    call OBR_Unit("walks", 'Obla', "windwalk", 'AOwk', 'BOwk')
    call UnitAddAbility(obr_u[8], 'ANwk')
    call OBR_Unit("shields", 'Hpal', "divineshield", 'AHds', 'BHds')
    call UnitAddAbility(obr_u[9], 'ACds')
    call OBR_Unit("potion", 'Hpal', "divineshield", 'AHds', 'BHds')
    set obr_item[10] = UnitAddItemById(obr_u[10], 'pdiv')
    call OBR_Unit("charges", 'Hpal', "", 'AHds', 'BHds')
    set obr_item[11] = UnitAddItemById(obr_u[11], 'pdiv')
    call SetItemCharges(obr_item[11], 3)
    call OBR_Unit("broken", 'Obla', "windwalk", 'AOwk', 'BOwk')
    set obr_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', GetUnitX(obr_u[12]), GetUnitY(obr_u[12]) - 110.0, 270.0)
    call PauseUnit(obr_foe, true)
    call OBR_Unit("revived", 'Hpal', "divineshield", 'AHds', 'BHds')
    call OBR_Unit("shield-potion", 'Hpal', "divineshield", 'AHds', 'BHds')
    set obr_item[14] = UnitAddItemById(obr_u[14], 'pdiv')
    call OBR_Unit("potion-shield", 'Hpal', "divineshield", 'AHds', 'BHds')
    set obr_item[15] = UnitAddItemById(obr_u[15], 'pdiv')
    call TimerStart(obr_clock, 100.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function OBR_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function OBR_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function OBR_Run)
endfunction
