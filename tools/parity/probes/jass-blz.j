//===========================================================================
// PROBE (JASS discovery): the Blz natives that 1.29.2's common.j declares, outside the weapon natives other probes
// cover: unit max hit points / mana / armor / collision size, selectable and invulnerable flags, ability mana cost and
// cooldown (table and per unit), ability tooltips / icons / positions with their setters, item description and tooltip
// natives, unit and hero names, special effect position getters and setters, BlzDecPlayerTechResearched, ability hide /
// disable / cooldown end, mouse getters outside their event. Each setter is followed by its getter.
// Groups: g1 units, g2 abilities, g3 items, g4 effects and misc. Values print as "tag value" rows.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-blz.j build/jass/jass-blz
//
// globals
//     unit probe_f = null
//     unit probe_h = null
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_R3 takes real r returns string
    return R2SW(r, 1, 3)
endfunction

function Probe_N takes string s returns string
    if s == null then
        return "<null>"
    endif
    return "[" + s + "]"
endfunction

function Probe_U takes string tag, unit u returns nothing
    call Probe_P(tag + " life=" + Probe_R3(GetUnitState(u, UNIT_STATE_LIFE)) + "/" + I2S(BlzGetUnitMaxHP(u)) + " mana=" + Probe_R3(GetUnitState(u, UNIT_STATE_MANA)) + "/" + I2S(BlzGetUnitMaxMana(u)) + " armor=" + Probe_R3(BlzGetUnitArmor(u)) + " coll=" + Probe_R3(BlzGetUnitCollisionSize(u)))
endfunction

function Probe_Units takes nothing returns nothing
    local unit w = CreateUnit(Player(1), 'hhou', 1500.0, -3000.0, 0.0)
    local unit a = CreateUnit(Player(1), 'hgry', 1700.0, -3000.0, 0.0)
    local unit l = CreateUnit(Player(1), 'hfoo', 1900.0, -3000.0, 0.0)
    call Probe_P("units begin")
    call UnitAddAbility(l, 'Aloc')
    call Probe_U("foot", probe_f)
    call Probe_U("hero", probe_h)
    call Probe_U("farm", w)
    call Probe_U("gryphon", a)
    call Probe_P("invulnerable foot=" + Probe_B(BlzIsUnitInvulnerable(probe_f)))
    call SetUnitInvulnerable(probe_f, true)
    call Probe_P("invulnerable after set=" + Probe_B(BlzIsUnitInvulnerable(probe_f)))
    call SetUnitInvulnerable(probe_f, false)
    call SetUnitState(probe_f, UNIT_STATE_LIFE, 210.0)
    call BlzSetUnitMaxHP(probe_f, 500)
    call Probe_U("foot BlzSetUnitMaxHP 500 (life was 210)", probe_f)
    call BlzSetUnitMaxHP(probe_f, 100)
    call Probe_U("foot BlzSetUnitMaxHP 100", probe_f)
    call BlzSetUnitMaxHP(probe_f, 420)
    call Probe_U("foot BlzSetUnitMaxHP 420", probe_f)
    call BlzSetUnitMaxHP(probe_f, 0)
    call Probe_U("foot BlzSetUnitMaxHP 0", probe_f)
    call BlzSetUnitMaxHP(probe_f, -50)
    call Probe_U("foot BlzSetUnitMaxHP -50", probe_f)
    call BlzSetUnitMaxHP(probe_f, 420)
    call SetUnitState(probe_f, UNIT_STATE_LIFE, 420.0)
    call BlzSetUnitMaxMana(probe_f, 100)
    call Probe_U("foot BlzSetUnitMaxMana 100", probe_f)
    call SetUnitState(probe_f, UNIT_STATE_MANA, 80.0)
    call Probe_U("foot mana 80", probe_f)
    call BlzSetUnitMaxMana(probe_f, 50)
    call Probe_U("foot BlzSetUnitMaxMana 50", probe_f)
    call BlzSetUnitMaxMana(probe_f, 0)
    call Probe_U("foot BlzSetUnitMaxMana 0", probe_f)
    call SetUnitState(probe_h, UNIT_STATE_MANA, 100.0)
    call BlzSetUnitMaxMana(probe_h, 400)
    call Probe_U("hero BlzSetUnitMaxMana 400 (mana was 100)", probe_h)
    call BlzSetUnitArmor(probe_f, 10.0)
    call Probe_U("foot BlzSetUnitArmor 10", probe_f)
    call BlzSetUnitArmor(probe_f, -5.0)
    call Probe_U("foot BlzSetUnitArmor -5", probe_f)
    call BlzSetUnitArmor(probe_f, 2.0)
    call Probe_U("foot BlzSetUnitArmor 2", probe_f)
    call Probe_P("name foot=" + Probe_N(GetUnitName(probe_f)) + " hero=" + Probe_N(GetUnitName(probe_h)) + " proper=" + Probe_N(GetHeroProperName(probe_h)))
    call BlzSetUnitName(probe_f, "Renamed")
    call BlzSetHeroProperName(probe_h, "Bob")
    call Probe_P("name after set foot=" + Probe_N(GetUnitName(probe_f)) + " hero=" + Probe_N(GetUnitName(probe_h)) + " proper=" + Probe_N(GetHeroProperName(probe_h)))
    call BlzSetUnitName(probe_f, "")
    call Probe_P("name after empty set foot=" + Probe_N(GetUnitName(probe_f)))
    call BlzSetUnitName(probe_f, null)
    call Probe_P("name after null set foot=" + Probe_N(GetUnitName(probe_f)))
    call Probe_P("units end")
endfunction

function Probe_Abil takes nothing returns nothing
    call Probe_P("abil begin")
    call UnitAddAbility(probe_h, 'AHbz')
    call Probe_P("table manacost AHbz 1,2,3=" + I2S(BlzGetAbilityManaCost('AHbz', 1)) + "," + I2S(BlzGetAbilityManaCost('AHbz', 2)) + "," + I2S(BlzGetAbilityManaCost('AHbz', 3)) + " lvl0=" + I2S(BlzGetAbilityManaCost('AHbz', 0)) + " lvl9=" + I2S(BlzGetAbilityManaCost('AHbz', 9)) + " bad=" + I2S(BlzGetAbilityManaCost('XXXX', 1)))
    call Probe_P("table cooldown AHbz 1,2,3=" + Probe_R3(BlzGetAbilityCooldown('AHbz', 1)) + "," + Probe_R3(BlzGetAbilityCooldown('AHbz', 2)) + "," + Probe_R3(BlzGetAbilityCooldown('AHbz', 3)) + " lvl0=" + Probe_R3(BlzGetAbilityCooldown('AHbz', 0)) + " bad=" + Probe_R3(BlzGetAbilityCooldown('XXXX', 1)))
    call Probe_P("table AHhb=" + I2S(BlzGetAbilityManaCost('AHhb', 1)) + " cd=" + Probe_R3(BlzGetAbilityCooldown('AHhb', 1)) + " AHtc=" + I2S(BlzGetAbilityManaCost('AHtc', 1)) + " cd=" + Probe_R3(BlzGetAbilityCooldown('AHtc', 1)))
    call Probe_P("unit manacost AHbz lvl1=" + I2S(BlzGetUnitAbilityManaCost(probe_h, 'AHbz', 1)) + " lvl2=" + I2S(BlzGetUnitAbilityManaCost(probe_h, 'AHbz', 2)) + " unit lacking=" + I2S(BlzGetUnitAbilityManaCost(probe_f, 'AHbz', 1)))
    call Probe_P("unit cooldown AHbz lvl1=" + Probe_R3(BlzGetUnitAbilityCooldown(probe_h, 'AHbz', 1)) + " remaining=" + Probe_R3(BlzGetUnitAbilityCooldownRemaining(probe_h, 'AHbz')) + " lacking=" + Probe_R3(BlzGetUnitAbilityCooldown(probe_f, 'AHbz', 1)))
    call BlzSetUnitAbilityManaCost(probe_h, 'AHbz', 1, 7)
    call BlzSetUnitAbilityCooldown(probe_h, 'AHbz', 1, 3.5)
    call Probe_P("after set unit manacost=" + I2S(BlzGetUnitAbilityManaCost(probe_h, 'AHbz', 1)) + " table=" + I2S(BlzGetAbilityManaCost('AHbz', 1)) + " unit cooldown=" + Probe_R3(BlzGetUnitAbilityCooldown(probe_h, 'AHbz', 1)) + " table=" + Probe_R3(BlzGetAbilityCooldown('AHbz', 1)))
    call BlzSetUnitAbilityCooldown(probe_h, 'AHbz', 1, -1.0)
    call Probe_P("cooldown set -1 -> " + Probe_R3(BlzGetUnitAbilityCooldown(probe_h, 'AHbz', 1)))
    call BlzEndUnitAbilityCooldown(probe_h, 'AHbz')
    call Probe_P("end cooldown remaining=" + Probe_R3(BlzGetUnitAbilityCooldownRemaining(probe_h, 'AHbz')))
    call Probe_P("tooltip AHbz 1=" + Probe_N(BlzGetAbilityTooltip('AHbz', 1)) + " 0=" + Probe_N(BlzGetAbilityTooltip('AHbz', 0)) + " 2=" + Probe_N(BlzGetAbilityTooltip('AHbz', 2)) + " bad=" + Probe_N(BlzGetAbilityTooltip('XXXX', 1)))
    call Probe_P("ext AHbz 1=" + Probe_N(BlzGetAbilityExtendedTooltip('AHbz', 1)))
    call Probe_P("activated AHbz 1=" + Probe_N(BlzGetAbilityActivatedTooltip('AHbz', 1)) + " ext=" + Probe_N(BlzGetAbilityActivatedExtendedTooltip('AHbz', 1)))
    call Probe_P("research AHbz 1=" + Probe_N(BlzGetAbilityResearchTooltip('AHbz', 1)) + " ext=" + Probe_N(BlzGetAbilityResearchExtendedTooltip('AHbz', 1)))
    call BlzSetAbilityTooltip('AHbz', "Tip1", 1)
    call BlzSetAbilityExtendedTooltip('AHbz', "Ext1", 1)
    call Probe_P("after set tooltip 1=" + Probe_N(BlzGetAbilityTooltip('AHbz', 1)) + " lvl2=" + Probe_N(BlzGetAbilityTooltip('AHbz', 2)) + " ext=" + Probe_N(BlzGetAbilityExtendedTooltip('AHbz', 1)))
    call BlzSetAbilityTooltip('AHbz', "", 1)
    call Probe_P("empty tooltip set=" + Probe_N(BlzGetAbilityTooltip('AHbz', 1)))
    call BlzSetAbilityTooltip('AHbz', "Lvl3", 3)
    call Probe_P("tooltip lvl3 set=" + Probe_N(BlzGetAbilityTooltip('AHbz', 3)) + " lvl1=" + Probe_N(BlzGetAbilityTooltip('AHbz', 1)))
    call BlzUnitHideAbility(probe_h, 'AHbz', true)
    call Probe_P("after hide level=" + I2S(GetUnitAbilityLevel(probe_h, 'AHbz')))
    call BlzUnitHideAbility(probe_h, 'AHbz', false)
    call BlzUnitDisableAbility(probe_h, 'AHbz', true, false)
    call Probe_P("after disable level=" + I2S(GetUnitAbilityLevel(probe_h, 'AHbz')))
    call BlzUnitDisableAbility(probe_h, 'AHbz', false, false)
    call SetPlayerTechResearched(Player(0), 'Rhme', 3)
    call BlzDecPlayerTechResearched(Player(0), 'Rhme', 2)
    call Probe_P("dec research 3-2=" + I2S(GetPlayerTechCount(Player(0), 'Rhme', true)))
    call BlzDecPlayerTechResearched(Player(0), 'Rhme', 5)
    call Probe_P("dec research below 0=" + I2S(GetPlayerTechCount(Player(0), 'Rhme', true)))
    call BlzDecPlayerTechResearched(Player(0), 'Rhme', -2)
    call Probe_P("dec research -2=" + I2S(GetPlayerTechCount(Player(0), 'Rhme', true)))
    call Probe_P("abil end")
endfunction

function Probe_Items takes nothing returns nothing
    local item it = CreateItem('ratc', 0.0, 0.0)
    local item no = CreateItem('XXXX', 0.0, 0.0)
    call Probe_P("items begin")
    call Probe_P("no item null=" + Probe_B(no == null))
    call Probe_P("ext=" + Probe_N(BlzGetItemExtendedTooltip(it)) + " name=" + Probe_N(GetItemName(it)))
    call BlzSetItemName(it, "NewName")
    call BlzSetItemExtendedTooltip(it, "NewExt")
    call Probe_P("after set ext=" + Probe_N(BlzGetItemExtendedTooltip(it)) + " name=" + Probe_N(GetItemName(it)))
    call BlzSetItemName(it, "")
    call Probe_P("empty name=" + Probe_N(GetItemName(it)))
    call Probe_P("items end")
endfunction

function Probe_Misc takes nothing returns nothing
    local effect e = AddSpecialEffect("Abilities\\Spells\\Human\\HolyBolt\\HolyBoltSpecialArt.mdl", 100.0, 200.0)
    call Probe_P("misc begin")
    call Probe_P("effect pos=" + Probe_R3(BlzGetLocalSpecialEffectX(e)) + "," + Probe_R3(BlzGetLocalSpecialEffectY(e)) + "," + Probe_R3(BlzGetLocalSpecialEffectZ(e)))
    call BlzSetSpecialEffectX(e, 300.0)
    call BlzSetSpecialEffectY(e, -400.0)
    call BlzSetSpecialEffectZ(e, 50.0)
    call Probe_P("effect set xyz=" + Probe_R3(BlzGetLocalSpecialEffectX(e)) + "," + Probe_R3(BlzGetLocalSpecialEffectY(e)) + "," + Probe_R3(BlzGetLocalSpecialEffectZ(e)))
    call BlzSetSpecialEffectPosition(e, 10.0, 20.0, 30.0)
    call Probe_P("effect set position=" + Probe_R3(BlzGetLocalSpecialEffectX(e)) + "," + Probe_R3(BlzGetLocalSpecialEffectY(e)) + "," + Probe_R3(BlzGetLocalSpecialEffectZ(e)))
    call BlzSetSpecialEffectHeight(e, 90.0)
    call Probe_P("effect set height=" + Probe_R3(BlzGetLocalSpecialEffectZ(e)))
    call DestroyEffect(e)
    call Probe_P("effect destroyed=" + Probe_R3(BlzGetLocalSpecialEffectX(e)) + "," + Probe_R3(BlzGetLocalSpecialEffectY(e)))
    call Probe_P("misc end")
endfunction

function Probe_F1 takes nothing returns nothing
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-blz-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F2 takes nothing returns nothing
    call Probe_P("g2 done S end")
    call PreloadGenEnd("jass-blz-g2.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F3 takes nothing returns nothing
    call Probe_P("g3 done S end")
    call PreloadGenEnd("jass-blz-g3.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_End takes nothing returns nothing
    call Probe_P("done S end")
    call PreloadGenEnd("jass-blz.txt")
endfunction

function Probe_Run takes nothing returns nothing
    set probe_f = CreateUnit(Player(0), 'hfoo', 1000.0, -3000.0, 0.0)
    set probe_h = CreateUnit(Player(0), 'Hamg', 1200.0, -3000.0, 0.0)
    call ExecuteFunc("Probe_Units")
    call Probe_F1()
    call ExecuteFunc("Probe_Abil")
    call Probe_F2()
    call ExecuteFunc("Probe_Items")
    call Probe_F3()
    call ExecuteFunc("Probe_Misc")
    call TimerStart(CreateTimer(), 0.5, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction
