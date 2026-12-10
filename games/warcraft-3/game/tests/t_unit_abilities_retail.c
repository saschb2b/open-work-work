#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void unit_stand(edict_t *self);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void G_ClearAbilityConfigForTests(void);
bool G_TestPushAbilityConfig(cstring_t text);

static char const unit_abilities_retail_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\nC;X7;K\"Rng1\"\nC;X8;K\"Area1\"\n"
    "C;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\n"
    "C;X12;K\"DataA1\"\nC;X13;K\"DataB1\"\nC;X14;K\"DataC1\"\nC;X15;K\"DataD1\"\nC;X16;K\"DataE1\"\n"
    "C;X1;Y2;K\"ACtc\"\nC;X2;K\"ACtc\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\n"
    "C;X5;K0\nC;X6;K6\nC;X7;K0\nC;X8;K250\nC;X9;K5\nC;X10;K2\nC;X11;K\"BCtc\"\n"
    "C;X12;K70\nC;X13;K0\nC;X14;K0.25\nC;X15;K0.25\nC;X16;K0\n"
    "C;X1;Y3;K\"Absk\"\nC;X2;K\"Absk\"\nC;X3;K1\nC;X4;K\"\"\n"
    "C;X5;K0\nC;X6;K12\nC;X7;K0\nC;X8;K0\nC;X9;K12\nC;X10;K12\nC;X11;K\"Bbsk\"\n"
    "C;X12;K0.2\nC;X13;K0.5\nC;X14;K0.5\nC;X15;K0\nC;X16;K0\n"
    "C;X1;Y4;K\"Aens\"\nC;X2;K\"Aens\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\n"
    "C;X5;K0\nC;X6;K12\nC;X7;K500\nC;X8;K0\nC;X9;K12\nC;X10;K3\nC;X11;K\"Bens,Bena,Beng\"\n"
    "C;X12;K0\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K0\n"
    "C;X1;Y5;K\"Aweb\"\nC;X2;K\"Aweb\"\nC;X3;K1\nC;X4;K\"air,enemy,neutral\"\n"
    "C;X5;K0\nC;X6;K12\nC;X7;K400\nC;X8;K0\nC;X9;K12\nC;X10;K3\nC;X11;K\"Bwea,Bweb\"\n"
    "C;X12;K0\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K0\n"
    "C;X1;Y6;K\"Afrb\"\nC;X2;K\"Afrb\"\nC;X3;K1\nC;X4;K\"\"\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K10\nC;X10;K5\nC;X11;K\"Bfro\"\n"
    "C;X12;K0\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K0\n"
    "C;X1;Y7;K\"Apg2\"\nC;X2;K\"Aprg\"\nC;X3;K1\nC;X4;K\"air,ground,friend,enemy\"\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K700\nC;X8;K0\nC;X9;K15\nC;X10;K5\nC;X11;K\"Bprg\"\n"
    "C;X12;K5\nC;X13;K0\nC;X14;K400\nC;X15;K2\nC;X16;K1\n"
    "C;X1;Y8;K\"Adtn\"\nC;X2;K\"Adtn\"\nC;X3;K1\nC;X4;K\"air,ground,invu,vuln\"\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K100\nC;X8;K250\nC;X9;K0\nC;X10;K0\nC;X11;K\"\"\n"
    "C;X12;K50\nC;X13;K225\nC;X14;K0\nC;X15;K0\nC;X16;K0\n"
    "C;X1;Y9;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "C;X5;K5\nC;X6;K1\nC;X7;K250\nC;X8;K0\nC;X9;K0\nC;X10;K0\nC;X11;K\"Bhea\"\n"
    "C;X12;K25\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K0\n"
    "C;X1;Y10;K\"Amim\"\nC;X2;K\"Amim\"\nC;X3;K1\nC;X4;K\"\"\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K0\nC;X10;K0\nC;X11;K\"\"\n"
    "C;X12;K0\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K0\n"
    "E\n";

static edict_t *uar_unit(uint32_t id, uint32_t player, float x, float y) {
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 500.0f;
    u->mana.value = u->mana.max_value = 200.0f;
    u->unitinfo.MoveSpeed = 300.0f;
    u->stand = unit_stand;
    return u;
}

TEST(wc3_unit_abilities_retail, creep_slam_and_berserk_and_frost_breath_modifiers) {
    slkTestData_t *rows = parse_slk_string(unit_abilities_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_wyrm = { .abilList = "Afrb" };
    edict_t *unit, *wyrm;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    unit = uar_unit(MAKEFOURCC('h','f','o','o'), 1, 64, 0);
    wyrm = uar_unit(MAKEFOURCC('u','f','r','o'), 0, 0, 0);
    wyrm->data.UnitAbilities = &ab_wyrm;
    wyrm->unit_state->attack1.weapon = WPN_MSPLASH;

    /* Creep Slam (BCtc) must apply DataC=-25% move slow and DataD=-25% attack slow. */
    S_SpellApplyTimedTargetStatus(unit, MAKEFOURCC('A','C','t','c'), 1, "BCtc", 5.0f);
    T_FEQ(S_UnitMoveSpeed(unit), 225.0f, 1.0f);
    T_FEQ(unit_status_modifier_total(unit, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), -0.25f, 0.01f);
    memset(unit->unit_state->statuses, 0, sizeof(unit->unit_state->statuses));

    /* Berserk (Bbsk) must apply DataA=+20% move speed (300 -> 360). */
    S_SpellApplyTimedTargetStatus(unit, MAKEFOURCC('A','b','s','k'), 1, "Bbsk", 12.0f);
    T_FEQ(S_UnitMoveSpeed(unit), 360.0f, 1.0f);
    memset(unit->unit_state->statuses, 0, sizeof(unit->unit_state->statuses));

    /* Frost Breath (Afrb) must be passive on-hit and apply Bfro slow (50% move, 25% attack). */
    S_ColdArrowsDamage(wyrm, unit, 100);
    T_ASSERT(S_UnitHasStatus(unit, MAKEFOURCC('B','f','r','o')));
    T_FEQ(S_UnitMoveSpeed(unit), 150.0f, 1.0f);
    T_FEQ(unit_status_modifier_total(unit, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), -0.25f, 0.01f);

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_unit_abilities_retail, ensnare_and_web_pierce_magic_immunity) {
    slkTestData_t *rows = parse_slk_string(unit_abilities_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_immune = { .abilList = "Amim" };
    edict_t *raider, *fiend, *dryad, *destroyer;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    raider = uar_unit(MAKEFOURCC('o','r','a','i'), 0, 0, 0);
    fiend = uar_unit(MAKEFOURCC('u','c','r','y'), 0, 0, 32);
    dryad = uar_unit(MAKEFOURCC('e','d','r','y'), 1, 100, 0);
    destroyer = uar_unit(MAKEFOURCC('u','b','s','p'), 1, 100, 32);
    dryad->data.UnitAbilities = &ab_immune;
    destroyer->data.UnitAbilities = &ab_immune;
    destroyer->targtype = TARG_AIR; destroyer->aiflags |= AI_FLYING;

    T_ASSERT(S_UnitSpellImmune(dryad));
    T_ASSERT(S_UnitSpellImmune(destroyer));
    /* Retail EnsnareIsMagic=0, WebIsMagic=0: both can target Magic-Immune enemies. */
    T_ASSERT(S_SpellAllowsTarget(MAKEFOURCC('A','e','n','s'), raider, dryad));
    T_ASSERT(S_SpellAllowsTarget(MAKEFOURCC('A','w','e','b'), fiend, destroyer));

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_unit_abilities_retail, purge_hero_duration_and_friendly_summon_and_detonate_invul_and_heal_self) {
    slkTestData_t *rows = parse_slk_string(unit_abilities_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    static UnitBalance_t hero_bal = { .strength = 1 };
    static UnitAbilities_t const ab_shaman = { .abilList = "Apg2" };
    static UnitAbilities_t const ab_wisp = { .abilList = "Adtn" };
    static UnitAbilities_t const ab_priest = { .abilList = "Ahea" };
    edict_t *shaman, *hero, *ally_summon, *wisp, *divine_enemy, *priest;
    vec2_t origin = { 0, 0 };

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    shaman = uar_unit(MAKEFOURCC('o','s','h','m'), 0, 0, 0);
    shaman->data.UnitAbilities = &ab_shaman;
    hero = uar_unit(MAKEFOURCC('H','p','a','l'), 1, 100, 0);
    hero->data.UnitBalance = &hero_bal;
    ally_summon = uar_unit(MAKEFOURCC('o','s','w','1'), 0, 100, 32);
    ally_summon->owner = shaman;

    /* Purge on Hero must use HeroDur (5s), not unit Dur (15s). */
    T_ASSERT(S_CastUnitTargetSpell(shaman, MAKEFOURCC('A','p','g','2'), hero));
    T_ASSERT(S_UnitHasStatus(hero, MAKEFOURCC('B','p','r','g')));
    level.time = 6500; /* 5.5s elapsed > HeroDur 5s */
    unit_updatestatuses(hero);
    T_ASSERT(!S_UnitHasStatus(hero, MAKEFOURCC('B','p','r','g')));

    /* Purge on friendly summon dispels without dealing hostile summon damage. */
    T_ASSERT(S_CastUnitTargetSpell(shaman, MAKEFOURCC('A','p','g','2'), ally_summon));
    T_FEQ(ally_summon->health.value, 500.0f, 0.01f);

    /* Wisp Detonate must NOT drain mana from a timed-invulnerable unit (Divine Shield BHds). */
    wisp = uar_unit(MAKEFOURCC('e','w','s','p'), 0, 0, 0);
    wisp->data.UnitAbilities = &ab_wisp;
    wisp->die = unit_die;
    divine_enemy = uar_unit(MAKEFOURCC('H','p','a','l'), 1, 50, 0);
    unit_addtimedstatus(divine_enemy, "BHds", 1, 15.0f);
    T_ASSERT(S_UnitInvulnerable(divine_enemy));
    T_ASSERT(S_CastPointTargetSpell(wisp, MAKEFOURCC('A','d','t','n'), &origin));
    T_FEQ(divine_enemy->mana.value, 200.0f, 0.01f);

    /* Priest with Heal autocast on must heal itself when wounded. */
    priest = uar_unit(MAKEFOURCC('h','p','r','i'), 0, 500, 0);
    priest->data.UnitAbilities = &ab_priest;
    priest->health.value = 300.0f;
    T_ASSERT(G_SetUnitAutocast(priest, MAKEFOURCC('A','h','e','a'), true));
    T_ASSERT(S_AutocastAcquireUnit(priest, MAKEFOURCC('A','h','e','a'), true, true, 250.0f));
    T_ASSERT(priest->health.value > 300.0f);

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
