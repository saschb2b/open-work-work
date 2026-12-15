#ifdef BZ_TESTS
#include "t_utils.h"

/* Counter-Strike TD gives a previously unarmed building a missile attack with no windup.
 * Count actual losses of life, since even a missed release publishes an attack event. */
static int tower_hits(weaponType_t weapon, float cooldown, float point) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    edict_t *tower = make_combat_unit(MAKEFOURCC('o','0','1','6'), 500, 0, 0);
    tower->think = monster_think;
    tower->aiflags |= AI_IMMOBILE;
    tower->runtime.acquisition_range = 900;
    tower->unit_state->attack1 = (unitAttack_t){
        .type = ATK_NORMAL, .weapon = weapon, .damageBase = 10, .range = 800,
        .cooldown = cooldown, .damagePoint = point, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
        .projectile = { .speed = 2500 },
    };
    edict_t *foe = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 16000, weapon == WPN_NORMAL ? 80 : 500, 0);
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    foe->targtype = TARG_GROUND;
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    gi.LinkEntity(tower);
    gi.LinkEntity(foe);
    int hits = 0;
    FOR_LOOP(i, 6000 / FRAMETIME) {
        float const life = foe->health.value;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
        if (foe->health.value < life) hits++;
    }
    reset_entities();
    return hits;
}

TEST(wc3_tower_damage_point, zero_windup_releases_every_missile) {
    /* Allow the initial scan, turn and flight. 1.29.2 landed 28 hits by six seconds. */
    int const hits = tower_hits(WPN_MISSILE, 0.2f, 0);
    T_ASSERT(hits >= 26 && hits <= 30);
    int const fast = tower_hits(WPN_MISSILE, 0.15f, 0);
    T_ASSERT(fast >= 34 && fast <= 40);
}

TEST(wc3_tower_damage_point, melee_and_timed_windups_also_hit_once_per_cooldown) {
    int const hits = tower_hits(WPN_NORMAL, 0.2f, 0);
    T_ASSERT(hits >= 26 && hits <= 30);
    int const timed = tower_hits(WPN_MISSILE, 0.2f, 0.1f);
    T_ASSERT(timed >= 26 && timed <= 30);
}

TEST(wc3_tower_damage_point, zero_windup_attack_ground_releases_a_projectile) {
    reset_entities();
    setup_test_world();
    edict_t *tower = make_combat_unit(MAKEFOURCC('u','m','t','w'), 500, 0, 0);
    tower->aiflags |= AI_IMMOBILE;
    tower->unit_state->attack1 = (unitAttack_t){
        .type = ATK_SIEGE, .weapon = WPN_ARTILLERY, .damageBase = 10, .range = 800,
        .cooldown = 1, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 900 },
    };
    T_ASSERT(S_OrderAttackGround(tower, &MAKE(vec2_t, 500, 0)));
    tower->currentmove->think(tower);
    tower->currentmove->think(tower);
    int shots = 0;
    FILTER_EDICTS(ent, ent->owner == tower && ent->movetype == MOVETYPE_FLYMISSILE) shots++;
    T_EQ(shots, 1);
    reset_entities();
}
#endif
