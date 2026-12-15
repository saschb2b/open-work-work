#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

static UnitWeapons_t const lsm_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const lsm_still = { .healthRegenType = "none" };

static void lsm_tick(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
}

/* A custom swarm with a 90-unit shot taking four steps, the first on the launch frame (#1538). */
static void lsm_flight(float point, bool recycle) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    edict_t *lord = alloc_test_unit(MAKEFOURCC('U','c','r','l'), 0, 0);
    edict_t *ctrl = G_Spawn(), *bug = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 200, 0);
    edict_t *foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 290, 0);
    lord->health.max_value = foe->health.max_value = foe->health.value = 500;
    lord->health.value = 300;
    bug->health.max_value = bug->health.value = 100;
    lord->s.player = bug->s.player = 0;
    foe->s.player = 1;
    foe->svflags |= SVF_MONSTER;
    foe->targtype = TARG_GROUND;
    foe->unit_state->armor_value = 0;
    foe->data.UnitBalance = lord->data.UnitBalance = bug->data.UnitBalance = (UnitBalance_t *)&lsm_still;
    ctrl->owner = bug->owner = lord;
    locustSwarm_t *swarm = G_AddLocustSwarm(ctrl);
    swarm->active = true;
    swarm->caster_spawn_time = lord->spawn_time;
    swarm->area = 600;
    swarm->return_threshold = 20;
    swarm->heal_factor = 0.75f;
    locustMember_t *member = G_AddLocustMember(bug);
    member->controller = ctrl;
    member->controller_spawn_time = ctrl->spawn_time;
    member->state = 2;
    member->target = foe;
    member->target_spawn_time = foe->spawn_time;
    member->damage_credit = 25;
    bug->think = locust_member_think;
    bug->unitinfo.MoveSpeed = 200;
    bug->data.UnitWeapons = (UnitWeapons_t *)&lsm_weapons;
    bug->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
        .weapon = WPN_MISSILE, .damageBase = 15, .range = 100, .damagePoint = point, .projectile.speed = 250);
    lsm_tick();
    T_FEQ(foe->health.value, 500, 0.01f);
    if (point) {
        T_ASSERT(member->target == foe);
        T_EQ(G_ScriptCurrentOrderId(bug), G_OrderId("attackonce"));
        lsm_tick();
        T_ASSERT(member->target == foe);
        lsm_tick();
    }
    T_ASSERT(!member->target);
    T_EQ(G_ScriptCurrentOrderId(bug), 0u);
    edict_t *shot = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->missile && ent->owner == bug) shot = ent;
    T_NOT_NULL(shot);
    if (!shot) return;
    T_ASSERT(shot->goalentity == foe);
    if (recycle) foe->spawn_time++;
    else {
        cstring_t file = Test_TempPath("locust-shot.bin");
        T_ASSERT(WriteGame(file));
        T_ASSERT(ReadGame(file));
        remove(file);
        member = G_GetLocustMember(bug);
        T_ASSERT(shot->owner == bug && shot->goalentity == foe);
    }
    lsm_tick();
    T_ASSERT(bug->s.origin.x < 200);
    lsm_tick();
    T_FEQ(foe->health.value, 500, 0.01f);
    T_FEQ(member->damage_credit, 25, 0.01f);
    lsm_tick();
    T_FEQ(foe->health.value, recycle ? 500 : 485, 0.01f);
    T_FEQ(member->damage_credit, recycle ? 25 : 40, 0.01f);
    FOR_LOOP(i, 5) lsm_tick();
    T_FEQ(lord->health.value, recycle ? 318.75f : 330, 0.01f);
    T_FEQ(member->damage_credit, 0, 0.01f);
}

TEST(wc3_spell, locust_missile_returns_during_saved_flight) { lsm_flight(0.2f, false); }
TEST(wc3_spell, locust_missile_zero_point_rejects_reused_target) { lsm_flight(0, true); }
#endif
