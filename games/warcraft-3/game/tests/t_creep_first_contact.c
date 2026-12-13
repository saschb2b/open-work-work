#ifdef BZ_TESTS
/* #1114. A guard sees a passing walker at night. The troll behind it wakes before either side lands a hit. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

/* A melee guard and a natural sleeper with no spells, so only the idle scan can start the fight. */
static edict_t *contact_unit(float x, uint32_t owner, float size, bool sleeps) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    u->s.player = owner;
    u->svflags |= SVF_MONSTER;
    u->movetype = MOVETYPE_STEP;
    u->stand = unit_stand;
    u->die = unit_die;
    u->collision = size;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 220;
    u->unitinfo.MoveSpeed = 270;
    unit_stand(u);
    gi.LinkEntity(u);
    if (owner == PLAYER_NEUTRAL_AGGRESSIVE) {
        u->unit_state->attack1.type = ATK_NORMAL;
        u->unit_state->attack1.range = 90;
        u->unit_state->attack1.cooldown = 1;
        u->unit_state->attack1.damageBase = 10;
        u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
        u->runtime.acquisition_range = 500;
        ((sleep_t *)G_AddSleep(u))->can_sleep = sleeps;
        u->think = monster_think;
        G_CreepGuardInit(u);
        ai_stand(u);
    }
    return u;
}

/* One scan interval ends before the melee guard can reach its target. */
static void contact_trial(float gap, float size, float behind, bool acquire, bool wake) {
    stbIniCache_t const misc = game.config.misc;
    float const hour = G_GetTimeOfDay();
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, "[Misc]\nCreepCampPathingCellDistance=26\nCreepCallForHelp=600\n");
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    edict_t *mate = contact_unit(-behind, PLAYER_NEUTRAL_AGGRESSIVE, 31, true);
    edict_t *guard = contact_unit(0, PLAYER_NEUTRAL_AGGRESSIVE, 32, false);
    edict_t *walker = contact_unit(gap, 0, size, false);
    T_ASSERT(G_UnitIsSleeping(mate));
    FOR_LOOP(i, 300 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_EQ(guard->goalentity == walker, acquire);
    T_EQ(mate->goalentity == walker, wake);
    T_EQ(G_UnitIsSleeping(mate), !wake);
    T_FEQ(walker->health.value, 220, 0.01f);
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = misc;
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
    setup_test_world();
}

TEST(wc3_creep_first_contact, guard_measures_acquisition_between_collision_edges) {
    contact_trial(548, 16, 384, true, true);
    contact_trial(549, 16, 384, false, false);
    contact_trial(563, 31, 384, true, true);
    contact_trial(564, 31, 384, false, false);
    contact_trial(564, 32, 384, true, true);
    contact_trial(565, 32, 384, false, false);
}

TEST(wc3_creep_first_contact, idle_guard_alerts_its_camp_before_damage) {
    contact_trial(450, 16, 384, true, true);
    contact_trial(450, 16, 831, true, true);
    contact_trial(450, 16, 832, true, false);
}
#endif
