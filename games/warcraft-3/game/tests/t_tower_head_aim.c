#ifdef BZ_TESTS
/*
 * t_tower_head_aim.c — a snapshot names what a fixed attacker aims at (#2900, docs/games/warcraft-3/turret-heads.md).
 *
 * 1.29.2 turns the model bone bone_turret of a tower, ward or rooted Ancient to its target from the start of the attack
 * to its end, also between two shots. Covered through the real thinkers and the snapshot hook: the target is named
 * while the attack runs and dropped when it dies, is removed or the tower stands; a unit that can move names nobody;
 * a viewer who does not see the target is not told of it; an attack on the ground names the point.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define THA_X 256.0f // world x; the tower's place, inside the fixture's world
#define THA_FOE_X 656.0f // world x; the target's place, inside the weapon's 800 range

static uint32_t tha_look_at(uint32_t viewer, edict_t *unit) {
    entityState_t state = unit->s;
    globals.CustomizeEntity(viewer, unit, &state);
    return state.look_at;
}

static void tha_run(uint32_t ms) {
    FOR_LOOP(i, ms / FRAMETIME) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
}

static edict_t *tha_attacker(float hp, bool fixed) {
    edict_t *unit = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, hp, THA_X, 0);
    unit->think = monster_think;
    if (fixed) unit->aiflags |= AI_IMMOBILE;
    unit->runtime.acquisition_range = 900;
    unit->unit_state->attack1 = (unitAttack_t){
        .type = ATK_NORMAL, .weapon = WPN_INSTANT, .damageBase = 10, .range = 800, .cooldown = 1.0f,
        .damagePoint = 0.3f, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
    };
    gi.LinkEntity(unit);
    return unit;
}

static edict_t *tha_foe(float hp) {
    edict_t *foe = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, hp, THA_FOE_X, 0);
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    foe->targtype = TARG_GROUND;
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    gi.LinkEntity(foe);
    return foe;
}

static void tha_begin(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
}

TEST(wc3_tower_head_aim, fixed_attacker_names_its_target_from_start_to_end) {
    tha_begin();
    edict_t *tower = tha_attacker(500, true);
    T_EQ(tha_look_at(0, tower), 0u); /* idle */
    edict_t *foe = tha_foe(55);
    uint32_t seen = 0, frames = 0;
    FOR_LOOP(i, 10000 / FRAMETIME) {
        tha_run(FRAMETIME);
        if (foe->health.value <= 0) break;
        uint32_t const at = tha_look_at(0, tower);
        if (seen) T_EQ(at, foe->s.number); /* also between the shots */
        if (at) seen = at, frames++;
    }
    T_ASSERT(foe->health.value <= 0);
    T_EQ(seen, foe->s.number);
    T_ASSERT(frames > 5000 / FRAMETIME - 10); /* six shots, one a second */
    tha_run(2 * FRAMETIME);
    T_EQ(tha_look_at(0, tower), 0u);
    T_EQ(tower->s.look_at, 0u); /* each viewer's copy alone carries it */
    reset_entities();
}

TEST(wc3_tower_head_aim, removed_target_and_mobile_attacker_name_nobody) {
    tha_begin();
    edict_t *tower = tha_attacker(500, true), *foe = tha_foe(5000);
    tha_run(1500);
    T_EQ(tha_look_at(0, tower), foe->s.number);
    tower->svflags |= SVF_DEADMONSTER;
    T_EQ(tha_look_at(0, tower), 0u); /* a dead tower stops */
    tower->svflags &= ~SVF_DEADMONSTER;
    G_FreeEdict(foe);
    T_EQ(tha_look_at(0, tower), 0u);
    tha_begin();
    edict_t *archer = tha_attacker(500, false);
    foe = tha_foe(5000);
    FOR_LOOP(i, 3000 / FRAMETIME) {
        tha_run(FRAMETIME);
        T_EQ(tha_look_at(0, archer), 0u);
    }
    T_ASSERT(foe->health.value < 5000); /* it did attack: 1.29.2 turns its body instead */
    reset_entities();
}

/* tools/parity/probes/no-move-units.j: a type with spd 0 has no Move ability in 1.29.2, whatever its turn rate. A
 * Footman given spd 0 refused the move and kept its facing while it hit an Ogre beside it. Ours turned the whole unit. */
TEST(wc3_tower_head_aim, unit_without_speed_aims_and_keeps_its_facing) {
    int32_t zero = 0;
    float rate = 0.6f;
    unitModification_t edits[] = {
        { .modID = MAKEFOURCC('u','m','v','s'), .type = mod_int, .data = &zero },
        { .modID = MAKEFOURCC('u','m','v','r'), .type = mod_unreal, .data = &rate },
    };
    unitData_t row = { .originalUnitID = BZ_WC3_UNIT_FOOTMAN, .numbeOfModifications = 2, .modifications = edits };
    mapInfo_t map = { .num_originalUnits = 1, .originalUnits = &row };
    vec2_t const at = { THA_X, 0 }, dest = { THA_X, 300 };
    tha_begin();
    G_SetMapUnitOverrides(&map);
    edict_t *ward = unit_create(0, BZ_WC3_UNIT_FOOTMAN, &at, 0);
    T_FEQ(ward->data.UnitBalance->speed, 0.0f, 0.001f);
    T_ASSERT(ward->data.UnitData->turnRate > 0.0f);
    T_ASSERT(!G_UnitIsStructure(ward));
    T_ASSERT(!G_IssuePointOrderById(ward, G_OrderId("move"), &dest));
    ward->facing = (float)M_PI;
    edict_t *armed = tha_attacker(500, true), *foe = tha_foe(5000);
    ward->unit_state->attack1 = armed->unit_state->attack1;
    ward->data.UnitWeapons = armed->data.UnitWeapons; /* the fixture's row has no weapon switched on */
    G_FreeEdict(armed);
    T_ASSERT(S_OrderAttack(ward, foe));
    tha_run(2000);
    T_ASSERT(foe->health.value < 5000);
    T_FEQ(ward->facing, (float)M_PI, 0.001f);
    T_EQ(tha_look_at(0, ward), foe->s.number);
    reset_entities();
    G_SetMapUnitOverrides(NULL);
}

/* The same probe: a Serpent Ward (cooldown 1.5) and a Guard Tower (0.9) whose target jumped out of range 0.6 s after the
 * attack order stayed on it until the weapon was ready, 1.6 and 1.0 s after the order. Ours let go at the backswing's
 * end. With another enemy in reach a tower still goes over to it at once (#2816). */
TEST(wc3_tower_head_aim, lost_target_is_held_until_the_weapon_is_ready) {
    static uint32_t const weapons[] = { WPN_INSTANT, WPN_MISSILE };
    FOR_LOOP(i, sizeof(weapons) / sizeof(*weapons)) {
        tha_begin();
        edict_t *tower = tha_attacker(500, true), *foe = tha_foe(5000);
        tower->unit_state->attack1.weapon = weapons[i];
        tower->unit_state->attack1.projectile.speed = 900;
        tower->unit_state->attack1.backswingPoint = 0.2f;
        uint32_t ready = 0;
        FOR_LOOP(frame, 3000 / FRAMETIME) {
            tha_run(FRAMETIME);
            ready = tower->unit_state->attack_cooldown_end_time;
            if (ready && ready - level.time <= 400) break; /* the shot is gone, the backswing over */
        }
        T_ASSERT(ready > level.time);
        foe->s.origin.x = foe->s.origin2.x = THA_X + 1600;
        gi.LinkEntity(foe);
        while (level.time + FRAMETIME < ready) {
            tha_run(FRAMETIME);
            T_EQ(tha_look_at(0, tower), foe->s.number);
        }
        tha_run(3 * FRAMETIME);
        T_EQ(tha_look_at(0, tower), 0u);
        reset_entities();
    }
}

/* Player 1 stands by the tower and sees it, with the foe in the fog: the head would point at a hidden unit. */
TEST(wc3_tower_head_aim, viewer_is_not_told_of_a_target_it_does_not_see) {
    tha_begin();
    edict_t *tower = tha_attacker(500, true), *foe = tha_foe(5000);
    edict_t *eye = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 100, THA_X - 100, 0);
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(1);
    tower->runtime.sight_radius.day = tower->runtime.sight_radius.night = 900.0f;
    eye->s.player = 1;
    eye->runtime.sight_radius.day = eye->runtime.sight_radius.night = 200.0f;
    G_SetUnitFlag(eye, UNIT_FLAG_PAUSED, true);
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
    G_FowUpdate(); /* the tower attacks what its owner sees */
    tha_run(1500);
    G_FowUpdate();
    T_ASSERT(G_FowPlayerCanSeeEntity(1, tower));
    T_ASSERT(!G_FowPlayerCanSeeEntity(1, foe));
    T_EQ(tha_look_at(0, tower), foe->s.number);
    T_EQ(tha_look_at(1, tower), 0u);
    T_EQ(tha_look_at(MAX_PLAYERS, tower), foe->s.number); /* the replay's observer, BZ_REPLAY_OBSERVER */
    G_FowShutdown();
    reset_entities();
}

TEST(wc3_tower_head_aim, ground_attack_names_the_point) {
    tha_begin();
    edict_t *tower = tha_attacker(500, true);
    vec2_t const point = { THA_FOE_X, -300 };
    tower->runtime.acquisition_range = 0;
    tower->unit_state->attack1.weapon = WPN_ARTILLERY;
    tower->unit_state->attack1.projectile.speed = 900;
    T_ASSERT(S_OrderAttackGround(tower, &point));
    tha_run(1500);
    uint32_t const at = tha_look_at(0, tower);
    T_ASSERT(at & LOOK_AT_POINT);
    vec2_t const named = LookAtPoint(at);
    T_FEQ(named.x, point.x, 2.0f);
    T_FEQ(named.y, point.y, 2.0f);
    unit_stand(tower);
    T_EQ(tha_look_at(0, tower), 0u);
    reset_entities();
}
#endif
