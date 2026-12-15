#ifdef BZ_TESTS
#include "t_utils.h"

/* The Necropolis in combat-death.j still exists 32.92 seconds after the kill in 1.29.2.
 * The three-second death and thirty-second structure decay run in sequence. */
TEST(wc3_structure_decay, authored_death_does_not_spend_the_first_decay_tick) {
    static UnitData_t const data = { .id = MAKEFOURCC('u','n','p','l'), .death = 3.0f, .deathType = 2 };
    static UnitBalance_t const balance = { .isBuilding = true, .maxHealth = 1500 };
    reset_entities();
    setup_test_world();
    float const old = game.constants.structureDecayTime;
    game.constants.structureDecayTime = 30.0f;
    level.time = 1000;
    edict_t *unit = alloc_test_unit(data.id, 0, 0);
    unit->s.player = 0;
    unit->s.flags |= EF_BUILDING;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand;
    unit->die = unit_die;
    unit->think = monster_think;
    unit->data.UnitData = &data;
    unit->data.UnitBalance = &balance;
    unit_die(unit, NULL);
    while (level.time < 34000) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (level.time == 4000) {
            T_ASSERT(unit->inuse);
            T_FEQ(unit->wait, 30.0f, 0.001f);
        }
        if (level.time == 34000 - FRAMETIME) T_ASSERT(unit->inuse);
    }
    T_ASSERT(!unit->inuse);
    reset_entities();
    game.constants.structureDecayTime = old;
}
#endif
