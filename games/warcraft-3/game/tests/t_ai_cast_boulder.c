#ifdef BZ_TESTS

/* #1125. Check the Rock Golem's first cast turn as an enemy passes, attacks or holds position. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const boulder_data[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ACtb\"\nC;X2;K\"ACtb\"\nC;X3;K\"air,ground,organic,enemy,neutral\"\n"
    "C;X4;K75\nC;X5;K8\nC;X6;K800\nC;X7;K100\nC;X8;K2\nC;X9;K2\nC;X10;K\"BPSE\"\nE\n";

static edict_t *boulder_unit(cstring_t type, uint32_t owner, float x) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *u = alloc_test_unit(FS_SLKKey(type), x, 0);
    u->s.player = owner;
    u->svflags |= SVF_MONSTER;
    u->movetype = MOVETYPE_STEP;
    u->stand = unit_stand;
    u->die = unit_die;
    u->think = monster_think;
    u->collision = 24;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 420;
    u->unitinfo.MoveSpeed = 270;
    u->runtime.acquisition_range = 500;
    u->data.UnitWeapons = &weapons;
    u->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 90, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit_stand(u);
    gi.LinkEntity(u);
    if (owner == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(u);
    return u;
}

typedef enum { BOULDER_ALONE, BOULDER_CAMP, BOULDER_AWAKE } boulderCamp_t;

static void boulder_scene(cstring_t type, float life, bool night, boulderCamp_t camp, bool cast, cstring_t order) {
    static UnitAbilities_t const skills = { .abilList = "ACtb" };
    static UnitBalance_t const hero = { .strength = 20 }, worker = { .type = "peon" };
    slkTestData_t *rows = parse_slk_string(boulder_data), *old;
    float const hour = G_GetTimeOfDay();
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    G_SetTimeOfDay(night ? game.constants.duskTimeGameHours : 12);
    G_UpdateTimeOfDay();
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *golem = boulder_unit("ngst", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    golem->mana.value = golem->mana.max_value = 400;
    golem->data.UnitAbilities = &skills;
    if (camp != BOULDER_ALONE) {
        edict_t *troll = boulder_unit("nftb", PLAYER_NEUTRAL_AGGRESSIVE, -120);
        G_AddSleep(troll)->can_sleep = camp == BOULDER_CAMP;
        ai_stand(troll);
    }
    edict_t *target = boulder_unit(type, 0, 360);
    if (!strcmp(type, "Hpal")) target->data.UnitBalance = &hero;
    if (!strcmp(type, "hpea")) target->data.UnitBalance = &worker;
    target->health.value = target->health.max_value = life;
    if (!order) order_move(target, Waypoint_add(&MAKE(vec2_t, 360, 1200)));
    else if (!strcmp(order, "attack")) T_ASSERT(unit_issuetargetorder(target, order, golem));
    else T_ASSERT(unit_issueimmediateorder(target, order));
    FOR_LOOP(i, 6) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    T_EQ(S_UnitAttackTarget(golem), target);
    T_EQ(golem->mana.value, cast ? 325 : 400);
    if (!order && !cast) T_ASSERT(unit_is_walking(target));
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

static void boulder_pass(cstring_t type, float life, bool night, boulderCamp_t camp, bool cast) {
    boulder_scene(type, life, night, camp, cast, NULL);
}

TEST(wc3_ai_cast_boulder, shore_camp_at_night) {
    boulder_pass("hpea", 220, true, BOULDER_CAMP, false);
    boulder_pass("hfoo", 420, true, BOULDER_CAMP, false);
    boulder_pass("Hpal", 650, true, BOULDER_CAMP, true);
    boulder_pass("hpea", 220, true, BOULDER_AWAKE, true);
}

TEST(wc3_ai_cast_boulder, shore_camp_by_day) {
    boulder_pass("hpea", 220, false, BOULDER_CAMP, true);
    boulder_pass("hfoo", 420, false, BOULDER_CAMP, false);
    boulder_pass("Hpal", 650, false, BOULDER_CAMP, true);
}

TEST(wc3_ai_cast_boulder, alone_the_golem_opens_with_melee) {
    boulder_pass("hpea", 220, false, BOULDER_ALONE, false);
    boulder_pass("hfoo", 420, false, BOULDER_ALONE, false);
    boulder_pass("Hpal", 650, false, BOULDER_ALONE, false);
}

TEST(wc3_ai_cast_boulder, passing_footmen_at_different_life) {
    boulder_pass("hfoo", 149, false, BOULDER_CAMP, false);
    boulder_pass("hfoo", 150, false, BOULDER_CAMP, true);
    boulder_pass("hfoo", 250, false, BOULDER_CAMP, true);
    boulder_pass("hfoo", 251, false, BOULDER_CAMP, false);
}

TEST(wc3_ai_cast_boulder, attack_and_hold_use_the_same_life_band) {
    cstring_t const orders[] = { "attack", "holdposition" };
    FOR_LOOP(i, 2) {
        boulder_scene("hfoo", 103, false, BOULDER_CAMP, false, orders[i]);
        boulder_scene("hfoo", 149, false, BOULDER_CAMP, false, orders[i]);
        boulder_scene("hfoo", 150, false, BOULDER_CAMP, true, orders[i]);
        boulder_scene("hfoo", 250, false, BOULDER_CAMP, true, orders[i]);
        boulder_scene("hfoo", 251, false, BOULDER_CAMP, false, orders[i]);
        boulder_scene("hfoo", 420, false, BOULDER_CAMP, false, orders[i]);
    }
}

#endif
