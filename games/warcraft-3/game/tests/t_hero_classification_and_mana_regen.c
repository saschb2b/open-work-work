/*
 * t_hero_classification_and_mana_regen.c - regression coverage for #2790 and #2791
 * (measured in retail Warcraft III 1.29.2 via build/probe_hero_ticks.w3x and
 * build/probe_hero_ticks2.w3x; documented in docs/games/warcraft-3/regeneration-auras.md
 * and docs/games/warcraft-3/custom-map-script-contracts.md).
 */
#ifdef BZ_TESTS

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

void G_RunEntities(void);

static void hcmr_step_seconds(float seconds) {
    uint32_t const frames = (uint32_t)(seconds * 1000.0f / FRAMETIME + 0.5f);
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* Issue #2790: a custom w3u Hero whose starting STR/AGI/INT are all 0 (uppercase
 * rawcode 'H000') is still a Hero in retail 1.29.2: IsUnitType(..., UNIT_TYPE_HERO)
 * is true, periodic wave triggers filtering non-heroes leave it alone, and
 * GetHeroLevel / SetHeroInt / mana scaling work normally. */
TEST(wc3_hero_ticks, zero_stat_custom_hero_is_hero_and_excluded_from_wave_filter) {
    int32_t zero = 0, hp = 100, mp = 200, m0 = 100;
    float regen = 2.0f;
    unitModification_t hero_mods[] = {
        { .modID = MAKEFOURCC('u','s','t','r'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','a','g','i'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','i','n','t'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_int, .data = &hp },
        { .modID = MAKEFOURCC('u','m','p','m'), .type = mod_int, .data = &mp },
        { .modID = MAKEFOURCC('u','m','p','i'), .type = mod_int, .data = &m0 },
        { .modID = MAKEFOURCC('u','m','p','r'), .type = mod_unreal, .data = &regen },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','0'),
          .numbeOfModifications = sizeof(hero_mods) / sizeof(*hero_mods), .modifications = hero_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 1, .userCreatedUnits = custom };
    mapInfo_t const *saved_map = level.mapinfo;
    bool const saved_loaded = game.constants.combatConstantsLoaded;
    float const saved_int_mana = game.constants.intManaBonus;
    bool ok;

    reset_entities();
    setup_test_world();
    game.constants.combatConstantsLoaded = true;
    game.constants.intManaBonus = 15.0f;
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);

    T_ASSERT(G_UnitTypeIsHero(MAKEFOURCC('H','0','0','0')));
    T_ASSERT(!G_UnitTypeIsHero(MAKEFOURCC('L','T','l','t')));

    ok = run_test_jass(
        "globals\n"
        "  unit g_hero = null\n"
        "  unit g_wave = null\n"
        "endglobals\n"
        "function IsWaveUnit takes nothing returns boolean\n"
        "  return not IsUnitType(GetFilterUnit(), UNIT_TYPE_HERO)\n"
        "endfunction\n"
        "function OrderWave takes nothing returns nothing\n"
        "  call IssuePointOrder(GetEnumUnit(), \"attack\", 1200.0, 0.0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  set g_hero = CreateUnit(Player(0), 'H000', 0.0, 0.0, 270.0)\n"
        "  set g_wave = CreateUnit(Player(0), 'hfoo', 200.0, 0.0, 270.0)\n"
        "  call BJassAssert(IsUnitType(g_hero, UNIT_TYPE_HERO), \"H000 is UNIT_TYPE_HERO\")\n"
        "  call BJassAssert(not IsUnitType(g_wave, UNIT_TYPE_HERO), \"hfoo is not UNIT_TYPE_HERO\")\n"
        "  call BJassAssert(GetHeroLevel(g_hero) == 1, \"H000 starts at level 1\")\n"
        "  call BJassAssert(BlzGetUnitMaxMana(g_hero) == 200, \"H000 max mana is 200\")\n"
        "  call SetHeroInt(g_hero, 10, true)\n"
        "  call BJassAssert(GetHeroInt(g_hero, false) == 10, \"SetHeroInt works on 0-stat hero\")\n"
        "  call BJassAssert(BlzGetUnitMaxMana(g_hero) == 350, \"H000 max mana grows to 350\")\n"
        "  call GroupEnumUnitsInRect(g, GetWorldBounds(), Condition(function IsWaveUnit))\n"
        "  call BJassAssert(not IsUnitInGroup(g_hero, g), \"hero excluded from wave group\")\n"
        "  call BJassAssert(IsUnitInGroup(g_wave, g), \"footman included in wave group\")\n"
        "  call ForGroup(g, function OrderWave)\n"
        "  call BJassAssert(GetUnitCurrentOrder(g_hero) == 0, \"hero stays idle\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(g_wave) == OrderId(\"attack\"), \"wave unit attacks\")\n"
        "  call DestroyGroup(g)\n"
        "endfunction\n");

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved_map;
    game.constants.combatConstantsLoaded = saved_loaded;
    game.constants.intManaBonus = saved_int_mana;
    T_ASSERT(ok);
}

/* Issue #2790 root-sweep: IsUnitType and IsUnitIdType weapon predicates (melee/ranged/attacks
 * ground/flying) and ground movement class across foot/amph/no-movetp structures. */
TEST(wc3_hero_ticks, weapon_and_ground_unit_type_predicates_match_retail) {
    int32_t weaps_one = 1, weaps_both = 3, weaps_none = 0, bldg = 1, dmg = 10, dice = 1, sides = 2;
    float range = 400.0f;
    unitModification_t melee_mods[] = {
        { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = &weaps_one },
        { .modID = MAKEFOURCC('u','a','1','t'), .type = mod_string, .data = "normal" },
        { .modID = MAKEFOURCC('u','a','1','w'), .type = mod_weaponType, .data = "normal" },
        { .modID = MAKEFOURCC('u','a','1','g'), .type = mod_targetType, .data = "ground" },
        { .modID = MAKEFOURCC('u','a','1','d'), .type = mod_int, .data = &dice },
    };
    unitModification_t dual_mods[] = {
        { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = &weaps_both },
        { .modID = MAKEFOURCC('u','a','1','t'), .type = mod_string, .data = "normal" },
        { .modID = MAKEFOURCC('u','a','1','w'), .type = mod_weaponType, .data = "normal" },
        { .modID = MAKEFOURCC('u','a','1','g'), .type = mod_targetType, .data = "ground" },
        { .modID = MAKEFOURCC('u','a','1','d'), .type = mod_int, .data = &dice },
        { .modID = MAKEFOURCC('u','a','2','t'), .type = mod_string, .data = "pierce" },
        { .modID = MAKEFOURCC('u','a','2','w'), .type = mod_weaponType, .data = "missile" },
        { .modID = MAKEFOURCC('u','a','2','g'), .type = mod_targetType, .data = "air" },
        { .modID = MAKEFOURCC('u','a','2','b'), .type = mod_int, .data = &dmg },
        { .modID = MAKEFOURCC('u','a','2','d'), .type = mod_int, .data = &dice },
        { .modID = MAKEFOURCC('u','a','2','s'), .type = mod_int, .data = &sides },
        { .modID = MAKEFOURCC('u','a','2','r'), .type = mod_real, .data = &range },
    };
    unitModification_t ranged_mods[] = {
        { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = &weaps_one },
        { .modID = MAKEFOURCC('u','a','1','t'), .type = mod_string, .data = "pierce" },
        { .modID = MAKEFOURCC('u','a','1','w'), .type = mod_weaponType, .data = "missile" },
        { .modID = MAKEFOURCC('u','a','1','g'), .type = mod_targetType, .data = "ground,air" },
        { .modID = MAKEFOURCC('u','a','1','d'), .type = mod_int, .data = &dice },
    };
    unitModification_t unarmed_bldg_mods[] = {
        { .modID = MAKEFOURCC('u','b','d','g'), .type = mod_int, .data = &bldg },
        { .modID = MAKEFOURCC('u','m','v','t'), .type = mod_moveType, .data = "" },
        { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = &weaps_none },
    };
    unitModification_t amph_mods[] = {
        { .modID = MAKEFOURCC('u','m','v','t'), .type = mod_moveType, .data = "amph" },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','0'),
          .numbeOfModifications = sizeof(melee_mods) / sizeof(*melee_mods), .modifications = melee_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','1'),
          .numbeOfModifications = sizeof(dual_mods) / sizeof(*dual_mods), .modifications = dual_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','2'),
          .numbeOfModifications = sizeof(ranged_mods) / sizeof(*ranged_mods), .modifications = ranged_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','5'),
          .numbeOfModifications = sizeof(unarmed_bldg_mods) / sizeof(*unarmed_bldg_mods), .modifications = unarmed_bldg_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','6'),
          .numbeOfModifications = sizeof(amph_mods) / sizeof(*amph_mods), .modifications = amph_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = sizeof(custom) / sizeof(*custom), .userCreatedUnits = custom };
    mapInfo_t const *saved_map = level.mapinfo;
    bool ok;

    reset_entities();
    setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);

    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit foot = CreateUnit(Player(0), 'h000', -200.0, 0.0, 0.0)\n"
        "  local unit dual = CreateUnit(Player(0), 'h001', 0.0, 0.0, 0.0)\n"
        "  local unit rng = CreateUnit(Player(0), 'h002', 200.0, 0.0, 0.0)\n"
        "  local unit bldg = CreateUnit(Player(0), 'h005', 800.0, 0.0, 0.0)\n"
        "  local unit amph = CreateUnit(Player(0), 'h006', 1000.0, 0.0, 0.0)\n"
        "  call BJassAssert(IsUnitType(foot, UNIT_TYPE_MELEE_ATTACKER), \"footman melee\")\n"
        "  call BJassAssert(not IsUnitType(foot, UNIT_TYPE_RANGED_ATTACKER), \"footman not ranged\")\n"
        "  call BJassAssert(IsUnitType(foot, UNIT_TYPE_ATTACKS_GROUND), \"footman attacks ground\")\n"
        "  call BJassAssert(not IsUnitType(foot, UNIT_TYPE_ATTACKS_FLYING), \"footman cannot attack air\")\n"
        "  call BJassAssert(IsUnitType(dual, UNIT_TYPE_MELEE_ATTACKER) and IsUnitType(dual, UNIT_TYPE_RANGED_ATTACKER), \"dual melee+ranged\")\n"
        "  call BJassAssert(IsUnitType(dual, UNIT_TYPE_ATTACKS_GROUND) and IsUnitType(dual, UNIT_TYPE_ATTACKS_FLYING), \"dual ground+air\")\n"
        "  call BJassAssert(IsUnitIdType('h001', UNIT_TYPE_MELEE_ATTACKER) and IsUnitIdType('h001', UNIT_TYPE_RANGED_ATTACKER), \"id dual melee+ranged\")\n"
        "  call BJassAssert(IsUnitIdType('h001', UNIT_TYPE_ATTACKS_GROUND) and IsUnitIdType('h001', UNIT_TYPE_ATTACKS_FLYING), \"id dual ground+air\")\n"
        "  call BJassAssert(not IsUnitType(rng, UNIT_TYPE_MELEE_ATTACKER) and IsUnitType(rng, UNIT_TYPE_RANGED_ATTACKER), \"ranged only\")\n"
        "  call BJassAssert(not IsUnitType(bldg, UNIT_TYPE_MELEE_ATTACKER) and not IsUnitType(bldg, UNIT_TYPE_RANGED_ATTACKER), \"unarmed bldg\")\n"
        "  call BJassAssert(not IsUnitType(bldg, UNIT_TYPE_ATTACKS_GROUND) and not IsUnitType(bldg, UNIT_TYPE_GROUND), \"no-movetp bldg not ground\")\n"
        "  call BJassAssert(not IsUnitType(amph, UNIT_TYPE_GROUND), \"amph not ground\")\n"
        "endfunction\n");

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved_map;
    T_ASSERT(ok);
}

/* Issue #2790 root-sweep: classification words (UNDEAD/SUMMONED vs race), IsUnitRace,
 * UnitAddType/UnitRemoveType mutability, and status-backed UNIT_TYPE_* predicates. */
TEST(wc3_hero_ticks, classification_status_and_race_predicates_match_retail) {
    unitModification_t human_mods[] = {
        { .modID = MAKEFOURCC('u','r','a','c'), .type = mod_string, .data = "human" },
    };
    unitModification_t wagon_mods[] = {
        { .modID = MAKEFOURCC('u','r','a','c'), .type = mod_string, .data = "undead" },
        { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "Mechanical" },
    };
    unitModification_t custom_undead_mods[] = {
        { .modID = MAKEFOURCC('u','r','a','c'), .type = mod_string, .data = "human" },
        { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "undead,summoned" },
    };
    unitModification_t other_mods[] = {
        { .modID = MAKEFOURCC('u','r','a','c'), .type = mod_string, .data = "other" },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','0'),
          .numbeOfModifications = sizeof(human_mods) / sizeof(*human_mods), .modifications = human_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','3'),
          .numbeOfModifications = sizeof(wagon_mods) / sizeof(*wagon_mods), .modifications = wagon_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','4'),
          .numbeOfModifications = sizeof(custom_undead_mods) / sizeof(*custom_undead_mods), .modifications = custom_undead_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','6'),
          .numbeOfModifications = sizeof(other_mods) / sizeof(*other_mods), .modifications = other_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = sizeof(custom) / sizeof(*custom), .userCreatedUnits = custom };
    mapInfo_t const *saved_map = level.mapinfo;
    edict_t *foot = NULL;
    bool ok;

    reset_entities();
    setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);

    ok = run_test_jass(
        "globals\n"
        "  unit g_foot = null\n"
        "endglobals\n"
        "function check_states takes nothing returns nothing\n"
        "  call BJassAssert(IsUnitType(g_foot, UNIT_TYPE_SNARED), \"snared status\")\n"
        "  call BJassAssert(IsUnitType(g_foot, UNIT_TYPE_POISONED), \"poisoned status\")\n"
        "  call BJassAssert(IsUnitType(g_foot, UNIT_TYPE_PLAGUED), \"plagued status\")\n"
        "  call BJassAssert(IsUnitType(g_foot, UNIT_TYPE_ETHEREAL), \"ethereal status\")\n"
        "  call BJassAssert(IsUnitType(g_foot, UNIT_TYPE_MAGIC_IMMUNE), \"magic immune status\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit wagon = CreateUnit(Player(0), 'h003', 400.0, 0.0, 0.0)\n"
        "  local unit cund = CreateUnit(Player(0), 'h004', 600.0, 0.0, 0.0)\n"
        "  local unit other = CreateUnit(Player(0), 'h006', 1000.0, 0.0, 0.0)\n"
        "  set g_foot = CreateUnit(Player(0), 'h000', -200.0, 0.0, 0.0)\n"
        "  call BJassAssert(not IsUnitType(wagon, UNIT_TYPE_UNDEAD), \"undead-race mechanical wagon is not UNIT_TYPE_UNDEAD\")\n"
        "  call BJassAssert(IsUnitType(cund, UNIT_TYPE_UNDEAD) and IsUnitType(cund, UNIT_TYPE_SUMMONED), \"utyp undead+summoned\")\n"
        "  call BJassAssert(UnitRemoveType(cund, UNIT_TYPE_UNDEAD) and not IsUnitType(cund, UNIT_TYPE_UNDEAD), \"remove undead classification\")\n"
        "  call BJassAssert(UnitRemoveType(cund, UNIT_TYPE_SUMMONED) and not IsUnitType(cund, UNIT_TYPE_SUMMONED), \"remove summoned classification\")\n"
        "  call BJassAssert(IsUnitRace(g_foot, RACE_HUMAN) and not IsUnitRace(g_foot, RACE_ORC), \"IsUnitRace human\")\n"
        "  call BJassAssert(IsUnitRace(wagon, RACE_UNDEAD) and not IsUnitRace(wagon, RACE_HUMAN), \"IsUnitRace undead\")\n"
        "  call BJassAssert(IsUnitRace(other, ConvertRace(7)) and not IsUnitRace(other, RACE_HUMAN), \"IsUnitRace other\")\n"
        "  call BJassAssert(not UnitAddType(g_foot, UNIT_TYPE_HERO) and not IsUnitType(g_foot, UNIT_TYPE_HERO), \"HERO immutable\")\n"
        "  call BJassAssert(not UnitAddType(g_foot, UNIT_TYPE_STRUCTURE) and not IsUnitType(g_foot, UNIT_TYPE_STRUCTURE), \"STRUCTURE immutable\")\n"
        "  call BJassAssert(not UnitAddType(g_foot, UNIT_TYPE_FLYING) and not IsUnitType(g_foot, UNIT_TYPE_FLYING), \"FLYING immutable\")\n"
        "  call BJassAssert(not UnitRemoveType(g_foot, UNIT_TYPE_GROUND) and IsUnitType(g_foot, UNIT_TYPE_GROUND), \"GROUND immutable\")\n"
        "  call BJassAssert(not UnitAddType(g_foot, UNIT_TYPE_MAGIC_IMMUNE) and not IsUnitType(g_foot, UNIT_TYPE_MAGIC_IMMUNE), \"MAGIC_IMMUNE immutable\")\n"
        "endfunction\n");
    T_ASSERT(ok);

    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','0','0')) foot = ent;
    T_NOT_NULL(foot);
    if (foot) {
        T_NOT_NULL(unit_addtimedstatus(foot, "Beng", 1, 10.0f));
        T_NOT_NULL(unit_addtimedstatus(foot, "Bspo", 1, 10.0f));
        T_NOT_NULL(unit_addtimedstatus(foot, "Bapl", 1, 10.0f));
        T_NOT_NULL(unit_addtimedstatus(foot, "BHbn", 1, 10.0f));
        T_NOT_NULL(unit_addtimedstatus(foot, "Bams", 1, 10.0f));
        jass_callbyname(level.vm, "check_states", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        jass_rterror_clear(level.vm);
    }

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved_map;
}

/* Issue #2791: Permanent Immolation (ANpi) and active toggled Immolation (AEim)
 * do NOT freeze mana regeneration in retail 1.29.2. A hero with ANpi regenerates
 * depleted mana smoothly; a hero with active AEim receives natural mana regen
 * while AEim drains DataB/sec, and resumes pure regen once mana hits 0. */
TEST(wc3_hero_ticks, permanent_and_active_immolation_do_not_block_mana_regen) {
    static char const abil_slk[] =
        "ID;PWXL;N;EBB;Y3;X11\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"Area1\"\n"
        "C;Y1;X7;K\"Cost1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\n"
        "C;Y1;X10;K\"BuffID1\"\nC;Y1;X11;K\"targs1\"\n"
        "C;Y2;X1;K\"ANpi\"\nC;Y2;X2;K\"ANpi\"\nC;Y2;X3;K1\nC;Y2;X4;K10\nC;Y2;X5;K0\nC;Y2;X6;K160\nC;Y2;X7;K0\nC;Y2;X8;K0\nC;Y2;X9;K0\nC;Y2;X10;K\"BNpi\"\nC;Y2;X11;K\"ground,enemy\"\n"
        "C;Y3;X1;K\"AEim\"\nC;Y3;X2;K\"AEim\"\nC;Y3;X3;K1\nC;Y3;X4;K10\nC;Y3;X5;K7\nC;Y3;X6;K160\nC;Y3;X7;K35\nC;Y3;X8;K0\nC;Y3;X9;K0\nC;Y3;X10;K\"BEim\"\nC;Y3;X11;K\"ground,enemy\"\nE\n";
    static UnitBalance_t const anpi_bal = {
        .id = MAKEFOURCC('H','p','a','l'), .strength = 14, .intelligence = 19,
        .baseHealth = 100, .maxHealth = 450, .baseMana = 200, .maxMana = 485,
        .manaRegen = 2.0f, .healthRegen = 0.25f, .healthRegenType = "always"
    };
    static UnitBalance_t const aeim_bal = {
        .id = MAKEFOURCC('E','d','e','m'), .strength = 19, .intelligence = 16,
        .baseHealth = 100, .maxHealth = 575, .baseMana = 0, .maxMana = 240,
        .manaRegen = 0.01f, .healthRegen = 0.5f, .healthRegenType = "night"
    };
    static UnitAbilities_t const anpi_abils = { .abilList = "ANpi" };
    static UnitAbilities_t const aeim_abils = { .heroAbilList = "AEim" };
    slkTestData_t *rows = parse_slk_string(abil_slk), *old_abils;
    bool const saved_loaded = game.constants.combatConstantsLoaded;
    float const saved_int_regen = game.constants.intRegenBonus;

    reset_entities();
    setup_test_world();
    old_abils = G_SetSLKRows("AbilityData", rows);
    game.constants.combatConstantsLoaded = true;
    game.constants.intRegenBonus = 0.05f;

    /* 1. Hero with Permanent Immolation (ANpi) regenerates from 0 mana at 2.0 + 19*0.05 = 2.95/s. */
    edict_t *anpi_hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0.0f);
    anpi_hero->svflags |= SVF_MONSTER;
    anpi_hero->think = monster_think;
    anpi_hero->data.UnitBalance = &anpi_bal;
    anpi_hero->data.UnitAbilities = &anpi_abils;
    anpi_hero->unit_state->hero.intel = 19;
    anpi_hero->health.value = anpi_hero->health.max_value = 450.0f;
    anpi_hero->mana.max_value = 485.0f;
    anpi_hero->mana.value = 0.0f;
    G_ApplyUnitAbilityTraits(anpi_hero);

    hcmr_step_seconds(10.0f);
    T_NOT_NULL(unit_findstatus(anpi_hero, MAKEFOURCC('B','N','p','i')));
    T_FEQ(anpi_hero->mana.value, 29.5f, 0.2f);

    /* 2. Demon Hunter with active toggled Immolation (AEim) drains 7/s while still
     * regenerating 16*0.05 = 0.80/s -> net -6.20/s (100 -> 38 after 10 s). */
    edict_t *dh = alloc_test_unit(MAKEFOURCC('E','d','e','m'), 500.0f, 0.0f);
    dh->svflags |= SVF_MONSTER;
    dh->think = monster_think;
    dh->data.UnitBalance = &aeim_bal;
    dh->data.UnitAbilities = &aeim_abils;
    dh->unit_state->hero.intel = 16;
    dh->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','E','i','m'), .level = 1);
    dh->health.value = dh->health.max_value = 575.0f;
    dh->mana.max_value = 240.0f;
    dh->mana.value = 100.0f;
    {
        abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','E','i','m'));
        abilityCall_t call = { .item = &item };
        T_ASSERT(item.ability && item.ability->proc(dh, A_EXECUTE, &call));
    }
    T_NOT_NULL(unit_findstatus(dh, MAKEFOURCC('B','E','i','m')));
    hcmr_step_seconds(10.0f);
    T_FEQ(dh->mana.value, 38.0f, 1.5f);

    game.constants.combatConstantsLoaded = saved_loaded;
    game.constants.intRegenBonus = saved_int_regen;
    G_SetSLKRows("AbilityData", old_abils);
    free_slk_rows(rows);
}

/* Issue #2791 root-sweep: 0-stat custom heroes honor authored umpm/umpr, SetHeroInt,
 * Misc IntRegenBonus, and BlzGet/SetUnitRealField(UNIT_RF_MANA_REGENERATION). */
TEST(wc3_hero_ticks, zero_stat_hero_mana_regen_and_umpr_field_match_retail) {
    int32_t zero = 0, hp = 100, mp_pool = 200, mp_none = 0;
    float regen = 2.0f;
    unitModification_t pool_mods[] = {
        { .modID = MAKEFOURCC('u','s','t','r'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','a','g','i'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','i','n','t'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_int, .data = &hp },
        { .modID = MAKEFOURCC('u','m','p','m'), .type = mod_int, .data = &mp_pool },
        { .modID = MAKEFOURCC('u','m','p','r'), .type = mod_unreal, .data = &regen },
    };
    unitModification_t nopool_mods[] = {
        { .modID = MAKEFOURCC('u','s','t','r'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','a','g','i'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','i','n','t'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_int, .data = &hp },
        { .modID = MAKEFOURCC('u','m','p','m'), .type = mod_int, .data = &mp_none },
        { .modID = MAKEFOURCC('u','m','p','r'), .type = mod_unreal, .data = &regen },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','0'),
          .numbeOfModifications = sizeof(pool_mods) / sizeof(*pool_mods), .modifications = pool_mods },
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','1'),
          .numbeOfModifications = sizeof(nopool_mods) / sizeof(*nopool_mods), .modifications = nopool_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    mapInfo_t const *saved_map = level.mapinfo;
    bool const saved_loaded = game.constants.combatConstantsLoaded;
    float const saved_int_regen = game.constants.intRegenBonus;
    float const saved_int_mana = game.constants.intManaBonus;
    edict_t *h_pool = NULL, *h_nopool = NULL;

    reset_entities();
    setup_test_world();
    game.constants.combatConstantsLoaded = true;
    game.constants.intRegenBonus = 0.20f;
    game.constants.intManaBonus = 15.0f;
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);

    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit u_pool = null\n"
        "  unit u_nopool = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set u_pool = CreateUnit(Player(0), 'H000', 0.0, 0.0, 270.0)\n"
        "  set u_nopool = CreateUnit(Player(0), 'H001', 300.0, 0.0, 270.0)\n"
        "  call SetHeroInt(u_pool, 10, true)\n"
        "  call BlzSetUnitMaxMana(u_nopool, 200)\n"
        "  call SetUnitState(u_pool, ConvertUnitState(2), 0.0)\n"
        "  call SetUnitState(u_nopool, ConvertUnitState(2), 0.0)\n"
        "  call BJassAssert(BlzGetUnitRealField(u_pool, ConvertUnitRealField('umpr')) > 1.9, \"umpr reads authored rate\")\n"
        "  call BJassAssert(BlzSetUnitRealField(u_pool, ConvertUnitRealField('umpr'), 4.0), \"umpr write succeeds\")\n"
        "  call BJassAssert(BlzGetUnitRealField(u_pool, ConvertUnitRealField('umpr')) > 3.9, \"umpr reads updated rate\")\n"
        "  call BJassAssert(BlzSetUnitRealField(u_pool, ConvertUnitRealField('umpr'), 2.0), \"umpr restores rate\")\n"
        "endfunction\n"));

    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('H','0','0','0')) h_pool = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('H','0','0','1')) h_nopool = ent;
    T_NOT_NULL(h_pool);
    T_NOT_NULL(h_nopool);

    hcmr_step_seconds(10.0f);
    if (h_pool) T_FEQ(h_pool->mana.value, 40.0f, 0.2f);   /* (2.0 + 10*0.20) * 10 = 40.0 */
    if (h_nopool) T_FEQ(h_nopool->mana.value, 0.0f, 0.01f); /* umpm=0 Hero suppresses umpr */

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved_map;
    game.constants.combatConstantsLoaded = saved_loaded;
    game.constants.intRegenBonus = saved_int_regen;
    game.constants.intManaBonus = saved_int_mana;
}

#endif /* BZ_TESTS */
