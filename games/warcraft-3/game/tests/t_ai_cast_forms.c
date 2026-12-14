#ifdef BZ_TESTS

#include "t_ai_cast_forms.h"
#include "t_utils.h"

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
    uint32_t from;
    bool took = false;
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
    from = level.events.write;
    acf_run(12);
    T_EQ(g->class_id, FS_SLKKey("ugar"));
    /* The computer orders the way back: its issued-order event names unstoneform. Read from the queue, not from
     * GetIssuedOrderId: the morph's SP_SpawnUnit issues a creep's guard orders after it, now that the order comes ahead
     * of the cast (#2184), and whether 1.29.2 issues those on a morph is not measured (#2325). */
    for (uint32_t i = from; i < level.events.write; i++)
        took |= G_QueuedEvent(i)->edict == g && G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            (uint32_t)G_QueuedEvent(i)->value == G_OrderId("unstoneform");
    T_ASSERT(took);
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
    /* The human's Naga stands past the creep's acquisition range (600): as player 0's it is the creep's enemy, and
     * beside it the two fought and the creep's shield went up before the scripted hits. It stood 100 away while an
     * empty slot's units were nobody's spell enemy (#2220). */
    edict_t *ai = acf_actor("Nngs", &skills, 0), *human = acf_actor("Nngs", &skills, -2000);
    edict_t *foe = acf_actor("hfoo", NULL, 100);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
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
