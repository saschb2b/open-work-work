#ifdef BZ_TESTS
/* #1181. 1.29.2's Neutral Hostile Footman made by script after main() attack-moved at a computer's Town Hall or Farm
 * from 1100 to 1470 away, by day and at night, on its acquisition scan; never from 1475, never at a standing enemy
 * unit, and a Footman made inside main() (a camp creep) never did (build/probe attacknhA to attacknhF,
 * neutral-creep-guard.md). The engine's creeps ignored structures beyond their acquisition range. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define CSW_HALL_OWNER 1 // player slot; the computer whose structure stands at the origin
#define CSW_RUN_MS 1000 // ms; two acquisition cycles

/* A live unit of `owner` at (x, 0): a structure, a Neutral Hostile Footman or an enemy Footman. */
static edict_t *csw_unit(uint32_t class_id, float x, uint32_t owner, bool structure) {
    edict_t *u = alloc_test_unit(class_id, x, 0);
    u->s.player = owner;
    u->svflags |= SVF_MONSTER;
    u->movetype = structure ? MOVETYPE_NONE : MOVETYPE_STEP;
    u->stand = unit_stand, u->die = unit_die;
    u->collision = structure ? 128 : 16;
    u->targtype = structure ? TARG_STRUCTURE : TARG_GROUND;
    u->health.value = u->health.max_value = structure ? 1500 : 420;
    if (structure) u->runtime.flags |= UNIT_BALANCE_BUILDING;
    u->unitinfo.MoveSpeed = 270;
    unit_stand(u);
    gi.LinkEntity(u);
    if (owner == PLAYER_NEUTRAL_AGGRESSIVE) {
        u->unit_state->attack1.type = ATK_NORMAL;
        u->unit_state->attack1.range = 90;
        u->unit_state->attack1.cooldown = 1;
        u->unit_state->attack1.damageBase = 12;
        u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE;
        u->runtime.acquisition_range = 500;
        u->think = monster_think;
        G_CreepGuardInit(u);
        ai_stand(u);
    }
    return u;
}

/* A Neutral Hostile Footman `dist` west of a computer's `target` (a Town Hall, or a Footman when !structure), its camp
 * rank `tier`: does it attack-move at the target's spot within CSW_RUN_MS? */
static bool csw_walks(float dist, uint8_t tier, bool structure) {
    bool walked;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[CSW_HALL_OWNER].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    csw_unit(structure ? MAKEFOURCC('h', 't', 'o', 'w') : MAKEFOURCC('h', 'f', 'o', 'o'), 0, CSW_HALL_OWNER, structure);
    edict_t *creep = csw_unit(MAKEFOURCC('h', 'f', 'o', 'o'), -dist, PLAYER_NEUTRAL_AGGRESSIVE, false);
    creep->camp_tier = tier;
    FOR_LOOP(i, CSW_RUN_MS / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    walked = creep->orders->attackmove_waypoint && fabsf(creep->orders->attackmove_origin.x) < 1.0f;
    reset_entities();
    setup_test_world();
    return walked;
}

TEST(wc3_creep_structure_walk, a_creep_made_after_main_walks_at_a_structure_within_1470) {
    T_ASSERT(csw_walks(1250, 0, true));
    T_ASSERT(csw_walks(1470, 0, true));
    T_ASSERT(!csw_walks(1475, 0, true));
    T_ASSERT(!csw_walks(1700, 0, true));
}

TEST(wc3_creep_structure_walk, a_camp_creep_does_not) {
    T_ASSERT(!csw_walks(1250, 1, true));
}

TEST(wc3_creep_structure_walk, a_standing_enemy_unit_out_of_acquisition_range_draws_no_walk) {
    T_ASSERT(!csw_walks(1250, 0, false));
}
#endif
