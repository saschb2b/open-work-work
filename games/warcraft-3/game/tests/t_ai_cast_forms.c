#ifdef BZ_TESTS

/* #581. Run the normal idle and fighting turns. A stationary, unarmed enemy lets us hold life exactly
 * one hit point either side of the measured thresholds. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define ACF_CREEP PLAYER_NEUTRAL_AGGRESSIVE
#define ACF_STONE MAKEFOURCC('u','g','r','m')
#define ACF_BEAR MAKEFOURCC('e','d','c','m')
#define ACF_TECH MAKEFOURCC('R','o','w','t')

static char const acf_data[] =
    "ID;PWXL;N;E\nB;X12;Y9;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\n"
    "C;X6;K\"Rng1\"\nC;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"UnitID1\"\nC;X10;K\"Dur1\"\n"
    "C;X11;K\"Area1\"\nC;X12;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K\"_\"\nC;X5;K30\nC;X7;K\"ugar\"\nC;X9;K\"ugrm\"\n"
    "C;X1;Y3;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K\"_\"\nC;X4;K25\nC;X7;K\"edoc\"\nC;X9;K\"edcm\"\nC;X10;K1.45\n"
    "C;X1;Y4;K\"AEme\"\nC;X2;K\"AEme\"\nC;X3;K\"_\"\nC;X4;K150\nC;X7;K\"Edem\"\nC;X9;K\"Edmm\"\nC;X10;K60\n"
    "C;X1;Y5;K\"Aast\"\nC;X2;K\"Aast\"\nC;X3;K\"ground,player,dead\"\nC;X4;K250\nC;X5;K30\n"
    "C;X6;K350\nC;X7;K0.6\nC;X8;K0.25\n"
    "C;X1;Y6;K\"AEim\"\nC;X2;K\"AEim\"\nC;X4;K25\nC;X7;K10\nC;X8;K7\nC;X11;K160\n"
    "C;X1;Y7;K\"ANms\"\nC;X2;K\"ANms\"\nC;X7;K1\nC;X8;K1\nC;X12;K\"BNms\"\n"
    "C;X1;Y8;K\"Acan\"\nC;X2;K\"Acan\"\nC;X3;K\"ground,dead,organic\"\nC;X7;K10\nC;X8;K800\nC;X10;K33\n"
    "C;X1;Y9;K\"Acn2\"\nC;X2;K\"Acn2\"\nC;X3;K\"ground,dead,organic\"\nC;X7;K15\nC;X8;K800\nC;X10;K33\nE\n";
static char const acf_ui[] =
    "ID;PWXL;N;E\nB;X2;Y4;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"ugrm\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\n"
    "C;X1;Y3;K\"edcm\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\n"
    "C;X1;Y4;K\"ugar\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\nE\n";
static UnitAbilities_t const acf_gargoyle = { .abilList = "Astn" }, acf_druid = { .abilList = "Abrf" };
static UnitAbilities_t const acf_walker = { .abilList = "Aast" }, acf_demon = { .abilList = "AEme" };
static UnitWeapons_t const acf_weapons = { .attacksEnabled = 1 };

/* Tables owned by one test. */
typedef struct { slkTestData_t *data, *ui, *old, *old_ui; } acfWorld_t;

static acfWorld_t acf_begin(void) {
    acfWorld_t w = { .data = parse_slk_string(acf_data), .ui = parse_slk_string(acf_ui) };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w.old = G_SetSLKRows("AbilityData", w.data);
    w.old_ui = G_SetSLKRows("UnitUI", w.ui);
    T_ASSERT(G_TestPushAbilityConfig("[Astn]\nOrder=stoneform\n[Abrf]\nOrder=bearform\n[Aast]\nOrder=ancestralspirit\n"
                                    "[AEim]\nOrder=immolation\nUnorder=unimmolation\n"
                                    "[ANms]\nOrderon=manashieldon\nOrderoff=manashieldoff\n"
                                    "[Acan]\nOrder=cannibalize\n[Acn2]\nOrder=cannibalize\n"));
    return w;
}

static void acf_end(acfWorld_t w) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitUI", w.old_ui);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.ui);
    free_slk_rows(w.data);
}

/* Casters acquire the inert enemy on their own. */
static edict_t *acf_actor(cstring_t type, UnitAbilities_t const *skills, float x) {
    edict_t *u = alloc_test_unit(FS_SLKKey(type), x, 0);
    u->s.player = skills ? ACF_CREEP : 1;
    u->spawn_time = level.time;
    u->svflags |= SVF_MONSTER;
    u->stand = unit_stand;
    u->die = unit_die;
    u->think = monster_think;
    u->movetype = MOVETYPE_STEP;
    u->targtype = TARG_GROUND;
    u->collision = 32;
    u->health.value = u->health.max_value = 1000;
    u->mana.value = u->mana.max_value = 600;
    u->data.UnitAbilities = skills;
    u->runtime.acquisition_range = 600;
    if (skills) {
        u->data.UnitWeapons = &acf_weapons;
        u->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1,
            .cooldown = 1.5f, .damagePoint = 0.3f, .range = 500, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    }
    gi.LinkEntity(u);
    u->stand(u);
    return u;
}

static void acf_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* Two different maximum lives distinguish points missing from a percentage. */
TEST(wc3_ai_cast_forms, stone_form_idle_needs_a_hundred_missing) {
    acfWorld_t w = acf_begin();
    edict_t *a = acf_actor("ugar", &acf_gargoyle, 0), *b = acf_actor("ugar", &acf_gargoyle, 100);
    a->health.max_value = 410;
    a->health.value = 310;
    b->health.value = 901;
    acf_run(9);
    T_EQ(a->class_id, FS_SLKKey("ugar"));
    acf_run(6);
    T_EQ(a->class_id, ACF_STONE);
    T_EQ(b->class_id, FS_SLKKey("ugar"));
    b->health.value = 900;
    acf_run(10);
    T_EQ(b->class_id, ACF_STONE);
    acf_end(w);
}

TEST(wc3_ai_cast_forms, stone_form_lasts_until_full_life) {
    acfWorld_t w = acf_begin();
    edict_t *g = acf_actor("ugar", &acf_gargoyle, 0);
    g->health.value = 300;
    acf_run(15);
    T_EQ(g->class_id, ACF_STONE);
    g->data.UnitAbilities = &acf_gargoyle;
    g->health.max_value = 410; /* The fixture only binds a model for the alternate form. */
    T_ASSERT(S_SpellCooldownReady(g, FS_SLKKey("Astn")));
    T_EQ(S_SpellUnitId(FS_SLKKey("Astn"), 1), ACF_STONE);
    T_EQ(G_UnitAbilityLevel(g, FS_SLKKey("Astn")), 1);
    g->health.value = g->health.max_value - 1;
    acf_run(12);
    T_EQ(g->class_id, ACF_STONE);
    g->health.value = g->health.max_value;
    T_ASSERT(S_SpellCanActivate(g, FS_SLKKey("Astn"), 1, false));
    acf_run(12);
    T_EQ(g->class_id, FS_SLKKey("ugar"));
    T_EQ(G_GetIssuedOrderId(g), G_OrderId("unstoneform"));
    acf_end(w);
}

TEST(wc3_ai_cast_forms, stone_form_in_combat_waits_for_150_life) {
    acfWorld_t w = acf_begin();
    edict_t *a = acf_actor("ugar", &acf_gargoyle, 0), *b = acf_actor("ugar", &acf_gargoyle, -100);
    acf_actor("hrif", NULL, 150);
    a->health.value = 150;
    b->health.value = 151;
    acf_run(35);
    T_EQ(a->class_id, ACF_STONE);
    T_EQ(b->class_id, FS_SLKKey("ugar"));
    T_NOT_NULL(S_UnitAttackTarget(b));
    acf_end(w);
}

TEST(wc3_ai_cast_forms, fighting_druids_keep_one_caster) {
    acfWorld_t w = acf_begin();
    edict_t *a = acf_actor("edoc", &acf_druid, 0), *b = acf_actor("edoc", &acf_druid, -100);
    edict_t *c = acf_actor("edoc", &acf_druid, -200);
    acf_run(25);
    T_EQ(a->class_id, FS_SLKKey("edoc"));
    T_EQ(b->class_id, FS_SLKKey("edoc"));
    acf_actor("hrif", NULL, 150);
    acf_run(35);
    T_EQ((a->class_id == ACF_BEAR) + (b->class_id == ACF_BEAR) + (c->class_id == ACF_BEAR), 2);
    acf_end(w);
}

TEST(wc3_ai_cast_forms, distant_druid_and_demon_hunters_do_not_transform) {
    acfWorld_t w = acf_begin();
    edict_t *a = acf_actor("edoc", &acf_druid, 0), *b = acf_actor("edoc", &acf_druid, -350);
    edict_t *d = acf_actor("Edem", &acf_demon, 120);
    acf_actor("Edem", &acf_demon, 200);
    acf_actor("hrif", NULL, 300);
    acf_run(30);
    T_EQ(a->class_id, FS_SLKKey("edoc"));
    T_EQ(b->class_id, FS_SLKKey("edoc"));
    T_EQ(d->mana.value, 600);
    acf_end(w);
}

TEST(wc3_ai_cast_forms, human_controls_both_forms) {
    acfWorld_t w = acf_begin();
    edict_t *a = acf_actor("edoc", &acf_druid, 0), *b = acf_actor("edoc", &acf_druid, -100);
    edict_t *g = acf_actor("ugar", &acf_gargoyle, -200);
    a->s.player = b->s.player = g->s.player = 0;
    g->health.value = 100;
    acf_actor("hrif", NULL, 150);
    acf_run(30);
    T_EQ(a->class_id, FS_SLKKey("edoc"));
    T_EQ(b->class_id, FS_SLKKey("edoc"));
    T_EQ(g->class_id, FS_SLKKey("ugar"));
    acf_end(w);
}

/* Ancestral Spirit tries every two seconds. A Tauren costs five food and the attempt at four spare
 * publishes only an immediate order. Once it fits, the Walker revives that corpse with DataA of its life. */
static void acf_ancestral(uint32_t player, bool fighting) {
    static UnitData_t const dead = { .deathType = 3 };
    static UnitBalance_t const stats = { .foodUsed = 5 };
    acfWorld_t w = acf_begin();
    edict_t *walker = acf_actor("ospw", &acf_walker, 0), *corpse = acf_actor("otau", NULL, 120);
    gameClient_t *owner = G_GetPlayerClientByNumber(player);
    uint16_t const cap = owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP];
    uint16_t const used = owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED];
    bool const ai = player == ACF_CREEP;
    uint32_t targets = 0;
    int32_t const tech = G_GetPlayerTechResearchedLevel(owner, ACF_TECH);
    G_SetPlayerTechResearched(owner, ACF_TECH, 2);
    corpse->data.UnitData = &dead;
    corpse->data.UnitBalance = &stats;
    walker->s.player = corpse->s.player = player;
    unit_die(corpse, walker);
    if (fighting) {
        walker->unit_state->attack1.cooldown = 6; /* Both attempts fall between the same two shots. */
        acf_actor("hfoo", NULL, 200);
    }
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = used + 4;
    acf_run(19);
    T_ASSERT(G_GetIssuedOrderId(walker) != G_OrderId("ancestralspirit"));
    acf_run(5);
    T_EQ(G_GetIssuedOrderId(walker) == G_OrderId("ancestralspirit"), ai);
    T_ASSERT(M_IsDead(corpse));
    T_EQ(walker->mana.value, 600);
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = used + 5;
    acf_run(22);
    FOR_LOOP(i, level.events.write) {
        if (G_QueuedEvent(i)->edict == walker && G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER &&
            G_QueuedEvent(i)->source == corpse) targets++;
    }
    T_EQ(targets, ai ? 1 : 0);
    T_EQ(!M_IsDead(corpse), ai);
    if (ai) T_FEQ(corpse->health.value, 600, 0.1f);
    T_EQ(walker->mana.value, ai ? 350 : 600);
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = cap;
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = used;
    G_SetPlayerTechResearched(owner, ACF_TECH, tech);
    acf_end(w);
}

TEST(wc3_ai_cast_forms, ancestral_spirit_retries_when_food_becomes_available) {
    acf_ancestral(ACF_CREEP, false);
}

TEST(wc3_ai_cast_forms, ancestral_spirit_in_combat) {
    acf_ancestral(ACF_CREEP, true);
}

TEST(wc3_ai_cast_forms, human_walker_leaves_the_corpse) {
    acf_ancestral(0, true);
}

TEST(wc3_ai_cast_forms, idle_human_walker_leaves_the_corpse) {
    acf_ancestral(0, false);
}

TEST(wc3_ai_cast_forms, immolation_needs_a_hit_even_with_three_foes) {
    static UnitAbilities_t const skills = { .abilList = "AEim" };
    acfWorld_t w = acf_begin();
    edict_t *ai = acf_actor("Edem", &skills, 0);
    acf_actor("hfoo", NULL, 80);
    acf_actor("hfoo", NULL, -80);
    acf_actor("hfoo", NULL, 140);
    acf_run(30);
    T_NOT_NULL(S_UnitAttackTarget(ai));
    T_NULL(unit_findstatus(ai, ID_IMMOLATION_STATUS));
    ai->hurt_time = level.time;
    acf_run(20);
    T_NOT_NULL(unit_findstatus(ai, ID_IMMOLATION_STATUS));
    acf_run(40);
    T_NULL(unit_findstatus(ai, ID_IMMOLATION_STATUS));
    acf_end(w);
}

/* Retail issued unimmolation five seconds after the last blow. Use a manual activation for both
 * owners so the human control is also burning at the start of the idle turn. */
TEST(wc3_ai_cast_forms, immolation_after_the_last_hit) {
    static UnitAbilities_t const skills = { .abilList = "AEim" };
    acfWorld_t w = acf_begin();
    edict_t *ai = acf_actor("Edem", &skills, 0), *human = acf_actor("Edem", &skills, 2000);
    human->s.player = 0;
    T_ASSERT(G_IssueImmediateOrderById(ai, G_OrderId("immolation")));
    T_ASSERT(G_IssueImmediateOrderById(human, G_OrderId("immolation")));
    ai->hurt_time = human->hurt_time = level.time;
    acf_run(49);
    T_NOT_NULL(unit_findstatus(ai, ID_IMMOLATION_STATUS));
    acf_run(4);
    T_NULL(unit_findstatus(ai, ID_IMMOLATION_STATUS));
    T_EQ(G_GetIssuedOrderId(ai), G_OrderId("unimmolation"));
    T_NOT_NULL(unit_findstatus(human, ID_IMMOLATION_STATUS));
    acf_end(w);
}

TEST(wc3_ai_cast_forms, mana_shield_checks_life_before_the_hit) {
    static UnitAbilities_t const skills = { .abilList = "ANms" };
    acfWorld_t w = acf_begin();
    edict_t *ai = acf_actor("Nngs", &skills, 0), *human = acf_actor("Nngs", &skills, -100);
    edict_t *foe = acf_actor("hfoo", NULL, 100);
    human->s.player = 0;
    ai->health.value = human->health.value = 100;
    acf_run(30);
    T_NULL(unit_findstatus(ai, FS_SLKKey("BNms")));
    ai->health.value = 101;
    T_Damage(ai, foe, 10);
    T_NULL(unit_findstatus(ai, FS_SLKKey("BNms")));
    ai->health.value = 100;
    T_Damage(ai, foe, 10);
    T_NOT_NULL(unit_findstatus(ai, FS_SLKKey("BNms")));
    T_EQ(G_GetIssuedOrderId(ai), G_OrderId("manashieldon"));
    T_Damage(human, foe, 10);
    T_NULL(unit_findstatus(human, FS_SLKKey("BNms")));
    acf_end(w);
}

static void acf_eat(bool fighting, bool hit, uint32_t player) {
    static UnitAbilities_t const ghoul = { .abilList = "Acan" }, abom = { .abilList = "Acn2" };
    static UnitData_t const flesh = { .deathType = 3 };
    acfWorld_t w = acf_begin();
    edict_t *u = fighting ? acf_actor("uabo", &abom, 0) : acf_actor("ugho", &ghoul, 0);
    edict_t *corpse = acf_actor("hfoo", NULL, 60);
    gameClient_t *owner = G_GetPlayerClientByNumber(player);
    uint32_t const tech = FS_SLKKey("Ruac");
    int32_t const old = G_GetPlayerTechResearchedLevel(owner, tech);
    G_SetPlayerTechResearched(owner, tech, 1);
    u->s.player = player;
    u->health.value = 501;
    corpse->data.UnitData = &flesh;
    unit_die(corpse, u);
    edict_t *foe = fighting ? acf_actor("hfoo", NULL, 150) : NULL;
    acf_run(45);
    T_ASSERT(!S_SpellIsChanneling(u));
    u->health.value = 500;
    if (foe) {
        acf_run(30);
        T_ASSERT(!S_SpellIsChanneling(u));
        if (hit) T_Damage(u, foe, 1);
        else {
            u->health.value = 251;
            acf_run(30);
            T_ASSERT(!S_SpellIsChanneling(u));
            u->health.value = 250;
        }
    }
    acf_run(45);
    T_EQ(S_SpellIsChanneling(u), player == ACF_CREEP);
    if (player == ACF_CREEP) {
        T_EQ(G_GetIssuedOrderId(u), G_OrderId("cannibalize"));
        T_ASSERT(u->health.value > (fighting && !hit ? 250 : 500));
    }
    G_SetPlayerTechResearched(owner, tech, old);
    acf_end(w);
}

TEST(wc3_ai_cast_forms, ghoul_eats_at_half_life) { acf_eat(false, false, ACF_CREEP); }
TEST(wc3_ai_cast_forms, abomination_eats_when_hit_at_half_life) { acf_eat(true, true, ACF_CREEP); }
TEST(wc3_ai_cast_forms, abomination_eats_at_quarter_life_in_combat) { acf_eat(true, false, ACF_CREEP); }
TEST(wc3_ai_cast_forms, human_ghoul_waits_for_an_order) { acf_eat(false, false, 0); }

#endif
