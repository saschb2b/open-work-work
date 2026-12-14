#ifdef BZ_TESTS
/* A player's standing unit acquires between the two bodies' edges, as a creep does (crowd-melee.md, measured with
 * tools/parity/probes/acquire-walk-in-player.j: 1.29.2's Footman of acquisition range 500 took Peasants walking in
 * up to 536 away, centre to centre). Open Work Work measured centres for every unit but a camp's creep, so a back
 * rank of 24 Footmen waited for an enemy 62 nearer than 1.29.2's and four of its twelve stood out of the fight. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

/* A standing Footman of `owner`, body radius `size`, with a melee weapon, so only the idle scan can start a fight. */
static edict_t *iae_unit(float x, uint32_t owner, float size) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    u->s.player = owner;
    u->svflags |= SVF_MONSTER;
    u->movetype = MOVETYPE_STEP;
    u->stand = unit_stand;
    u->die = unit_die;
    u->collision = size;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 420;
    u->unitinfo.MoveSpeed = 270;
    u->unit_state->attack1.type = ATK_NORMAL;
    u->unit_state->attack1.range = 90;
    u->unit_state->attack1.cooldown = 1;
    u->unit_state->attack1.damageBase = 10;
    u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    u->runtime.acquisition_range = 500;
    unit_stand(u);
    gi.LinkEntity(u);
    u->think = monster_think;
    ai_stand(u);
    return u;
}

/* Whether player 1's standing Footman at 0 has taken player 0's standing unit `gap` east after 0.6 s: one scan. */
static bool iae_acquires(float gap, float size) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    edict_t *scan = iae_unit(0, 1, 31);
    edict_t *foe = iae_unit(gap, 0, size);
    foe->runtime.acquisition_range = 0;
    FOR_LOOP(i, 600 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    bool const took = scan->goalentity == foe;
    reset_entities();
    setup_test_world();
    return took;
}

TEST(wc3_idle_acquire_edges, a_players_standing_footman_reaches_the_enemys_edge) {
    T_ASSERT(iae_acquires(547, 16));
    T_ASSERT(!iae_acquires(548, 16));
    T_ASSERT(iae_acquires(562, 31));
    T_ASSERT(!iae_acquires(563, 31));
}

TEST(wc3_idle_acquire_edges, an_enemy_inside_the_range_is_taken) {
    T_ASSERT(iae_acquires(300, 31));
}
#endif
