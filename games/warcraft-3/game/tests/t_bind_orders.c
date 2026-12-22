#ifdef BZ_TESTS
/*
 * What a unit that is held keeps of its order (#2139), as 1.29.2's player units did under a net, Entangling Roots,
 * Purge and Cyclone (tools/parity/probes/hold-keeps-order.j and net-on-workers.j, docs/games/warcraft-3/held-orders.md).
 * A net took the goal away under whatever its victim did: a Peasant caught between two chops crashed the game.
 */
#include "t_utils.h"
#include "../units/script_order.h"

void SP_monster_tree(edict_t *self);

#define BO_CELLS 128 // pathing cells per side of the open test map, 4096 world units
#define BO_HELD 30 // server frames of 100 ms each hold of bo_slk lasts, but Purge, whose pause is that long
#define BO_FAR 1500.0f // world units; a walk no test comes to the end of
#define BO_NET MAKEFOURCC('A','e','n','s') // rawcode; Ensnare
#define BO_ROOTS MAKEFOURCC('A','E','e','r') // rawcode; Entangling Roots
#define BO_PURGE MAKEFOURCC('A','p','g','2') // rawcode; the Shaman's Purge, which starts with a pause
#define BO_CYCLONE MAKEFOURCC('A','c','y','c') // rawcode; Cyclone

/* Every hold for 3 s, not the 12 to 20 s of 1.29.2's rows, and Purge's pause as long. Roots do no damage. */
static char const bo_slk[] =
    "ID;PWXL;N;E\nB;X12;Y8;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataA1\"\nC;X10;K\"DataB1\"\nC;X11;K\"DataC1\"\nC;X12;K\"DataD1\"\n"
    "C;Y2;X1;K\"Aens\"\nC;X2;K\"Aens\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K500\nC;X6;K3\nC;X7;K3\n"
    "C;X8;K\"Bena,Beng\"\n"
    "C;Y3;X1;K\"AEer\"\nC;X2;K\"AEer\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K800\nC;X6;K3\nC;X7;K3\nC;X8;K\"BEer\"\n"
    "C;Y4;X1;K\"Apg2\"\nC;X2;K\"Aprg\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K700\nC;X6;K9\nC;X7;K9\nC;X8;K\"Bprg\"\n"
    "C;X9;K5\nC;X12;K3\n"
    "C;Y5;X1;K\"Acyc\"\nC;X2;K\"Acyc\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K600\nC;X6;K3\nC;X7;K3\n"
    "C;X8;K\"Bcyc,Bcy2\"\nC;X9;K1\n"
    "C;Y6;X1;K\"Ahar\"\nC;X2;K\"Ahar\"\nC;X3;K1\nC;X4;K\"tree,alive,dead\"\nC;X5;K116\nC;X6;K1.1\nC;X9;K1\nC;X10;K10\n"
    "C;X11;K10\n"
    "C;Y7;X1;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K1\nC;X4;K\"friend,ground,structure\"\nC;X5;K50\nC;X9;K0.35\nC;X10;K1.5\n"
    "C;Y8;X1;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nE\n";

static testSeq_t const bo_seqs[] = {
    { "Stand", 0, 500 },
    { "Walk", 1000, 1500 },
    { "Attack", 2000, 2500, true },
};

static uint8_t bo_pathmap[BO_CELLS * BO_CELLS];
static slkTestData_t *bo_rows, *bo_old;
static char bo_seen[128]; /* the unit's order events since bo_hold or bo_run began: o, p or t and the order's id */

static edict_t *bo_unit(uint32_t class_id, uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(class_id, x, y);
    ent->s.player = player, ent->collision = 16.0f, ent->targtype = TARG_GROUND, ent->svflags |= SVF_MONSTER;
    ent->health.value = ent->health.max_value = 1000.0f;
    ent->movetype = MOVETYPE_STEP, ent->unitinfo.MoveSpeed = 270.0f, ent->unitinfo.TurnSpeed = 0.6f;
    ent->die = unit_die, ent->think = monster_think, ent->animation_speed = 1;
    ent->s.model = test_register_model("bind_orders", bo_seqs, sizeof(bo_seqs) / sizeof(bo_seqs[0]));
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

/* An open world with one unit of player 0 at its middle. */
static edict_t *bo_begin(uint32_t class_id) {
    reset_entities();
    setup_test_world();
    level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(bo_pathmap, 0, sizeof(bo_pathmap));
    CM_SetupTestPathmap(BO_CELLS, BO_CELLS, bo_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -2048.0f, -2048.0f }, .max = { 2048.0f, 2048.0f }));
    bo_rows = parse_slk_string(bo_slk), bo_old = G_SetSLKRows("AbilityData", bo_rows);
    return bo_unit(class_id, 0, 0.0f, 0.0f);
}

static void bo_end(void) {
    G_SetSLKRows("AbilityData", bo_old);
    free_slk_rows(bo_rows);
    reset_entities();
}

/* Adds the unit's order events since `seen` to bo_seen. */
static void bo_note(edict_t *unit, uint32_t seen) {
    for (; seen < level.events.write; seen++) {
        gameEvent_t const *evt = G_QueuedEvent(seen);
        char const kind = evt->type == EVENT_UNIT_ISSUED_ORDER ? 'o' : evt->type == EVENT_UNIT_ISSUED_POINT_ORDER ? 'p' :
            evt->type == EVENT_UNIT_ISSUED_TARGET_ORDER ? 't' : 0;
        size_t const len = strlen(bo_seen);
        if (kind && evt->edict == unit) snprintf(bo_seen + len, sizeof(bo_seen) - len, "%c%d ", kind, (int)evt->value);
    }
}

/* Runs the real frame loop. */
static void bo_run(edict_t *unit, uint32_t frames) {
    bo_seen[0] = '\0';
    FOR_LOOP(frame, frames) {
        uint32_t const seen = level.events.write;
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        bo_note(unit, seen);
    }
}

/* An enemy's spell takes hold of the unit. */
static void bo_hold(edict_t *unit, uint32_t code) {
    abilityitem_t const item = S_AbilityItem(code);
    spellTarget_t const target = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = unit);
    edict_t *caster = bo_unit(MAKEFOURCC('o','r','a','i'), 1, -1900.0f, -1900.0f);
    uint32_t const seen = level.events.write;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &target)));
    T_ASSERT(!S_UnitCanTranslate(unit));
    bo_seen[0] = '\0', bo_note(unit, seen);
}

static bool bo_walk(edict_t *unit, float x) { return G_IssuePointOrderById(unit, G_OrderId("move"), &MAKE(vec2_t, x, 0.0f)); }

/* A walking unit is held: it stands where it is under its order, without an event, and walks on once it is free. */
static void bo_walk_goes_on(uint32_t code) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    bo_run(unit, 10);
    float const at = unit->s.origin2.x;
    T_ASSERT(at > 100.0f);
    bo_hold(unit, code);
    T_STREQ(bo_seen, "");
    bo_run(unit, BO_HELD - 2);
    T_FEQ(unit->s.origin2.x, at, 0.001f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_STREQ(bo_seen, "");
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
    bo_run(unit, 20);
    T_ASSERT(unit->s.origin2.x > at + 50.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "walk"));
    bo_end();
}

TEST(wc3_bind_orders, a_netted_walker_stands_and_walks_on) { bo_walk_goes_on(BO_NET); }
TEST(wc3_bind_orders, a_purged_walker_stands_and_walks_on) { bo_walk_goes_on(BO_PURGE); }
TEST(wc3_bind_orders, a_cycloned_walker_walks_on) { bo_walk_goes_on(BO_CYCLONE); }

/* Told to walk while it is held, a unit takes the order at once, turns to its way and walks once it is free. */
static void bo_new_walk_waits(uint32_t code) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    bo_hold(unit, code);
    bo_run(unit, 2);
    T_ASSERT(bo_walk(unit, -BO_FAR));
    bo_run(unit, BO_HELD - 5);
    T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
    T_FEQ(fabsf(unit->facing), (float)M_PI, 0.01f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    bo_run(unit, 20);
    T_ASSERT(unit->s.origin2.x < -50.0f);
    bo_end();
}

TEST(wc3_bind_orders, a_netted_unit_takes_a_walk_for_later) { bo_new_walk_waits(BO_NET); }
TEST(wc3_bind_orders, a_rooted_unit_takes_a_walk_for_later) { bo_new_walk_waits(BO_ROOTS); }
TEST(wc3_bind_orders, a_purged_unit_takes_a_walk_for_later) { bo_new_walk_waits(BO_PURGE); }

/* Entangling Roots end the walk for good, and Defend issues its off order there. */
TEST(wc3_bind_orders, roots_end_a_walk) {
    static UnitAbilities_t abilities = { .abilList = "Adef" };
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"));
    unit->data.UnitAbilities = &abilities;
    T_ASSERT(bo_walk(unit, BO_FAR));
    bo_run(unit, 10);
    float const at = unit->s.origin2.x;
    bo_hold(unit, BO_ROOTS);
    T_STREQ(bo_seen, "o852056 "); /* undefend */
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_run(unit, BO_HELD + 20);
    T_FEQ(unit->s.origin2.x, at, 0.001f);
    T_EQ(G_GetCurrentOrderId(unit), 0);
    G_TestPopAbilityConfig();
    bo_end();
}

/* A Footman whose blow at the enemy beside it has just landed. */
static edict_t *bo_fighter(edict_t **farm) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    unitAttack_t const blow = {
        .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f, .damageBase = 10.0f, .damagePoint = 0.4f, .cooldown = 1.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND,
    };
    unit->unit_state->attack1 = blow;
    *farm = bo_unit(MAKEFOURCC('h','f','o','o'), 1, 60.0f, 0.0f);
    (*farm)->think = NULL;
    T_ASSERT(G_IssueTargetOrderById(unit, G_OrderId("attack"), *farm));
    FOR_LOOP(i, 20) {
        bo_run(unit, 1);
        if ((*farm)->health.value < 1000.0f) break;
    }
    T_ASSERT((*farm)->health.value < 1000.0f);
    return unit;
}

/* A fight beside the unit goes on under a net and Purge, and ends for good with Entangling Roots. */
static void bo_fight(uint32_t code, bool goes_on) {
    edict_t *farm, *unit = bo_fighter(&farm);
    bo_hold(unit, code);
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), goes_on ? G_OrderId("attack") : 0);
    float const held = farm->health.value;
    bo_run(unit, BO_HELD - 2);
    T_EQ(farm->health.value < held, goes_on);
    float const freed = farm->health.value;
    bo_run(unit, 30);
    T_EQ(farm->health.value < freed, goes_on);
    bo_end();
}

TEST(wc3_bind_orders, a_netted_unit_fights_on) { bo_fight(BO_NET, true); }
TEST(wc3_bind_orders, a_purged_unit_fights_on) { bo_fight(BO_PURGE, true); }
TEST(wc3_bind_orders, roots_end_a_fight) { bo_fight(BO_ROOTS, false); }

/* Runs a stun or a pause of one second on a unit at work: it stands all the while. */
static void bo_stopped(edict_t *unit, bool paused) {
    if (paused) G_PauseUnit(unit, true);
    else T_NOT_NULL(unit_applystatus(unit, &(status_application_t){ .buff = "Bstu", .level = 1, .duration = 1.0f }));
    FOR_LOOP(i, 9) {
        bo_run(unit, 1);
        T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
    }
    if (paused) G_PauseUnit(unit, false);
    bo_run(unit, 1);
}

/* Fix (#2139): a swing that a stun or a pause stops is over. The unit stands, and afterwards it swings anew: 0.4 s to its
 * damage point, wherever the swing was. 1.29.2 shows the stand (input-held-poses.j) and issues the order again. Ours froze
 * in the pose and dealt the blow with what was left of the swing. */
static void bo_swing_begins_anew(bool paused) {
    edict_t *farm, *unit = bo_fighter(&farm);
    float const life = farm->health.value; /* it regains a little of it all the time */
    uint32_t const last = unit->unit_state->attack_hit_time;
    FOR_LOOP(i, 20) { /* on to 0.1 s before the next blow */
        if (unit->unit_state->attack_hit_time != last && unit->wait < 0.15f) break;
        bo_run(unit, 1);
    }
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "attack"));
    T_ASSERT(farm->health.value > life - 1.0f);
    bo_stopped(unit, paused);
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "attack"));
    bo_run(unit, 3);
    T_ASSERT(farm->health.value > life - 1.0f);
    bo_run(unit, 2);
    T_ASSERT(farm->health.value < life - 5.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("attack"));
    bo_end();
}

TEST(wc3_bind_orders, a_stunned_fighter_stands_and_swings_anew) { bo_swing_begins_anew(false); }
TEST(wc3_bind_orders, a_paused_fighter_stands_and_swings_anew) { bo_swing_begins_anew(true); }

/* A Peasant told to harvest the tree `at` world units east of it. */
static edict_t *bo_lumberjack(float at, edict_t **tree) {
    static UnitWeapons_t weapons = { .attack1 = { .damagePoint = 0.433f, .backswingPoint = 0.567f } };
    static UnitAbilities_t abilities = { .abilList = "Ahar" };
    edict_t *unit = bo_begin(MAKEFOURCC('h','p','e','a'));
    unit->data.UnitWeapons = &weapons, unit->data.UnitAbilities = &abilities;
    *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), at, 0.0f);
    SP_monster_tree(*tree);
    G_AddDestructable(*tree);
    G_GetDestructable(*tree)->item_table = (uint32_t)-1;
    (*tree)->targtype = TARG_TREE;
    (*tree)->health.value = (*tree)->health.max_value = 500.0f;
    T_ASSERT(G_IssueTargetOrderById(unit, G_OrderId("harvest"), *tree));
    return unit;
}

/* One at its tree, `phase` frames into its work there. */
static edict_t *bo_chopper(uint32_t phase, edict_t **tree) {
    edict_t *unit = bo_lumberjack(150.0f, tree);
    FOR_LOOP(i, 40) {
        bo_run(unit, 1);
        if ((*tree)->health.value < 500.0f) break;
    }
    T_ASSERT((*tree)->health.value < 500.0f);
    bo_run(unit, phase);
    return unit;
}

/* Wherever its swing is, a net and roots end the Peasant's chopping for good, with the order's event once more. The net
 * crashed the game in the backswing. */
static void bo_chopping_ends(uint32_t code) {
    FOR_LOOP(phase, 11) {
        edict_t *tree, *unit = bo_chopper(phase, &tree);
        float const life = tree->health.value;
        bo_hold(unit, code);
        T_STREQ(bo_seen, "t852018 "); /* harvest */
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_run(unit, BO_HELD + 30);
        T_FEQ(tree->health.value, life, 0.001f);
        T_EQ(G_GetCurrentOrderId(unit), 0);
        bo_end();
    }
}

TEST(wc3_bind_orders, a_net_ends_the_chopping) { bo_chopping_ends(BO_NET); }
TEST(wc3_bind_orders, roots_end_the_chopping) { bo_chopping_ends(BO_ROOTS); }

/* Purge does not keep a Peasant from its tree. */
TEST(wc3_bind_orders, a_purged_peasant_chops_on) {
    edict_t *tree, *unit = bo_chopper(5, &tree);
    float const life = tree->health.value;
    bo_hold(unit, BO_PURGE);
    bo_run(unit, BO_HELD - 5);
    T_ASSERT(tree->health.value < life - 1.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("harvest"));
    bo_end();
}

/* A Cyclone holds the chopping, wherever the swing is, and lets it go on. */
TEST(wc3_bind_orders, a_cycloned_peasant_chops_on_when_it_is_down) {
    FOR_LOOP(phase, 11) {
        edict_t *tree, *unit = bo_chopper(phase, &tree);
        float const life = tree->health.value;
        bo_hold(unit, BO_CYCLONE);
        bo_run(unit, 1);
        T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
        bo_run(unit, BO_HELD - 3);
        T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
        T_FEQ(tree->health.value, life, 0.001f);
        T_EQ(G_GetCurrentOrderId(unit), G_OrderId("harvest"));
        bo_run(unit, 30);
        T_ASSERT(tree->health.value < life);
        bo_end();
    }
}

/* One stunned after its last chop does not chop once more: it goes home with its load, or stands without a home. */
TEST(wc3_bind_orders, a_stun_after_the_last_chop_leaves_the_tree) {
    edict_t *tree, *unit = bo_chopper(0, &tree);
    S_SetCarriedResource(unit, RETURN_RESOURCE_LUMBER, 10);
    float const life = tree->health.value;
    bo_stopped(unit, false);
    bo_run(unit, 20);
    T_FEQ(tree->health.value, life, 0.001f);
    T_EQ(unit->harvest->lumber, 10u);
    bo_end();
}

/* The way to the tree is a walk: a net leaves it, roots end it, neither with an event. */
static void bo_way_to_the_tree(uint32_t code, bool goes_on) {
    edict_t *tree, *unit = bo_lumberjack(800.0f, &tree);
    bo_run(unit, 10);
    float const at = unit->s.origin2.x;
    T_ASSERT(at > 100.0f && at < 400.0f);
    bo_hold(unit, code);
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), goes_on ? G_OrderId("harvest") : 0);
    bo_run(unit, BO_HELD - 2);
    T_FEQ(unit->s.origin2.x, at, 0.001f);
    T_ASSERT(G_AnimationHasPrimary(unit->animation, "stand"));
    bo_run(unit, 50);
    T_EQ(tree->health.value < 500.0f, goes_on);
    T_EQ(G_GetCurrentOrderId(unit), goes_on ? G_OrderId("harvest") : 0);
    bo_end();
}

TEST(wc3_bind_orders, a_net_leaves_the_way_to_the_tree) { bo_way_to_the_tree(BO_NET, true); }
TEST(wc3_bind_orders, roots_end_the_way_to_the_tree) { bo_way_to_the_tree(BO_ROOTS, false); }

/* A Peasant at the repair of a Farm that has 100 life. */
static edict_t *bo_repairer(edict_t **farm) {
    static UnitAbilities_t abilities = { .abilList = "Ahrp" };
    static UnitBalance_t balance;
    edict_t *unit = bo_begin(MAKEFOURCC('h','p','e','a'));
    *farm = bo_unit(MAKEFOURCC('h','h','o','u'), 0, 70.0f, 0.0f);
    balance = *(*farm)->data.UnitBalance, balance.reptm = balance.buildTime = 35;
    unit->data.UnitAbilities = &abilities, (*farm)->data.UnitBalance = &balance, (*farm)->think = NULL;
    (*farm)->health.value = 100.0f;
    T_ASSERT(S_OrderRepair(unit, *farm, MAKEFOURCC('A','h','r','p')));
    G_RecordNonpointOrder(unit, G_OrderId("repair"), *farm);
    bo_run(unit, 10);
    T_ASSERT((*farm)->health.value > 101.0f);
    return unit;
}

/* A net and roots end a repair for good, without an event. */
static void bo_repair_ends(uint32_t code) {
    edict_t *farm, *unit = bo_repairer(&farm);
    float const life = farm->health.value;
    bo_hold(unit, code);
    T_STREQ(bo_seen, "");
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_run(unit, BO_HELD + 20);
    T_FEQ(farm->health.value, life, 0.001f);
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_end();
}

TEST(wc3_bind_orders, a_net_ends_a_repair) { bo_repair_ends(BO_NET); }
TEST(wc3_bind_orders, roots_end_a_repair) { bo_repair_ends(BO_ROOTS); }

/* A stun interrupts the repair and lets it go on. */
TEST(wc3_bind_orders, a_stunned_peasant_repairs_on) {
    edict_t *farm, *unit = bo_repairer(&farm);
    float const life = farm->health.value;
    umove_t const *const work = unit->currentmove;
    bo_stopped(unit, false);
    T_ASSERT(unit->currentmove == work);
    T_ASSERT(farm->health.value < life + 1.0f);
    bo_run(unit, 10);
    T_ASSERT(farm->health.value > life + 1.0f);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("repair"));
    bo_end();
}

/* A net and roots end a channel with a `stop`. */
static void bo_channel_ends(uint32_t code) {
    edict_t *unit = bo_begin(MAKEFOURCC('H','a','m','g'));
    vec2_t const at = { 500.0f, 0.0f };
    G_AddChannel(unit);
    G_GetChannel(unit)->code = MAKEFOURCC('A','H','b','z');
    G_RecordPointOrder(unit, G_OrderId("blizzard"), &at);
    bo_hold(unit, code);
    T_STREQ(bo_seen, "o851972 "); /* stop */
    T_EQ(G_GetCurrentOrderId(unit), 0);
    T_ASSERT(!G_GetChannel(unit) || !G_GetChannel(unit)->code);
    bo_end();
}

TEST(wc3_bind_orders, a_net_ends_a_channel) { bo_channel_ends(BO_NET); }
TEST(wc3_bind_orders, roots_end_a_channel) { bo_channel_ends(BO_ROOTS); }
#endif
