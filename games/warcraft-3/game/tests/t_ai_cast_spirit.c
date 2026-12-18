#ifdef BZ_TESTS

#include "t_ai_cast_forms.h"

/* In retail a paused partner counts through 300 plus the Druids' collision. */
static void asp_bear(float size, float gap, bool bear) {
    acfWorld_t w = acf_begin();
    edict_t *a = acf_actor("edoc", &acf_druid, 0), *b = acf_actor("edoc", &acf_druid, gap);
    a->collision = b->collision = size;
    b->think = NULL;
    acf_actor("hfoo", NULL, -200);
    acf_run(25);
    T_EQ(a->class_id == ACF_BEAR, bear);
    acf_end(w);
}

TEST(wc3_ai_cast_spirit, bear_form_with_altered_collision) {
    asp_bear(32, 332, true);
    asp_bear(32, 333, false);
    asp_bear(16, 316, true);
    asp_bear(16, 317, false);
}

/* Check both order stages during a windup. Retail publishes the first order at exactly two seconds,
 * even at the food cap, then both at four seconds after a slot opens. */
static void asp_walk(float size, float gap, bool found) {
    static UnitData_t const dead = { .deathType = 3 };
    static UnitData_t const caster = { .castPoint = 0.68f };
    static UnitBalance_t const stats = { .foodUsed = 5, .type = "Tauren" };
    acfWorld_t w = acf_begin();
    edict_t *u = acf_actor("ospw", &acf_walker, 0), *t = acf_actor("otau", NULL, gap);
    gameClient_t *owner = G_GetPlayerClientByNumber(ACF_CREEP);
    uint16_t const cap = owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP];
    uint16_t const used = owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED];
    int32_t const tech = G_GetPlayerTechResearchedLevel(owner, ACF_TECH);
    G_SetPlayerTechResearched(owner, ACF_TECH, 2);
    u->data.UnitData = &caster;
    u->collision = size == 48 ? 32 : 48;
    u->unit_state->attack1.damagePoint = 1.0f;
    t->collision = size;
    t->data.UnitData = &dead;
    t->data.UnitBalance = &stats;
    t->s.player = ACF_CREEP;
    unit_die(t, u);
    if (gap > 350) T_ASSERT(!S_CastNoTargetSpell(u, FS_SLKKey("Aast")));
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = used + 4;
    acf_run(14);
    /* a whole acquisition cycle (AI_ACQUIRE_INTERVAL) before the two-second mark, whatever the Walker's phase */
    edict_t *enemy = acf_actor("hfoo", NULL, 200);
    acf_run(5);
    T_EQ(S_UnitAttackTarget(u), enemy);
    T_ASSERT(G_GetIssuedOrderId(u) != G_OrderId("ancestralspirit"));
    acf_run(1);
    T_EQ(G_GetIssuedOrderId(u) == G_OrderId("ancestralspirit"), found);
    T_NULL(G_GetIssuedOrderTarget(u));
    T_EQ(u->mana.value, 600);
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = used + 5;
    acf_run(19);
    T_ASSERT(M_IsDead(t));
    acf_run(1);
    T_EQ(G_GetIssuedOrderTarget(u) == t, found);
    acf_run(6);
    T_ASSERT(M_IsDead(t));
    acf_run(1);
    T_EQ(!M_IsDead(t), found);
    T_EQ(u->mana.value, found ? 350 : 600);
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = cap;
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = used;
    G_SetPlayerTechResearched(owner, ACF_TECH, tech);
    acf_end(w);
}

TEST(wc3_ai_cast_spirit, retry_during_attack_windup) { asp_walk(48, 120, true); }

TEST(wc3_ai_cast_spirit, search_reaches_the_edge_of_the_corpse) {
    asp_walk(48, 398, true);
    asp_walk(48, 399, false);
    asp_walk(32, 382, true);
    asp_walk(32, 383, false);
}

#endif
