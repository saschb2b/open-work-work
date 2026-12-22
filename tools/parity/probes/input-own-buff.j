// SCENE for input-probe.py (#3315): the button of a spell while the caster is under its own buff. Chat line sN makes one
// unit, gives it the spell's order and selects it. 2 s later its cooldown is reset and its mana filled; the script takes
// a picture after 5 s, and after 7 s the same order is given again.
// Rows: order and what each order call returned, with the unit's order and its mana after it; item likewise.
//   s1 Blademaster windwalk, s2 a Sorceress with the creeps' Wind Walk (ANwk), s3 Paladin divineshield, s4 Mountain
//   King avatar, s5 Berserker berserk, s6 Druid of the Claw roar, s7 Blademaster mirrorimage, s8 Alchemist
//   chemicalrage, s9 Demon Hunter metamorphosis, s10 Crypt Lord locustswarm, s11 Blademaster whirlwind (Bladestorm)
//   s12 a Sorceress with the creeps' Divine Shield (ACds, 10 s; another picture after it), s13 one with ANav (avatar)
//   s14 a Paladin that uses the first of two Potions of Divinity; after 7 s the order divineshield, then the second
// globals
//     integer array ob_id
//     string array ob_order
//     integer array ob_skill
//     integer ob_n = 0
//     unit ob_u = null
//     item ob_first = null
//     item ob_second = null
//     timer ob_wait = null
//     real ob_x = 0.0
//     real ob_y = 0.0
// endglobals

function OB_Add takes integer id, string order, integer skill returns nothing
    set ob_n = ob_n + 1
    set ob_id[ob_n] = id
    set ob_order[ob_n] = order
    set ob_skill[ob_n] = skill
endfunction

function OB_Said takes string s, boolean b returns nothing
    if b then
        set s = s + " true"
    else
        set s = s + " false"
    endif
    call IP_Row(s + " now " + I2S(GetUnitCurrentOrder(ob_u)) + " mana " + I2S(R2I(GetUnitState(ob_u, UNIT_STATE_MANA) / 10.0) * 10))
endfunction

function OB_Order takes nothing returns nothing
    call OB_Said("order " + ob_order[ip_stage], IssueImmediateOrder(ob_u, ob_order[ip_stage]))
endfunction

function OB_Again takes nothing returns nothing
    call OB_Order()
    if ip_stage == 14 then
        call OB_Said("item 2", UnitUseItem(ob_u, ob_second))
    endif
endfunction

function OB_Ready takes nothing returns nothing
    call UnitResetCooldown(ob_u)
    call SetUnitState(ob_u, UNIT_STATE_MANA, GetUnitState(ob_u, UNIT_STATE_MAX_MANA))
    call TimerStart(ob_wait, 5.0, false, function OB_Again)
endfunction

function Scene_Stage takes nothing returns nothing
    set ob_u = IP_Make(Player(0), ob_id[ip_stage], ob_x, ob_y, "u" + I2S(ip_stage))
    if IsUnitType(ob_u, UNIT_TYPE_HERO) then
        call SetHeroLevel(ob_u, 10, false)
        call SelectHeroSkill(ob_u, ob_skill[ip_stage])
    elseif ob_skill[ip_stage] != 0 then
        call UnitAddAbility(ob_u, ob_skill[ip_stage])
    endif
    call SetUnitState(ob_u, UNIT_STATE_MANA, GetUnitState(ob_u, UNIT_STATE_MAX_MANA))
    if ip_stage == 14 then
        set ob_first = UnitAddItemById(ob_u, 'pdiv')
        set ob_second = UnitAddItemById(ob_u, 'pdiv')
        call OB_Said("item 1", UnitUseItem(ob_u, ob_first))
    else
        call OB_Order()
    endif
    call SelectUnit(ob_u, true)
    call SetCameraPosition(ob_x, ob_y)
    call TimerStart(ob_wait, 2.0, false, function OB_Ready)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ob_wait = CreateTimer()
    set ob_x = GetStartLocationX(0)
    set ob_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Robk', 1)
    call OB_Add('Obla', "windwalk", 'AOwk')
    call OB_Add('hsor', "windwalk", 'ANwk')
    call OB_Add('Hpal', "divineshield", 'AHds')
    call OB_Add('Hmkg', "avatar", 'AHav')
    call OB_Add('otbk', "berserk", 0)
    call OB_Add('edoc', "roar", 0)
    call OB_Add('Obla', "mirrorimage", 'AOmi')
    call OB_Add('Nalc', "chemicalrage", 'ANcr')
    call OB_Add('Edem', "metamorphosis", 'AEme')
    call OB_Add('Ucrl', "locustswarm", 'AUls')
    call OB_Add('Obla', "whirlwind", 'AOww')
    call OB_Add('hsor', "divineshield", 'ACds')
    call OB_Add('hsor', "avatar", 'ANav')
    call OB_Add('Hpal', "divineshield", 'AHds')
    call SetCameraPosition(ob_x, ob_y)
    call IP_Begin(900.0)
endfunction
