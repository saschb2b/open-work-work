#ifdef BZ_TESTS

#include "t_ai_cast_boulder.h"

/* #2267. Who stands up for whom. 1.29.2's creeps belong to the camp of the nearest camp leader, its first creep,
 * 831 away but not 832 (tools/parity/probes/creep-camp.j). The engine asked how far each creep's home was from the
 * home of the one that saw or was hit, so a camp split where 1.29.2's stood up as one. */
#define CC_CREEPS 5 // creeps in one scene

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

typedef enum { CC_SIGHT, CC_HIT } ccCall_t;

static void cc_world(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    G_SetTimeOfDay(12);
    G_UpdateTimeOfDay();
}

static edict_t *cc_creep(float x) {
    edict_t *creep = boulder_unit("ngno", PLAYER_NEUTRAL_AGGRESSIVE, x);
    creep->collision = 32;
    gi.LinkEntity(creep);
    return creep;
}

/* The first creep sees or is hit by the enemy. `answer` has one letter per creep: 'x' goes for it, '.' stays. */
static void cc_call(edict_t **creeps, uint32_t count, ccCall_t call, float at, cstring_t answer) {
    edict_t *foe = boulder_unit("hfoo", 0, at);
    T_ASSERT(unit_issueimmediateorder(foe, "holdposition"));
    if (call == CC_HIT) T_Damage(creeps[0], foe, 10);
    else G_UnitAcquire(creeps[0]);
    FOR_LOOP(i, count) T_EQ(S_UnitAttackTarget(creeps[i]) == foe, answer[i] == 'x');
    G_FreeEdict(foe);
}

/* Creeps made in the order of `at`, the caller first. */
static void cc_scene(float const *at, uint32_t count, ccCall_t call, float foe, cstring_t answer) {
    float const hour = G_GetTimeOfDay();
    edict_t *creeps[CC_CREEPS];
    cc_world();
    FOR_LOOP(i, count) creeps[i] = cc_creep(at[i]);
    cc_call(creeps, count, call, foe, answer);
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}
#define CC_SCENE(call, foe, answer, ...) \
    cc_scene((float const[]){ __VA_ARGS__ }, sizeof((float const[]){ __VA_ARGS__ }) / sizeof(float), call, foe, answer)

TEST(wc3_creep_camp, the_leader_gathers_creeps_within_26_cells) {
    CC_SCENE(CC_SIGHT, 300, "xx", 0, -831);
    CC_SCENE(CC_SIGHT, 300, "x.", 0, -832);
    CC_SCENE(CC_HIT, 300, "xx", 0, -700);
    CC_SCENE(CC_HIT, 300, "xx", 0, -831);
    CC_SCENE(CC_HIT, 300, "x.", 0, -832);
}

TEST(wc3_creep_camp, members_answer_each_other_across_the_whole_camp) {
    /* The leader is the third one here: both others are 800 from it and 1600 from each other. */
    float const hour = G_GetTimeOfDay();
    cc_world();
    edict_t *leader = cc_creep(-800), *west = cc_creep(-1600), *east = cc_creep(0);
    cc_call((edict_t *[]){ east, leader, west }, 3, CC_SIGHT, 300, "xxx");
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

TEST(wc3_creep_camp, a_member_gathers_nobody) {
    /* 1600 from the leader, 800 from a member: a camp of its own, and beyond the 600 of a call. */
    CC_SCENE(CC_SIGHT, 300, "xx.", 0, -800, -1600);
    CC_SCENE(CC_HIT, 300, "xx.", 0, -800, -1600);
}

TEST(wc3_creep_camp, the_nearest_leader_wins) {
    /* 550 from the caller's camp and 450 from the other: the other's. The one that only saw calls no neighbours. */
    CC_SCENE(CC_SIGHT, 300, "x..", 0, -1000, -550);
    /* The one that was hit calls everybody within 600 of it, to the edge. */
    CC_SCENE(CC_HIT, 300, "x.x", 0, -1000, -550);
    CC_SCENE(CC_HIT, 300, "x.x", 0, -1200, -632);
    CC_SCENE(CC_HIT, 300, "x..", 0, -1200, -633);
    /* As near to both: the camp that was made first. The other leader is 700 away, too far for a call. */
    CC_SCENE(CC_SIGHT, 300, "x.x", 0, -1400, -700);
}

TEST(wc3_creep_camp, a_mate_that_answers_calls_its_neighbours) {
    CC_SCENE(CC_SIGHT, 300, "xxx", 0, -800, -1432);
    CC_SCENE(CC_SIGHT, 300, "xx.", 0, -800, -1433);
    CC_SCENE(CC_HIT, 300, "xxx", 0, -800, -1432);
    /* The neighbour's own neighbour, 560 from it and of the third camp, hears nothing. */
    CC_SCENE(CC_SIGHT, -300, "xx.x.", 0, -800, -2500, -1400, -1960);
}

/* Fix (#3255): only a mate that came called its neighbours. In 1.29.2 one under an order, which stays, calls them too
 * (0xac62a0). */
TEST(wc3_creep_camp, a_mate_that_stays_calls_its_neighbours) {
    float const hour = G_GetTimeOfDay();
    vec2_t const at = { -900, 400 };
    cc_world();
    edict_t *finder = cc_creep(0), *mate = cc_creep(-800), *neighbour = cc_creep(-1432);
    T_ASSERT(unit_issueorder(mate, "move", &at));
    cc_call((edict_t *[]){ finder, mate, neighbour }, 3, CC_SIGHT, 300, "x.x");
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

/* Fix (#3255): one that a script has just removed was still there for a call, and its neighbours came for its sake. */
TEST(wc3_creep_camp, a_mate_removed_this_frame_calls_nobody) {
    float const hour = G_GetTimeOfDay();
    cc_world();
    edict_t *finder = cc_creep(0), *mate = cc_creep(-800), *neighbour = cc_creep(-1432);
    G_DeferScriptUnitRemoval(mate);
    cc_call((edict_t *[]){ finder, neighbour }, 2, CC_SIGHT, 300, "x.");
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

TEST(wc3_creep_camp, nobody_answers_from_2000_away) {
    /* 2000 between the edges of the creep, radius 32, and the enemy, 24. */
    CC_SCENE(CC_HIT, 1256, "xx", 0, -800);
    CC_SCENE(CC_HIT, 1257, "x.", 0, -800);
}

TEST(wc3_creep_camp, the_camp_outlives_its_leader) {
    FOR_LOOP(remove, 2) {
        float const hour = G_GetTimeOfDay();
        cc_world();
        edict_t *leader = cc_creep(-800), *west = cc_creep(-1600), *east = cc_creep(0);
        if (remove) G_FreeEdict(leader);
        else G_SetHealth(leader, 0), leader->die(leader, NULL);
        cc_call((edict_t *[]){ east, west }, 2, CC_SIGHT, 300, "xx");
        G_SetTimeOfDay(hour);
        G_UpdateTimeOfDay();
        reset_entities();
    }
}

/* The third creep is made 700 from the second and 1400 from where the first one died. Only its camp calls it from there
 * (tools/parity/probes/ai-creep-camps.j, scene 17). The camp took in nobody any more once the first was dead. */
TEST(wc3_creep_camp, the_next_living_creep_leads_after_the_first) {
    float const hour = G_GetTimeOfDay();
    cc_world();
    edict_t *first = cc_creep(0), *second = cc_creep(-700);
    G_SetHealth(first, 0);
    first->die(first, NULL);
    edict_t *third = cc_creep(-1400);
    cc_call((edict_t *[]){ second, third }, 2, CC_SIGHT, -400, "xx");
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

/* The last one stands 800 from the others, near enough to join their camp and too far for a call: it comes as the
 * twelfth and not as the thirteenth, which begins a camp of its own (ai-creep-camps.j, scenes 23, 26 and 27). */
TEST(wc3_creep_camp, a_camp_has_twelve_places) {
    FOR_LOOP(full, 2) {
        float const hour = G_GetTimeOfDay();
        cc_world();
        edict_t *caller = cc_creep(0);
        FOR_LOOP(i, 10 + full) cc_creep(64.0f * (i + 1));
        edict_t *last = cc_creep(-800);
        cc_call((edict_t *[]){ caller, last }, 2, CC_SIGHT, 300, full ? "x." : "xx");
        G_SetTimeOfDay(hour);
        G_UpdateTimeOfDay();
        reset_entities();
    }
}

/* A Gnoll Hut of the creeps, which cannot strike. */
static edict_t *cc_hut(float x) {
    static UnitWeapons_t const none;
    edict_t *hut = boulder_unit("ngnh", 0, x);
    hut->data.UnitWeapons = &none;
    hut->runtime.flags |= UNIT_BALANCE_BUILDING;
    hut->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    G_CreepGuardInit(hut);
    return hut;
}

/* Maps make their creeps' buildings before the creeps, so a camp round a hut is the hut's (creep-camp.j, the last rows).
 * Ours left buildings out, and the two Gnolls were strangers 1600 apart. */
TEST(wc3_creep_camp, a_hut_leads_the_creeps_round_it) {
    float const hour = G_GetTimeOfDay();
    FOR_LOOP(call, 2) {
        cc_world();
        cc_hut(-800);
        edict_t *east = cc_creep(0), *west = cc_creep(-1600);
        cc_call((edict_t *[]){ east, west }, 2, call, 300, "xx");
    }
    /* Built last it unites nobody, and hit it calls nobody. */
    cc_world();
    edict_t *east = cc_creep(0), *west = cc_creep(-1600);
    cc_hut(-800);
    cc_call((edict_t *[]){ east, west }, 2, CC_HIT, 300, "x.");
    cc_world();
    edict_t *hut = cc_hut(0), *mate = cc_creep(-800);
    cc_call((edict_t *[]){ hut, mate }, 2, CC_HIT, 300, "..");
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

/* Probes remove a map's creeps and make their own at once: those still joined the removed one's camp in 1.29.2. */
TEST(wc3_creep_camp, a_creep_removed_this_frame_still_leads) {
    float const hour = G_GetTimeOfDay();
    cc_world();
    edict_t *leader = cc_creep(-800);
    G_DeferScriptUnitRemoval(leader);
    edict_t *west = cc_creep(-1600), *east = cc_creep(0);
    G_RunDeferredFrees();
    T_ASSERT(!leader->inuse);
    cc_call((edict_t *[]){ east, west }, 2, CC_SIGHT, 300, "xx");
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

/* Where the two stand says nothing about their camp once its leader is gone. */
TEST(wc3_creep_camp, the_camp_survives_a_save) {
    cstring_t const filename = Test_TempPath("wc3-creep-camp.bin");
    float const hour = G_GetTimeOfDay();
    cc_world();
    edict_t *leader = cc_creep(-800);
    uint32_t const camp = leader->serial, west = (uint32_t)(cc_creep(-1600) - g_edicts), east = (uint32_t)(cc_creep(0) - g_edicts);
    G_FreeEdict(leader);
    T_ASSERT(WriteGame(filename));
    g_edicts[west].creep_camp = g_edicts[east].creep_camp = g_edicts[west].camp_slot = g_edicts[east].camp_slot = 0;
    T_ASSERT(ReadGame(filename));
    T_EQ(g_edicts[west].creep_camp, camp);
    T_EQ(g_edicts[west].camp_slot, 1);
    T_EQ(g_edicts[east].creep_camp, camp);
    T_EQ(g_edicts[east].camp_slot, 2);
    remove(filename);
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

TEST(wc3_creep_camp, a_creep_joins_where_it_is_given_to_the_creeps) {
    float const hour = G_GetTimeOfDay();
    cc_world();
    edict_t *east = cc_creep(0), *west = cc_creep(-1600);
    G_SetUnitPlayer(west, 0);
    west->s.origin2.x = -800;
    gi.LinkEntity(west);
    G_SetUnitPlayer(west, PLAYER_NEUTRAL_AGGRESSIVE);
    cc_call((edict_t *[]){ east, west }, 2, CC_SIGHT, 300, "xx");
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
}

#endif
