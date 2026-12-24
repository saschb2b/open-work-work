#ifdef BZ_TESTS
/*
 * t_disease_cloud.c - who wears Disease Cloud's model, infects and leaves a Plague Ward (#3024).
 *
 * Only the Abomination's Aap1 had the green cloud: the Murloc Plaguebearer's and the Plague Treant's Aap3 showed
 * none, and no carrier left the Plague Ward its UnitID and DataC author. Each case is a lane of 1.29.2's
 * tools/parity/probes/disease-cloud-carrier.j or a stage of input-aura-carrier-art.j.
 */
#include "t_utils.h"

#define DCL(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define DCL_WARD DCL('o','g','r','u') // the fixture's stand-in for uplg, which the test data has no unit row for
#define DCL_WARD_MS 10000 // ms; the rows' DataC1 of 10 s

/* The 1.29.2 rows (Aap2 is the ward's own cloud, Aap4 the one without damage) and a map's copy of Aap3. */
static char const dcl_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"checkDep\"\nC;X4;K\"levels\"\nC;X5;K\"targs1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"UnitID1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Aap1\"\nC;X2;K\"Aapl\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"ground,enemy,organic,neutral\"\nC;X6;K176\n"
    "C;X7;K120\nC;X8;K1\nC;X9;K10\nC;X10;K\"ogru\"\nC;X11;K\"Bapl\"\n"
    "C;X1;Y3;K\"Aap2\"\nC;X2;K\"Aapl\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"ground,enemy,organic,neutral\"\nC;X6;K250\n"
    "C;X7;K120\nC;X8;K1\nC;X9;K-1\nC;X11;K\"Bapl,Bplg\"\n"
    "C;X1;Y4;K\"Aap3\"\nC;X2;K\"Aapl\"\nC;X3;K0\nC;X4;K1\nC;X5;K\"ground,enemy,organic,neutral\"\nC;X6;K250\n"
    "C;X7;K120\nC;X8;K1\nC;X9;K10\nC;X10;K\"ogru\"\nC;X11;K\"Bapl,Bplg\"\n"
    "C;X1;Y5;K\"Aap4\"\nC;X2;K\"Aapl\"\nC;X3;K0\nC;X4;K1\nC;X5;K\"ground,enemy,organic,neutral\"\nC;X6;K250\n"
    "C;X7;K0\nC;X8;K0\nC;X9;K-1\nC;X11;K\"Bapl,Bplg\"\n"
    "C;X1;Y6;K\"A000\"\nC;X2;K\"Aapl\"\nC;X3;K0\nC;X4;K1\nC;X5;K\"ground,enemy,organic,neutral\"\nC;X6;K250\n"
    "C;X7;K120\nC;X8;K1\nC;X9;K10\nC;X10;K\"ogru\"\nC;X11;K\"Bapl,Bplg\"\nE\n";

static char const dcl_upgrades[] = "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;Y2;X1;K\"Rupc\"\nC;X2;K1\nE\n";

static char const dcl_config[] =
    "[Aap1]\nRequires=Rupc\nTargetart=TestUI\\Models\\anim_pulse.mdx\n[Aap2]\nRequires=Rupc\nTargetart=\n"
    "[Aap3]\nRequires=Rupc\nTargetart=TestUI\\Models\\anim_pulse.mdx\n"
    "[Aap4]\nRequires=Rupc\nTargetart=TestUI\\Models\\anim_pulse.mdx\n"
    "[A000]\nRequires=Rupc\nTargetart=TestUI\\Models\\ui_panel.mdx\n[Rupc]\nName=Disease Cloud\n";

/* What the script below cannot do to the carrier itself. */
typedef enum {
    DCL_PLAIN,
    DCL_RUPC, /* its owner has researched Disease Cloud */
    DCL_BANISHED,
    DCL_HEXED,
    DCL_INVISIBLE, /* for good (Apiv) */
    DCL_ILLUSION,
    DCL_STUNNED,
} dclState_t;

typedef struct {
    cstring_t name, ability, act; /* act: JASS run on the carrier dcl_u */
    dclState_t state;
    bool art, infects, ward;
} dclCase_t;

static dclCase_t const dcl_cases[] = {
    { "a Plaguebearer", "Aap3", "", DCL_PLAIN, true, true, true },
    { "an Abomination without the research", "Aap1", "", DCL_PLAIN, false, false, false },
    { "an Abomination", "Aap1", "", DCL_RUPC, true, true, true },
    { "a Plague Ward's own cloud", "Aap2", "", DCL_RUPC, false, true, false },
    { "a Plague Ward without the research", "Aap2", "", DCL_PLAIN, false, false, false },
    { "Aap4, no damage and no ward", "Aap4", "", DCL_PLAIN, true, true, false },
    { "a map's own ability", "A000", "", DCL_PLAIN, true, true, true },
    { "paused", "Aap3", "call PauseUnit(dcl_u, true)", DCL_PLAIN, false, false, true },
    { "hidden", "Aap3", "call ShowUnit(dcl_u, false)", DCL_PLAIN, false, true, false },
    { "ability removed", "Aap3", "call UnitRemoveAbility(dcl_u, 'Aap3')", DCL_PLAIN, false, false, false },
    { "ability forbidden", "Aap3", "call SetPlayerAbilityAvailable(Player(0), 'Aap3', false)", DCL_PLAIN, false, false, false },
    { "exploding", "Aap3", "call SetUnitExploded(dcl_u, true)", DCL_PLAIN, true, true, true },
    { "invulnerable", "Aap3", "call SetUnitInvulnerable(dcl_u, true)", DCL_PLAIN, true, true, true },
    { "banished", "Aap3", "", DCL_BANISHED, false, false, true },
    { "hexed", "Aap3", "", DCL_HEXED, false, false, true },
    { "permanently invisible", "Aap3", "", DCL_INVISIBLE, true, false, true },
    { "an illusion", "Aap3", "", DCL_ILLUSION, true, false, false },
    { "stunned", "Aap3", "", DCL_STUNNED, true, true, true },
};

typedef struct {
    edict_t *carrier, *enemy;
    slkTestData_t *rows[2], *old[2];
} dclFix_t;

static void dcl_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Player 0's Footman with `ability` at the origin and Player 1's Footman 60 beside it, before their first frame. */
static dclFix_t dcl_begin(cstring_t ability, cstring_t act) {
    char src[2048];
    dclFix_t f = { .rows = { parse_slk_string(dcl_abilities), parse_slk_string(dcl_upgrades) } };
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    G_SetPlayerTechResearched(&game.clients[0], DCL('R','u','p','c'), 0);
    G_SetPlayerAbilityAvailable(&game.clients[0], DCL('A','a','p','3'), true);
    f.old[0] = G_SetSLKRows("AbilityData", f.rows[0]);
    f.old[1] = G_SetSLKRows("UpgradeData", f.rows[1]);
    T_ASSERT(G_TestPushAbilityConfig(dcl_config));
    snprintf(src, sizeof(src),
        "globals\n  unit dcl_u = null\n  unit dcl_v = null\nendglobals\n"
        "function DCL_Act takes nothing returns nothing\n  %s\nendfunction\n"
        "function DCL_Kill takes nothing returns nothing\n  call KillUnit(dcl_u)\nendfunction\n"
        "function DCL_Pause takes nothing returns nothing\n  call PauseUnit(dcl_u, true)\nendfunction\n"
        "function DCL_Unpause takes nothing returns nothing\n  call PauseUnit(dcl_u, false)\nendfunction\n"
        "function DCL_Hide takes nothing returns nothing\n  call ShowUnit(dcl_u, false)\nendfunction\n"
        "function DCL_Show takes nothing returns nothing\n  call ShowUnit(dcl_u, true)\nendfunction\n"
        "function DCL_Forbid takes nothing returns nothing\n"
        "  call SetPlayerAbilityAvailable(Player(0), 'Aap3', false)\nendfunction\n"
        "function DCL_Allow takes nothing returns nothing\n"
        "  call SetPlayerAbilityAvailable(Player(0), 'Aap3', true)\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  set dcl_u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set dcl_v = CreateUnit(Player(1), 'hfoo', 60.0, 0.0, 180.0)\n"
        "  call UnitAddAbility(dcl_u, '%s')\n"
        "endfunction\n", act, ability);
    T_ASSERT(run_test_jass(src));
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == DCL('h','f','o','o')) {
        unit->targtype = TARG_GROUND;
        unit->health.value = unit->health.max_value = 400;
        if (unit->s.player) f.enemy = unit;
        else f.carrier = unit;
    }
    T_ASSERT(f.carrier && f.enemy);
    return f;
}

static void dcl_end(dclFix_t *f) {
    G_SetPlayerTechResearched(&game.clients[0], DCL('R','u','p','c'), 0);
    G_SetPlayerAbilityAvailable(&game.clients[0], DCL('A','a','p','3'), true);
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("AbilityData", f->old[0]));
    free_slk_rows(G_SetSLKRows("UpgradeData", f->old[1]));
    FOR_LOOP(i, 2) { free_slk_rows(f->old[i]); free_slk_rows(f->rows[i]); }
}

static void dcl_run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += FRAMETIME) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static void dcl_state(edict_t *unit, dclState_t state) {
    if (state == DCL_RUPC) G_SetPlayerTechResearched(&game.clients[0], DCL('R','u','p','c'), 1);
    else if (state == DCL_BANISHED) {
        status_application_t app = { .buff = "BHbn", .level = 1, .duration = 60, .state_mask = WC3_STATUS_STATE_ETHEREAL };
        T_NOT_NULL(unit_applystatus(unit, &app));
    } else if (state == DCL_HEXED) G_AddPolymorph(unit)->form_type = unit->class_id;
    else if (state == DCL_INVISIBLE) unit->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
    else if (state == DCL_ILLUSION) unit->aiflags |= AI_ILLUSION;
    else if (state == DCL_STUNNED) T_NOT_NULL(S_SpellApplyStun(unit, NULL, 0, 60));
}

/* The models of a Disease Cloud on `unit`, and the last one's. */
static uint32_t dcl_art(edict_t const *unit, uint32_t *model) {
    uint32_t count = 0;
    FILTER_EDICTS(fx, fx->inuse && fx->goalentity == unit && (fx->unit_flags & UNIT_FLAG_SPECIAL_EFFECT) &&
                  fx->summon_ability && G_AbilityCode(fx->summon_ability) == DCL('A','a','p','l')) {
        count++;
        if (model) *model = fx->s.model;
    }
    return count;
}

/* The ward, with a life of its own: the fixture's Grunt row has none. */
static edict_t *dcl_ward(void) {
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == DCL_WARD) {
        if (!unit->health.max_value) unit->health.value = unit->health.max_value = 100;
        return unit;
    }
    return NULL;
}

/* SUMMON events since `seen`, each of which names the carrier as the summoner. */
static uint32_t dcl_summons(uint32_t seen, edict_t const *carrier) {
    uint32_t count = 0;
    for (; seen < level.events.write; seen++) {
        gameEvent_t const *e = G_QueuedEvent(seen);
        if (e->type != EVENT_PLAYER_UNIT_SUMMON) continue;
        count++;
        T_ASSERT(e->edict == carrier);
    }
    return count;
}

TEST(wc3_disease_cloud, each_carrier_shows_infects_and_leaves_its_ward_as_in_1_29_2) {
    FOR_LOOP(i, sizeof(dcl_cases) / sizeof(*dcl_cases)) {
        dclCase_t const *c = dcl_cases + i;
        dclFix_t f = dcl_begin(c->ability, c->act);
        uint32_t model = 0, seen;
        if (!f.carrier || !f.enemy) { dcl_end(&f); continue; }
        dcl_state(f.carrier, c->state);
        dcl_call("DCL_Act");
        dcl_run(1000);
        bool const infected = unit_findstatus(f.enemy, DCL('B','a','p','l')) != NULL;
        if (dcl_art(f.carrier, &model) != c->art || infected != c->infects)
            fprintf(stderr, "disease cloud: %s: models %u, infects %d\n", c->name, dcl_art(f.carrier, NULL), infected);
        T_EQ(dcl_art(f.carrier, &model), c->art);
        T_EQ(infected, c->infects);
        if (c->art)
            T_EQ(model, G_RegisterModel(!strcmp(c->ability, "A000") ? "TestUI\\Models\\ui_panel.mdx" :
                                                                      "TestUI\\Models\\anim_pulse.mdx"));
        seen = level.events.write;
        dcl_call("DCL_Kill");
        T_ASSERT(M_IsDead(f.carrier));
        edict_t const *ward = dcl_ward();
        if ((ward != NULL) != c->ward) fprintf(stderr, "disease cloud: %s: ward %d\n", c->name, ward != NULL);
        T_EQ(ward != NULL, c->ward);
        T_EQ(dcl_summons(seen, f.carrier), c->ward);
        T_EQ(dcl_art(f.carrier, NULL), 0);
        dcl_end(&f);
    }
}

TEST(wc3_disease_cloud, ward_stands_at_the_carrier_and_dies_after_its_time) {
    dclFix_t f = dcl_begin("Aap3", "");
    if (f.carrier) {
        dcl_run(300);
        dcl_call("DCL_Kill");
        edict_t *ward = dcl_ward();
        T_NOT_NULL(ward);
        if (ward) {
            heroabilitystatus_t const *life = unit_findstatus(ward, DCL('B','p','l','g'));
            T_FEQ(ward->s.origin2.x, f.carrier->s.origin2.x, 0.001f);
            T_FEQ(ward->s.origin2.y, f.carrier->s.origin2.y, 0.001f);
            T_FEQ(ward->s.angle, -(float)M_PI / 2, 0.001f);
            T_EQ(ward->s.player, 0);
            T_EQ(ward->summon_ability, DCL('A','a','p','3')); /* what makes it a summoned unit */
            T_NULL(unit_findstatus(ward, DCL('B','T','L','F')));
            T_NOT_NULL(life);
            if (life) T_EQ(life->timestamp, G_Time() + DCL_WARD_MS);
            dcl_run(DCL_WARD_MS - 2 * FRAMETIME);
            T_ASSERT(!M_IsDead(ward));
            dcl_run(3 * FRAMETIME);
            T_ASSERT(!ward->inuse || M_IsDead(ward));
        }
    }
    dcl_end(&f);
}

/* The carrier stood where another unit now lies over it: the ward does not look for a free spot (it went to the next
 * one), as on a Farm's footprint in 1.29.2. */
TEST(wc3_disease_cloud, ward_takes_the_very_spot_when_it_is_blocked) {
    dclFix_t f = dcl_begin("Aap3", "");
    if (f.carrier && f.enemy) {
        f.enemy->s.origin2 = f.carrier->s.origin2;
        f.enemy->s.origin.x = f.carrier->s.origin.x;
        gi.LinkEntity(f.enemy);
        dcl_call("DCL_Kill");
        edict_t const *ward = dcl_ward();
        T_NOT_NULL(ward);
        if (ward) T_FEQ(Vector2_distance(&ward->s.origin2, &f.carrier->s.origin2), 0.0f, 0.001f);
    }
    dcl_end(&f);
}

/* Units leave the Plague Ward alone, whose priority is 0, and turn on a ward with one. */
TEST(wc3_disease_cloud, nobody_acquires_a_ward_without_priority) {
    static UnitData_t const plague = { .id = DCL_WARD }, healing = { .id = DCL_WARD, .priority = 1 };
    reset_entities(); setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    edict_t *footman = make_combat_unit(DCL('h','f','o','o'), 420, 0, 0);
    edict_t *ward = make_combat_unit(DCL_WARD, 100, 80, 0);
    footman->s.player = 1, ward->s.player = 0;
    footman->unit_state->attack1.type = ATK_NORMAL;
    footman->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_WARD;
    ward->targtype = TARG_WARD;
    ward->data.UnitData = &plague;
    T_ASSERT(S_AttackCanTarget(footman, ward)); /* an order still attacks it */
    T_ASSERT(!S_AttackCanAutoAcquire(footman, ward));
    ward->data.UnitData = &healing;
    T_ASSERT(S_AttackCanAutoAcquire(footman, ward));
}

TEST(wc3_disease_cloud, model_comes_back_once_with_the_ability) {
    static cstring_t const steps[][2] = { { "DCL_Pause", "DCL_Unpause" }, { "DCL_Hide", "DCL_Show" }, { "DCL_Forbid", "DCL_Allow" } };
    dclFix_t f = dcl_begin("Aap3", "");
    if (f.carrier) {
        FOR_LOOP(i, sizeof(steps) / sizeof(*steps)) {
            dcl_run(300);
            T_EQ(dcl_art(f.carrier, NULL), 1);
            dcl_call(steps[i][0]);
            dcl_run(300);
            T_EQ(dcl_art(f.carrier, NULL), 0);
            dcl_call(steps[i][1]);
        }
        dcl_run(300);
        T_EQ(dcl_art(f.carrier, NULL), 1);
    }
    dcl_end(&f);
}

/* 1.29.2's Plaguebearer loses its cloud when it falls asleep at night; the Plague Treant, who does not sleep, keeps
 * his (stage s15). */
TEST(wc3_disease_cloud, sleeping_creep_has_no_cloud) {
    float const hour = G_GetTimeOfDay();
    dclFix_t f = dcl_begin("Aap3", "");
    if (f.carrier && f.enemy) {
        ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
        f.carrier->s.player = f.enemy->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
        G_AddSleep(f.carrier)->can_sleep = true;
        FOR_LOOP(night, 2) {
            G_SetTimeOfDay(night ? 0 : 12);
            G_UpdateTimeOfDay();
            unit_stand(f.carrier);
            dcl_run(500);
            T_EQ(G_UnitIsSleeping(f.carrier), night);
            T_EQ(dcl_art(f.carrier, NULL), !night);
        }
    }
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    dcl_end(&f);
}

/* Aap4 authors no duration: its infection outlasts the visit, as Aap3's 120 s one does, and never hurts. */
TEST(wc3_disease_cloud, infection_without_a_duration_stays_and_does_no_damage) {
    dclFix_t f = dcl_begin("Aap4", "");
    if (f.carrier && f.enemy) {
        dcl_run(300);
        f.enemy->s.origin2.x = f.enemy->s.origin.x = 900.0f;
        gi.LinkEntity(f.enemy);
        dcl_run(5000);
        T_NOT_NULL(unit_findstatus(f.enemy, DCL('B','a','p','l')));
        T_FEQ(f.enemy->health.value, 400.0f, 0.001f);
    }
    dcl_end(&f);
}

/* G_ShutdownGame frees the edicts and the next game of the same process gets others. What the first game remembers of
 * its carriers' models must not point into them: here it crashes, and AddressSanitizer names the read. */
TEST(wc3_disease_cloud, second_game_forgets_the_first_ones_models) {
    edict_t *const kept = g_edicts, *games[2];
    FOR_LOOP(i, 2) games[i] = gi.MemAlloc(sizeof(edict_t) * MAX_ENTITIES);
    FOR_LOOP(i, 2) {
        g_edicts = games[i];
        dclFix_t f = dcl_begin("Aap3", "");
        if (f.carrier) {
            dcl_run(300);
            T_EQ(dcl_art(f.carrier, NULL), 1);
        }
        dcl_end(&f);
        g_edicts = kept;
        reset_entities();
        gi.MemFree(games[i]);
    }
}

TEST(wc3_save, disease_cloud_model_and_ward_round_trip) {
    cstring_t file = Test_TempPath("disease-cloud.sav");
    dclFix_t f = dcl_begin("Aap3", "");
    if (f.carrier) {
        uint32_t const carrier = f.carrier->s.number;
        dcl_run(300);
        T_ASSERT(WriteGame(file));
        T_ASSERT(ReadGame(file));
        dcl_run(300);
        T_EQ(dcl_art(g_edicts + carrier, NULL), 1);
        unit_die(g_edicts + carrier, NULL);
        dcl_run(1000);
        T_ASSERT(WriteGame(file));
        T_ASSERT(ReadGame(file));
        edict_t *ward = dcl_ward();
        T_NOT_NULL(ward);
        if (ward) {
            dcl_run(DCL_WARD_MS - 1000 - 2 * FRAMETIME);
            T_ASSERT(!M_IsDead(ward));
            dcl_run(3 * FRAMETIME);
            T_ASSERT(!ward->inuse || M_IsDead(ward));
        }
    }
    remove(file);
    dcl_end(&f);
}
#endif
