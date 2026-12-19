#ifdef BZ_TESTS
/*
 * t_hit_on_errand.c - a unit hit on its way to an ordered job goes on with it (issue #2982). 1.29.2 (hit-on-errand.j)
 * walked on to a building site, a repair, a tree, a mine, its Town Hall, a transport, an item and the unit it follows,
 * computer's or player's. Only a patrol and an attack-move turned on the attacker, as an idle unit does. Ours answered
 * on every walk but a plain Move, so a worker hit once never built.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "guard_terrain.h"

void SP_monster_tree(edict_t *self);

#define HOE_WALK 8 // frames on the way before the hit
#define HOE_AFTER 10 // frames from the hit to the look

typedef enum { HOE_MOVE, HOE_BUILD, HOE_REPAIR, HOE_LUMBER, HOE_ITEM, HOE_FOLLOW, HOE_PATROL, HOE_ATTACK_MOVE, HOE_IDLE } hoeJob_t;

static struct { cstring_t name; uint32_t type; bool answers; } const hoe_errands[] = {
    [HOE_MOVE] = { "move", MAKEFOURCC('h','f','o','o'), false },
    [HOE_BUILD] = { "build", MAKEFOURCC('h','p','e','a'), false },
    [HOE_REPAIR] = { "repair", MAKEFOURCC('h','p','e','a'), false },
    [HOE_LUMBER] = { "lumber", MAKEFOURCC('h','p','e','a'), false },
    [HOE_ITEM] = { "item", MAKEFOURCC('H','p','a','l'), false },
    [HOE_FOLLOW] = { "follow", MAKEFOURCC('h','f','o','o'), false },
    [HOE_PATROL] = { "patrol", MAKEFOURCC('h','f','o','o'), true },
    [HOE_ATTACK_MOVE] = { "attack-move", MAKEFOURCC('h','f','o','o'), true },
    [HOE_IDLE] = { "idle", MAKEFOURCC('h','f','o','o'), true },
};

/* The fixture has no UnitWeapons.slk: a melee weapon that reaches ground units, and the walk. */
static void hoe_arm(edict_t *unit) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    unit->data.UnitWeapons = &weapons;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->targtype = TARG_GROUND;
    unit->runtime.acquisition_range = 500;
    unit->health.value = unit->health.max_value = 500;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 5,
        .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .range = 90.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
}

static void hoe_frames(uint32_t count) {
    FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame();
}

static edict_t *hoe_unit(uint32_t type, float x) {
    edict_t *unit = SP_SpawnAtLocation(type, 0, &MAKE(vec2_t, x, 0));
    unit->stand(unit);
    hoe_arm(unit);
    return unit;
}

static edict_t *hoe_tree(float x) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, 0);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    return tree;
}

/* Sends the unit east to its job, 1300 away. */
static bool hoe_send(edict_t *unit, hoeJob_t job) {
    vec2_t const there = { 704, 0 };
    edict_t *target;
    switch (job) {
    case HOE_MOVE: return unit_issueorder(unit, "move", &there);
    case HOE_PATROL: return unit_issueorder(unit, "patrol", &there);
    case HOE_ATTACK_MOVE: return unit_issueorder(unit, "attack", &there);
    case HOE_BUILD: return G_IssueBuildOrder(unit, MAKEFOURCC('h','h','o','u'), &there);
    case HOE_LUMBER: return unit_issuetargetorder(unit, "harvest", hoe_tree(there.x));
    case HOE_FOLLOW: return unit_issuetargetorder(unit, "smart", hoe_unit(MAKEFOURCC('h','f','o','o'), there.x));
    case HOE_REPAIR:
        target = alloc_test_unit(MAKEFOURCC('h','h','o','u'), there.x, 0);
        target->s.player = 0, target->svflags |= SVF_MONSTER, target->targtype = TARG_STRUCTURE;
        target->health.max_value = 500, target->health.value = 200;
        return unit_issuetargetorder(unit, "repair", target);
    case HOE_ITEM:
        target = alloc_test_unit(MAKEFOURCC('r','a','t','f'), there.x, 0);
        SP_SpawnItem(target), gi.LinkEntity(target);
        return unit_issuetargetorder(unit, "smart", target);
    default: return true;
    }
}

/* Sends a unit on the errand, hits it from behind on the way and looks where it goes. */
static void hoe_run(hoeJob_t job) {
    static UnitProfile_t const profile = { .builds = "hhou" };
    bool const answers = hoe_errands[job].answers;
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    edict_t *unit = hoe_unit(hoe_errands[job].type, -600);
    if (job == HOE_BUILD) unit->data.UnitProfile = &profile;
    bool const sent = hoe_send(unit, job);
    if (!sent) fprintf(stderr, "hit on errand: %s was refused\n", hoe_errands[job].name);
    T_ASSERT(sent);
    hoe_frames(HOE_WALK);
    float const x = unit->s.origin2.x;
    T_EQ(x > -600.0f, job != HOE_IDLE);
    edict_t *foe = hoe_unit(MAKEFOURCC('h','f','o','o'), x - 150.0f);
    foe->s.player = 1;
    G_PauseUnit(foe, true);
    uint32_t const order = G_ScriptCurrentOrderId(unit);
    T_Damage(unit, foe, 5.0f);
    hoe_frames(HOE_AFTER);
    bool const answered = unit->goalentity == foe && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
    if (answered != answers)
        fprintf(stderr, "hit on errand: %s went from %.0f to %.0f%s\n", hoe_errands[job].name, x, unit->s.origin2.x,
                answered ? " to fight" : "");
    T_EQ(answered, answers);
    T_EQ(unit->s.origin2.x > x, !answers);
    T_EQ(G_ScriptCurrentOrderId(unit), order);
    reset_entities();
}

TEST(wc3_hit_on_errand, only_an_idle_patrolling_or_attack_moving_unit_turns_on_its_attacker) {
    FOR_LOOP(job, sizeof(hoe_errands) / sizeof(*hoe_errands)) hoe_run((hoeJob_t)job);
}
#endif
