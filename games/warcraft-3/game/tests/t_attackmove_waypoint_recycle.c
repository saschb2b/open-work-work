#ifdef BZ_TESTS

/* Footmen Frenzy 9.0 AI sends every spawned unit to its owner's rally flag with IssuePointOrderLoc("attack", ...).
 * Those spawns share a slot from the 1024-entry waypoint ring (Waypoint_addShared). Units packed around an occupied
 * flag, walking to it, or fighting an enemy before resuming all kept only the raw edict pointer. Once other players'
 * orders wrapped the ring (~42 s in a 12-player game), Waypoint_add overwrote that slot in place and every waiting or
 * resuming unit marched off to the new order's coordinates while issued_order_points still showed the rally flag. */

#include "../g_local.h"
#include "shared/test.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void order_attack(edict_t *self, edict_t *target);
void monster_think(edict_t *self);
void G_RunEntities(void);

enum {
    AMR_FOOTMAN = MAKEFOURCC('h','f','o','o'),
    AMR_SETTLE_MS = 5000, // ms; enough for the lead unit to reach the flag and followers to pack behind it
    AMR_POST_WRAP_MS = 2000, // ms; enough to expose any drift toward a recycled waypoint's new coordinates
};

static edict_t *amr_spawn(uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(AMR_FOOTMAN, x, y);
    T_NOT_NULL(ent);
    if (!ent) return NULL;
    ((mapInfo_t *)level.mapinfo)->players[player].playerType = kPlayerTypeHuman;
    ent->s.player = player;
    ent->s.model = 1; /* IS_HOLLOW ignores model-less edicts for unit collision */
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->think = monster_think;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->collision = 16.0f;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = 90.0f;
    ent->unit_state->attack1.cooldown = 1.0f;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE;
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = 500.0f;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static void amr_step_ms(uint32_t ms) {
    uint32_t const end = level.time + ms;
    while (level.time < end) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

/* Fill the entire waypoint ring with an unrelated point so every earlier slot is overwritten in place. */
static void amr_wrap_waypoints(vec2_t const *other) {
    FOR_LOOP(i, MAX_WAYPOINTS) (void)Waypoint_add(other);
}

/* Several units attack-move to one rally flag, the first ones occupy it and the outer ring keeps holding
 * attack-move around it; wrapping the waypoint ring with a distant destination must not pull them off the flag. */
TEST(wc3_attackmove_recycle, crowded_units_stay_at_rally_after_ring_wrap) {
    vec2_t const flag = { 300.0f, 0.0f }, hijack = { -600.0f, 400.0f };
    edict_t *units[10];
    uint32_t holding = 0;

    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 10) {
        units[i] = amr_spawn(0, -100.0f - (float)(i % 5) * 48.0f, (float)(i / 5) * 48.0f - 24.0f);
        T_ASSERT(unit_issueorder(units[i], "attack", &flag));
    }
    amr_step_ms(AMR_SETTLE_MS);
    FOR_LOOP(i, 10) {
        T_ASSERT(Vector2_distance(&units[i]->s.origin2, &flag) < 160.0f);
        if (units[i]->orders && units[i]->orders->attackmove_waypoint) holding++;
    }
    T_ASSERT(holding > 0); /* outer units around an occupied flag are still in attack-move */

    amr_wrap_waypoints(&hijack);
    amr_step_ms(AMR_POST_WRAP_MS);

    FOR_LOOP(i, 10) {
        T_ASSERT(units[i]->s.origin2.x > 100.0f);
        T_ASSERT(Vector2_distance(&units[i]->s.origin2, &flag) < 250.0f);
        if (units[i]->orders && units[i]->orders->attackmove_waypoint) {
            T_FEQ(units[i]->orders->attackmove_waypoint->s.origin2.x, flag.x, 0.01f);
            T_FEQ(units[i]->orders->attackmove_waypoint->s.origin2.y, flag.y, 0.01f);
        }
    }
}

/* A unit fighting an enemy during an attack-move must still resume toward its authored rally point even if the
 * waypoint ring wrapped while combat was in progress. */
TEST(wc3_attackmove_recycle, combat_resume_keeps_authored_point_after_ring_wrap) {
    vec2_t const flag = { 700.0f, 0.0f }, hijack = { -700.0f, 300.0f };
    edict_t *unit, *enemy;

    reset_entities();
    setup_test_world();
    unit = amr_spawn(0, 0.0f, 0.0f);
    enemy = amr_spawn(1, 80.0f, 0.0f);
    T_ASSERT(unit_issueorder(unit, "attack", &flag));
    order_attack(unit, enemy);

    amr_wrap_waypoints(&hijack);
    T_Damage(enemy, unit, (int)enemy->health.value + 100);

    T_NOT_NULL(unit->orders->attackmove_waypoint);
    T_ASSERT(unit->goalentity == unit->orders->attackmove_waypoint);
    if (unit->goalentity) {
        T_FEQ(unit->goalentity->s.origin2.x, flag.x, 0.01f);
        T_FEQ(unit->goalentity->s.origin2.y, flag.y, 0.01f);
    }

    amr_step_ms(AMR_POST_WRAP_MS);
    T_ASSERT(unit->s.origin2.x > 100.0f); /* walking east toward flag, not west toward hijack */
}

/* A freshly spawned unit mid-walk to the rally flag must keep heading to the flag after the ring wraps. */
TEST(wc3_attackmove_recycle, mid_walk_spawn_keeps_rally_after_ring_wrap) {
    vec2_t const flag = { 700.0f, 0.0f }, hijack = { -700.0f, -300.0f };
    edict_t *unit;

    reset_entities();
    setup_test_world();
    unit = amr_spawn(0, 0.0f, 0.0f);
    T_ASSERT(unit_issueorder(unit, "attack", &flag));
    amr_step_ms(300);

    amr_wrap_waypoints(&hijack);
    amr_step_ms(AMR_POST_WRAP_MS);

    T_ASSERT(unit->s.origin2.x > 300.0f);
    if (unit->orders->attackmove_waypoint) {
        T_FEQ(unit->orders->attackmove_waypoint->s.origin2.x, flag.x, 0.01f);
        T_FEQ(unit->orders->attackmove_waypoint->s.origin2.y, flag.y, 0.01f);
    }
}

/* Saving and loading an active attack-move keeps its authored destination even if the ring wraps after load. */
TEST(wc3_attackmove_recycle, save_load_preserves_authored_attackmove_point) {
    cstring_t const path = Test_TempPath("wc3-attackmove-recycle-save.bin");
    vec2_t const flag = { 700.0f, 0.0f }, hijack = { -700.0f, 300.0f };
    edict_t *unit, *enemy;
    uint32_t unit_num, enemy_num;

    reset_entities();
    setup_test_world();
    unit = amr_spawn(0, 0.0f, 0.0f);
    enemy = amr_spawn(1, 80.0f, 0.0f);
    unit_num = unit->s.number;
    enemy_num = enemy->s.number;
    T_ASSERT(unit_issueorder(unit, "attack", &flag));
    order_attack(unit, enemy);
    T_ASSERT(WriteGame(path));

    reset_entities();
    setup_test_world();
    T_ASSERT(ReadGame(path));
    remove(path);

    unit = &g_edicts[unit_num];
    enemy = &g_edicts[enemy_num];
    amr_wrap_waypoints(&hijack);
    T_Damage(enemy, unit, (int)enemy->health.value + 100);

    T_NOT_NULL(unit->orders->attackmove_waypoint);
    if (unit->goalentity) {
        T_FEQ(unit->goalentity->s.origin2.x, flag.x, 0.01f);
        T_FEQ(unit->goalentity->s.origin2.y, flag.y, 0.01f);
    }
}

#endif
