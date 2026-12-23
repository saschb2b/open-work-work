#ifndef T_BIND_FIXTURE_H
#define T_BIND_FIXTURE_H
#ifdef BZ_TESTS

/* A unit that a net, Entangling Roots, Purge or a Cyclone holds, for the tests of the order it has then (t_bind_orders.c),
 * of the orders and hits it gets (t_bind_new_orders.c) and of its card (t_bind_card.c): player 0's, in the middle of an
 * open world under the real frame loop, with its order events written down. */
#include "t_utils.h"

void SP_monster_tree(edict_t *self);

#define BO_CELLS 128 // pathing cells per side of the open test map, 4096 world units
#define BO_HELD 30 // server frames of 100 ms each hold of bo_slk lasts, but Purge, whose pause is that long
#define BO_FAR 1500.0f // world units; a walk no test comes to the end of
#define BO_NET MAKEFOURCC('A','e','n','s') // rawcode; Ensnare
#define BO_ROOTS MAKEFOURCC('A','E','e','r') // rawcode; Entangling Roots
#define BO_PURGE MAKEFOURCC('A','p','g','2') // rawcode; the Shaman's Purge, which starts with a pause
#define BO_CYCLONE MAKEFOURCC('A','c','y','c') // rawcode; Cyclone

/* Every hold for 3 s, not the 12 to 20 s of 1.29.2's rows, and Purge's pause as long. Roots do no damage. The net has
 * Ensnare's stock Melee Attack Range, 128. The rest as far as these tests read it: a worker's abilities, Defend, a
 * Hero's inventory, Call to Arms, Bear Form, Avatar and Blink. */
static char const bo_slk[] =
    "ID;PWXL;N;E\nB;X13;Y15;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataA1\"\nC;X10;K\"DataB1\"\nC;X11;K\"DataC1\"\nC;X12;K\"DataD1\"\n"
    "C;X13;K\"UnitID1\"\n"
    "C;Y2;X1;K\"Aens\"\nC;X2;K\"Aens\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K500\nC;X6;K3\nC;X7;K3\n"
    "C;X8;K\"Bena,Beng\"\nC;X11;K128\n"
    "C;Y3;X1;K\"AEer\"\nC;X2;K\"AEer\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K800\nC;X6;K3\nC;X7;K3\nC;X8;K\"BEer\"\n"
    "C;Y4;X1;K\"Apg2\"\nC;X2;K\"Aprg\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K700\nC;X6;K9\nC;X7;K9\nC;X8;K\"Bprg\"\n"
    "C;X9;K5\nC;X12;K3\n"
    "C;Y5;X1;K\"Acyc\"\nC;X2;K\"Acyc\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K600\nC;X6;K3\nC;X7;K3\n"
    "C;X8;K\"Bcyc,Bcy2\"\nC;X9;K1\n"
    "C;Y6;X1;K\"Ahar\"\nC;X2;K\"Ahar\"\nC;X3;K1\nC;X4;K\"tree,alive,dead\"\nC;X5;K116\nC;X6;K1.1\nC;X9;K1\nC;X10;K10\n"
    "C;X11;K10\n"
    "C;Y7;X1;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K1\nC;X4;K\"friend,ground,structure\"\nC;X5;K50\nC;X9;K0.35\nC;X10;K1.5\n"
    "C;Y8;X1;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\n"
    "C;Y9;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X9;K6\nC;X11;K1\nC;X12;K1\n"
    "C;Y10;X1;K\"Amil\"\nC;X2;K\"Amil\"\nC;X3;K1\nC;X6;K45\nC;X9;K\"hpea\"\nC;X10;K\"hmil\"\n"
    "C;Y11;X1;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X6;K1.45\nC;X9;K\"edoc\"\nC;X13;K\"edcm\"\n"
    "C;Y12;X1;K\"AHav\"\nC;X2;K\"AHav\"\nC;X3;K1\nC;X6;K60\nC;X7;K60\nC;X8;K\"BHav\"\nC;X9;K5\nC;X10;K500\nC;X11;K20\n"
    "C;Y13;X1;K\"AEbl\"\nC;X2;K\"AEbl\"\nC;X3;K1\nC;X6;K0.33\nC;X9;K1000\nC;X10;K200\n"
    "C;Y14;X1;K\"AUsl\"\nC;X2;K\"AUsl\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K800\nC;X6;K3\nC;X7;K3\n"
    "C;X8;K\"BUsl,BUsp,Bust\"\n"
    "C;Y15;X1;K\"Amls\"\nC;X2;K\"Amls\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K550\nC;X6;K3\nC;X7;K3\n"
    "C;X8;K\"Bmlc,Bmlt\"\nC;X9;K10\nE\n";

static testSeq_t const bo_seqs[] = {
    { "Stand", 0, 500 },
    { "Walk", 1000, 1500 },
    { "Attack", 2000, 2500, true },
};

/* A Footman's: a blow within 90, and the hit 0.4 s after the swing begins. */
static unitAttack_t const bo_blow = {
    .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f, .damageBase = 10.0f, .damagePoint = 0.4f, .cooldown = 1.0f,
    .targetsAllowed = WC3_TARGET_FLAG_GROUND,
};

static uint8_t bo_pathmap[BO_CELLS * BO_CELLS];
static slkTestData_t *bo_rows, *bo_old;
static char bo_seen[128]; /* the unit's order events since bo_hold or bo_run began: o, p or t and the order's id */

static inline edict_t *bo_unit(uint32_t class_id, uint32_t player, float x, float y) {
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
static inline edict_t *bo_begin(uint32_t class_id) {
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

static inline void bo_end(void) {
    G_SetSLKRows("AbilityData", bo_old);
    free_slk_rows(bo_rows);
    reset_entities();
}

/* Adds the unit's order events since `seen` to bo_seen. */
static inline void bo_note(edict_t *unit, uint32_t seen) {
    for (; seen < level.events.write; seen++) {
        gameEvent_t const *evt = G_QueuedEvent(seen);
        char const kind = evt->type == EVENT_UNIT_ISSUED_ORDER ? 'o' : evt->type == EVENT_UNIT_ISSUED_POINT_ORDER ? 'p' :
            evt->type == EVENT_UNIT_ISSUED_TARGET_ORDER ? 't' : 0;
        size_t const len = strlen(bo_seen);
        if (kind && evt->edict == unit) snprintf(bo_seen + len, sizeof(bo_seen) - len, "%c%d ", kind, (int)evt->value);
    }
}

/* Runs the real frame loop. */
static inline void bo_run(edict_t *unit, uint32_t frames) {
    bo_seen[0] = '\0';
    FOR_LOOP(frame, frames) {
        uint32_t const seen = level.events.write;
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        M_RunFacings();
        CM_ProcessPathJobs(65536);
        bo_note(unit, seen);
    }
}

/* An enemy's spell takes hold of the unit. */
static inline void bo_hold(edict_t *unit, uint32_t code) {
    abilityitem_t const item = S_AbilityItem(code);
    spellTarget_t const target = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = unit);
    edict_t *caster = bo_unit(MAKEFOURCC('o','r','a','i'), 1, -1900.0f, -1900.0f);
    uint32_t const seen = level.events.write;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &target)));
    T_ASSERT(!S_UnitCanTranslate(unit));
    bo_seen[0] = '\0', bo_note(unit, seen);
}

static inline bool bo_walk(edict_t *unit, float x) {
    return G_IssuePointOrderById(unit, G_OrderId("move"), &MAKE(vec2_t, x, 0.0f));
}

/* The unit becomes a Peasant that gathers and repairs. */
static inline void bo_worker(edict_t *unit) {
    static UnitWeapons_t weapons = { .attack1 = { .damagePoint = 0.433f, .backswingPoint = 0.567f } };
    static UnitAbilities_t abilities = { .abilList = "Ahar,Ahrp" };
    unit->data.UnitWeapons = &weapons, unit->data.UnitAbilities = &abilities;
}

/* A tree `at` world units east of the middle. */
static inline edict_t *bo_tree(float at) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), at, 0.0f);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 500.0f;
    return tree;
}

/* Player 0's Farm `at` world units east of the middle, with 100 of its 1000 life. */
static inline edict_t *bo_hurt_farm(float at) {
    static UnitBalance_t balance;
    edict_t *farm = bo_unit(MAKEFOURCC('h','h','o','u'), 0, at, 0.0f);
    balance = *farm->data.UnitBalance, balance.reptm = balance.buildTime = 35;
    farm->data.UnitBalance = &balance, farm->think = NULL;
    farm->health.value = 100.0f;
    return farm;
}

#endif
#endif
