#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* Warcraft III 1.29.2 raises a Human-race foundation only through its builder's
 * Repair. Retail, on a test map whose script ordered custom builders to build a
 * Farm and printed the site's life and the builder's order every 3 s: a Peasant
 * or an Archmage with uabi "AHbu" (no Ahrp) placed the foundation
 * (EVENT_PLAYER_UNIT_CONSTRUCT_START), stood idle (order 0) and the site stayed at
 * its start life (50/500) to the end of the 87 s run; with "AHbu,Ahrp" it was
 * built in its 35 s; an Orc-race Peon with "AHbu" alone went inside and built it,
 * so the unit's race, not the build ability, picks the style. Found with KGS TD,
 * whose Human heroes build here and not in retail. */

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void build_build(edict_t *ent);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
bool run_test_jass(cstring_t src);

#define HBR_BUILD_TIME 5 // seconds; the Barracks' build time in these tests, so a run of frames covers it 3 times

/* RoC's stock Ahrp row: the Human Repair alias whose AbilityData code is Arep. */
static const char hbr_ability_slk[] =
    "ID;PWXL;N;E\n"
    "B;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\n"
    "C;X2;K\"code\"\n"
    "C;X3;K\"DataA1\"\n"
    "C;X4;K\"DataB1\"\n"
    "C;X5;K\"DataC1\"\n"
    "C;X6;K\"DataD1\"\n"
    "C;X7;K\"DataE1\"\n"
    "C;X8;K\"Rng1\"\n"
    "C;X9;K\"targs1\"\n"
    "C;X1;Y2;K\"Ahrp\"\n"
    "C;X2;K\"Arep\"\n"
    "C;X3;K0.35\n"
    "C;X4;K1.5\n"
    "C;X5;K0\n"
    "C;X6;K0.15\n"
    "C;X7;K0\n"
    "C;X8;K50\n"
    "C;X9;K\"ground,structure,friend,mechanical,nonancient\"\n"
    "E\n";

/* One builder's whole order, from the arrival at the site through 3 build
 * times of the real frame loop. */
typedef struct {
    UnitData_t data;
    UnitProfile_t profile;
    UnitAbilities_t abils;
    UnitBalance_t balance;
    edict_t *worker, *site;
} hbrRun_t;

static uint32_t const hbr_barracks = MAKEFOURCC('h', 'b', 'a', 'r');

static void hbr_place(hbrRun_t *r, cstring_t race, cstring_t abils) {
    gameClient_t *client = &game.clients[0];
    vec2_t point = { 64.0f, 64.0f };

    setup_test_world();
    r->worker = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), -128.0f, -128.0f);
    r->data = *r->worker->data.UnitData, r->data.race = race;
    r->profile = (UnitProfile_t){ .builds = "hbar" };
    r->abils = (UnitAbilities_t){ .abilList = abils };
    r->worker->data.UnitData = &r->data;
    r->worker->data.UnitProfile = &r->profile;
    r->worker->data.UnitAbilities = &r->abils;
    r->worker->s.player = client->ps.number;
    r->worker->svflags |= SVF_MONSTER;
    r->worker->movetype = MOVETYPE_STEP;
    r->worker->stand = unit_stand;
    r->worker->think = monster_think;
    r->worker->collision = 16.0f;
    gi.LinkEntity(r->worker);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = G_UnitBalance(hbr_barracks)->goldCost;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = G_UnitBalance(hbr_barracks)->lumberCost;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;

    T_ASSERT(G_IssueBuildOrder(r->worker, hbr_barracks, &point));
    r->worker->s.origin2 = r->worker->goalentity->s.origin2;
    build_build(r->worker);
    r->site = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->s.class_id == hbr_barracks && ent != r->worker) r->site = ent;
    T_NOT_NULL(r->site);
    if (!r->site) return;
    r->balance = *r->site->data.UnitBalance, r->balance.buildTime = HBR_BUILD_TIME;
    r->site->data.UnitBalance = &r->balance;
}

static void hbr_run(void) {
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    FOR_LOOP(frame, HBR_BUILD_TIME * 1000 / FRAMETIME * 3) globals.RunFrame();
}

TEST(wc3_human_build, without_repair_places_the_foundation_and_never_builds_it) {
    slkTestData_t *rows = parse_slk_string(hbr_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    hbrRun_t r;
    float start;

    hbr_place(&r, STR_HUMAN, "AHbu");
    T_ASSERT(r.site && G_GetConstruction(r.site));
    if (r.site && G_GetConstruction(r.site)) {
        start = MAX(1.0f, r.site->health.max_value * 0.1f);
        T_EQ(G_GetConstruction(r.site)->type, CONSTRUCTION_HUMAN);
        T_FEQ(r.site->health.value, start, 0.001f);
        T_NULL(G_GetConstruction(r.site)->primary_builder);
        hbr_run();
        /* The foundation is still a site at its start life, and its builder stands idle beside it. */
        T_ASSERT(r.site->inuse && G_GetConstruction(r.site));
        if (G_GetConstruction(r.site)) T_FEQ(G_GetConstruction(r.site)->progress, 0.0f, 0.001f);
        T_FEQ(r.site->health.value, start, 0.001f);
        T_NULL(G_GetBuildwork(r.worker));
        T_ASSERT(r.worker->currentmove && r.worker->currentmove->think == ai_stand);
        T_ASSERT(r.worker->build != r.site);
        T_ASSERT(!(r.worker->s.renderfx & RF_HIDDEN));
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_human_build, with_repair_builds_the_foundation) {
    slkTestData_t *rows = parse_slk_string(hbr_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    hbrRun_t r;

    hbr_place(&r, STR_HUMAN, "AHbu,Ahrp");
    T_ASSERT(r.site && G_GetConstruction(r.site));
    if (r.site && G_GetConstruction(r.site)) {
        T_EQ(G_GetConstruction(r.site)->type, CONSTRUCTION_HUMAN);
        T_ASSERT(G_GetConstruction(r.site)->primary_builder == r.worker);
        hbr_run();
        T_ASSERT(r.site->inuse);
        T_NULL(G_GetConstruction(r.site));
        T_FEQ(r.site->health.value, r.site->health.max_value, 0.001f);
        T_ASSERT(!G_GetBuildwork(r.worker) || !G_GetBuildwork(r.worker)->ability); /* Repair released. */
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Retail's Orc-race Peon with "AHbu" alone: the race picks the Orc style, which needs no Repair. */
TEST(wc3_human_build, orc_race_builder_with_human_build_builds_without_repair) {
    hbrRun_t r;

    hbr_place(&r, STR_ORC, "AHbu");
    T_ASSERT(r.site && G_GetConstruction(r.site));
    if (r.site && G_GetConstruction(r.site)) {
        T_EQ(G_GetConstruction(r.site)->type, CONSTRUCTION_ORC);
        hbr_run();
        T_NULL(G_GetConstruction(r.site));
        T_ASSERT(!(r.worker->s.renderfx & RF_HIDDEN));
    }
}

#endif
