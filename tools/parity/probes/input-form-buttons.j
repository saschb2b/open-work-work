// SCENE for input-probe.py (#3313): the button of a form in the other form. Chat line sN makes one unit, orders it into
// its form at once and selects it; the script takes the card 6 s later with the pointer on the form's cell, clicks there
// and takes the card again 4 s after that.
// Rows: order and what the order call returned, "now" with the unit's name 5 s after the order, "then" 9 s after it.
//   s1 Druid of the Claw bearform, s2 Gargoyle stoneform, s3 Demon Hunter metamorphosis, s4 Alchemist chemicalrage,
//   s5 Obsidian Statue sphinxform, s6 Medivh ravenform, s7 Druid of the Talon ravenform
//   made in the form: s8 bear, s9 Gargoyle, s10 Destroyer, s11 Storm Crow
//   two of a kind, both selected: s12 Druids of the Claw, s13 bears, s14 statues, s15 Spirit Walkers in the flesh,
//   s16 ethereal ones; refused: s17 a bear and s18 a Storm Crow with 10 mana, s19 a Gargoyle that just left its stone
// "issued" names each order without a target that a unit gets, the click's too, and "both" the two types after it.
// globals
//     integer array fb_id
//     string array fb_order
//     integer array fb_skill
//     integer fb_n = 0
//     unit fb_u = null
//     unit fb_v = null
//     trigger fb_log = null
//     timer fb_wait = null
//     real fb_x = 0.0
//     real fb_y = 0.0
// endglobals

function FB_Add takes integer id, string order, integer skill returns nothing
    set fb_n = fb_n + 1
    set fb_id[fb_n] = id
    set fb_order[fb_n] = order
    set fb_skill[fb_n] = skill
endfunction

function FB_Issued takes nothing returns nothing
    call IP_Row("issued " + OrderId2String(GetIssuedOrderId()) + " to " + GetUnitName(GetTriggerUnit()))
endfunction

function FB_Then takes nothing returns nothing
    call IP_Row("then " + GetUnitName(fb_u) + " " + I2S(GetUnitCurrentOrder(fb_u)))
    if fb_v != null then
        call IP_Row("both " + I2S(GetUnitTypeId(fb_u)) + " " + I2S(GetUnitTypeId(fb_v)))
    endif
endfunction

function FB_Now takes nothing returns nothing
    call IP_Row("now " + GetUnitName(fb_u) + " " + I2S(GetUnitCurrentOrder(fb_u)))
    call TimerStart(fb_wait, 4.0, false, function FB_Then)
endfunction

function Scene_Stage takes nothing returns nothing
    set fb_u = IP_Make(Player(0), fb_id[ip_stage], fb_x, fb_y, "u" + I2S(ip_stage))
    if fb_skill[ip_stage] != 0 then
        call SetHeroLevel(fb_u, 6, false)
        call SelectHeroSkill(fb_u, fb_skill[ip_stage])
    endif
    call SetUnitState(fb_u, UNIT_STATE_MANA, 400.0)
    call SelectUnit(fb_u, true)
    set fb_v = null
    if ip_stage >= 12 and ip_stage <= 16 then
        set fb_v = IP_Make(Player(0), fb_id[ip_stage], fb_x + 200.0, fb_y, "v" + I2S(ip_stage))
        call SetUnitState(fb_v, UNIT_STATE_MANA, 400.0)
        call SelectUnit(fb_v, true)
    endif
    if ip_stage == 17 or ip_stage == 18 then
        call SetUnitState(fb_u, UNIT_STATE_MANA, 10.0)
    endif
    if fb_order[ip_stage] != "" then
        if IssueImmediateOrder(fb_u, fb_order[ip_stage]) then
            call IP_Row("order " + fb_order[ip_stage] + " true")
        else
            call IP_Row("order " + fb_order[ip_stage] + " false")
        endif
    endif
    call SetCameraPosition(fb_x, fb_y)
    call TimerStart(fb_wait, 5.0, false, function FB_Now)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set fb_wait = CreateTimer()
    set fb_x = GetStartLocationX(0)
    set fb_y = GetStartLocationY(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 2000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 2000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Rusp', 1)
    call FB_Add('edoc', "bearform", 0)
    call FB_Add('ugar', "stoneform", 0)
    call FB_Add('Edem', "metamorphosis", 'AEme')
    call FB_Add('Nalc', "chemicalrage", 'ANcr')
    call FB_Add('uobs', "sphinxform", 0)
    call FB_Add('nmed', "ravenform", 0)
    call FB_Add('edot', "ravenform", 0)
    call FB_Add('edcm', "", 0)
    call FB_Add('ugrm', "", 0)
    call FB_Add('ubsp', "", 0)
    call FB_Add('edtm', "", 0)
    call FB_Add('edoc', "", 0)
    call FB_Add('edcm', "", 0)
    call FB_Add('ugrm', "", 0)
    call FB_Add('ospw', "", 0)
    call FB_Add('ospm', "", 0)
    call FB_Add('edcm', "", 0)
    call FB_Add('edtm', "", 0)
    call FB_Add('ugrm', "unstoneform", 0)
    set fb_log = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(fb_log, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(fb_log, function FB_Issued)
    call SetCameraPosition(fb_x, fb_y)
    call IP_Begin(900.0)
endfunction
