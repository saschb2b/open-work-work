#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define WATER_ABILITY MAKEFOURCC('A', 'H', 'w', 'e')
#define WATER_BUFF MAKEFOURCC('B', 'H', 'w', 'e')
#define WOLF_ABILITY MAKEFOURCC('A', 'O', 's', 'f')
#define SPLIT_ABILITY MAKEFOURCC('A', 'N', 'e', 'f')

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

static edict_t *expiry_unit(uint32_t type, uint32_t ability, edict_t *owner) {
    edict_t *unit = alloc_test_unit(type, 128.0f, 64.0f);
    unit->die = unit_die;
    unit->summon_ability = ability;
    unit->owner = owner;
    G_SetHealth(unit, 100.0f);
    S_SpellApplyTimedLife(unit, 1, 1.0f);
    return unit;
}

static uint32_t expiry_deaths(edict_t const *unit) {
    uint32_t deaths = 0;
    for (uint32_t i = level.events.read; i != level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type == EVENT_UNIT_DEATH && event->edict == unit) deaths++;
    }
    return deaths;
}

TEST(wc3_summon_expiry, water_elemental_loses_its_buff_when_timed_life_expires) {
    reset_entities(); setup_test_world(); level.time = 1000;
    edict_t *unit = expiry_unit(MAKEFOURCC('h', 'w', 't', '1'), WATER_ABILITY, NULL);
    unit_addstatus(unit, "BHwe", 1);
    level.time += 999;
    unit_updatestatuses(unit);
    T_ASSERT(!M_IsDead(unit));
    T_EQ(G_UnitStatusLevel(unit, WATER_BUFF), 1u);

    level.time++;
    unit_updatestatuses(unit);
    T_ASSERT(unit->inuse && M_IsDead(unit));
    T_ASSERT(!(unit->s.renderfx & RF_HIDDEN));
    T_EQ(G_UnitStatusLevel(unit, WATER_BUFF), 0u);
    T_EQ(expiry_deaths(unit), 1u);
}

TEST(wc3_summon_expiry, spirit_wolf_remains_hidden_and_dead_after_expiry) {
    reset_entities(); setup_test_world(); level.time = 1000;
    edict_t *unit = expiry_unit(MAKEFOURCC('o', 's', 'w', '1'), WOLF_ABILITY, NULL);
    uint32_t const serial = unit->serial;
    unit->think = monster_think;
    unit->aiflags |= AI_SUMMON_EXPLODES_ON_DEATH;
    level.time += 1000;
    G_RunEntities();
    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(unit->inuse && M_IsDead(unit));
    T_EQ(unit->serial, serial);
    T_ASSERT(unit->s.renderfx & RF_HIDDEN);
    T_EQ(expiry_deaths(unit), 1u);
}

TEST(wc3_summon_expiry, split_deadline_publishes_deaths_and_retains_spirit_handles) {
    static uint32_t const spirit_types[] = {
        MAKEFOURCC('n', 'p', 'n', '1'), MAKEFOURCC('n', 'p', 'n', '2'), MAKEFOURCC('n', 'p', 'n', '3'),
    };
    edict_t *spirits[sizeof(spirit_types) / sizeof(*spirit_types)];
    uint32_t serials[sizeof(spirit_types) / sizeof(*spirit_types)];

    reset_entities(); setup_test_world(); level.time = 1000;
    edict_t *hero = alloc_test_unit(MAKEFOURCC('N', 'p', 'b', 'm'), 0.0f, 0.0f);
    edict_t *controller = S_SpellIdentityThinker(hero, SPLIT_ABILITY, NULL);
    T_NOT_NULL(controller);
    if (!controller) return;
    hero->s.renderfx |= RF_HIDDEN;
    hero->aiflags |= AI_SOUL_TRAPPED;
    controller->think = brewmaster_split_think;
    controller->freetime = G_Time() + 1000;
    FOR_LOOP(i, sizeof(spirit_types) / sizeof(*spirit_types)) {
        spirits[i] = expiry_unit(spirit_types[i], SPLIT_ABILITY, hero);
        spirits[i]->think = monster_think;
        serials[i] = spirits[i]->serial;
    }
    level.time = controller->freetime;
    G_RunEntities();
    level.time += 2 * FRAMETIME;
    G_RunEntities();
    T_ASSERT(hero->inuse && !M_IsDead(hero) && !(hero->s.renderfx & RF_HIDDEN));
    FOR_LOOP(i, sizeof(spirit_types) / sizeof(*spirit_types)) {
        T_ASSERT(spirits[i]->inuse && M_IsDead(spirits[i]));
        T_EQ(spirits[i]->serial, serials[i]);
        T_ASSERT(spirits[i]->s.renderfx & RF_HIDDEN);
        T_EQ(expiry_deaths(spirits[i]), 1u);
    }
}
#endif
