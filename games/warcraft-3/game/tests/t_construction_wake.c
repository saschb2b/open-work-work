#ifdef BZ_TESTS

/* A building started beside a sleeping camp wakes it. Units\MiscData.txt has BuildingPlacementNotifyRadius ("Radius
 * of creep notification when a new building gets placed", 600 in 1.29.2) with no daytime condition. The notice asked
 * a creep's abilities before waking it, and natural sleep answers A_NO_ACQUIRE, so a camp asleep at night slept on
 * beside a new Barracks. Sleep cast as a spell (BUsl) is a disable, not natural sleep, and keeps the creep down. */

#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

/* A building started at the origin by player 0, one creep anchored 400 from it and one 700 from it. */
typedef struct {
    edict_t *building, *near, *far;
    stbIniCache_t misc;
    float hour;
} buildCamp_t;

static edict_t *build_unit(float x, float y, uint32_t owner) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 100.0f;
    ent->targtype = TARG_GROUND;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->stand = unit_stand;
    ent->die = unit_die;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static edict_t *build_creep(float x, float y, bool sleeps) {
    edict_t *ent = build_unit(x, y, PLAYER_NEUTRAL_AGGRESSIVE);
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = 30;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE;
    ent->runtime.acquisition_range = 200; /* what a melee map's script gives a camp; the building stays outside it */
    ((sleep_t *)G_AddSleep(ent))->can_sleep = sleeps;
    G_CreepGuardInit(ent);
    ai_stand(ent);
    return ent;
}

static void build_camp(buildCamp_t *f) {
    reset_entities(); setup_test_world(); level.time = 1000;
    f->misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    f->hour = G_GetTimeOfDay();
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].ps.stats[WC3_PLAYERSTATE_NO_CREEP_SLEEP] = 0;
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* an empty slot is nobody's enemy */
    f->building = build_unit(0, 0, 0);
    f->building->targtype = TARG_STRUCTURE;
    f->building->collision = 32.0f;
    f->building->runtime.flags |= UNIT_BALANCE_BUILDING;
    f->near = build_creep(0, -400, true);
    f->far = build_creep(0, 700, true);
}

static void build_camp_done(buildCamp_t *f) {
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f->misc;
    G_SetTimeOfDay(f->hour);
    G_UpdateTimeOfDay();
    reset_entities(); setup_test_world();
}

static bool build_attacks(edict_t const *creep, edict_t const *target) {
    return creep->goalentity == target && creep->currentmove && creep->currentmove->proc == CAbilityAttack &&
        creep->orders->creep_guard_phase == CREEP_GUARD_COMBAT && !G_UnitIsSleeping(creep);
}

TEST(wc3_construction_wake, started_building_wakes_the_sleeping_camp_in_range) {
    buildCamp_t f;
    build_camp(&f);
    T_ASSERT(G_UnitIsSleeping(f.near));
    T_ASSERT(G_UnitIsSleeping(f.far));
    G_CreepGuardConstructionStarted(f.building);
    T_ASSERT(build_attacks(f.near, f.building)); /* anchored 400 away, inside BuildingPlacementNotifyRadius (600) */
    T_ASSERT(G_UnitIsSleeping(f.far));            /* anchored 700 away */
    T_ASSERT(!f.far->goalentity);
    build_camp_done(&f);
}

TEST(wc3_construction_wake, spell_sleep_keeps_its_creep_down) {
    buildCamp_t f;
    edict_t *spell;
    build_camp(&f);
    spell = build_creep(400, 0, false);
    T_ASSERT(unit_addtimedstatus(spell, "BUsl", 1, 60.0f));
    T_ASSERT(unit_hasstatusstate(spell, WC3_STATUS_STATE_SLEEPING));
    G_CreepGuardConstructionStarted(f.building);
    T_ASSERT(build_attacks(f.near, f.building));
    T_ASSERT(unit_hasstatusstate(spell, WC3_STATUS_STATE_SLEEPING));
    T_ASSERT(!build_attacks(spell, f.building));
    T_ASSERT(!spell->goalentity);
    build_camp_done(&f);
}

#endif
