#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #756: Renew's WispRenewLoop and Restore's AcolyteRestoreLoop, their abilities' Effectsoundlooped, never
 * played. Measured in 1.29.2 (tools/oww.py retail --audio, probe pw2, docs/games/warcraft-3/ability-effect-sounds.md):
 * a Wisp renewing and an Acolyte restoring a damaged building each sound a loop for as long as the work lasts, which
 * fades out within about a second after it stops. The worker sounds its repair ability's loop while it works. */
#define RLS_LOOP 76 // sound index the capture gives the stock label WispRenewLoop

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Renew heals 1 per DataA over the building's reptm; Human repair's row names no loop. */
static char const rls_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"targs1\"\n"
    "C;Y2;X1;K\"Aren\"\nC;Y2;X2;K\"Aren\"\nC;Y2;X3;K1\nC;Y2;X4;K2\nC;Y2;X5;K128\n"
    "C;Y2;X6;K\"ground,structure,friend\"\n"
    "C;Y3;X1;K\"Ahrp\"\nC;Y3;X2;K\"Arep\"\nC;Y3;X3;K1\nC;Y3;X4;K2\nC;Y3;X5;K128\n"
    "C;Y3;X6;K\"ground,structure,friend\"\nE\n";
static char const rls_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsoundlooped\"\n"
    "C;Y2;X1;K\"Aren\"\nC;Y2;X2;K\"WispRenewLoop\"\nE\n";
static char const rls_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"WispRenewLoop\"\nC;Y2;X2;K\"renew.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"127\"\nE\n";

static int rls_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    return alias && !strncmp(alias, "WispRenewLoop", 13) ? RLS_LOOP : 0;
}

typedef struct {
    slkTestData_t *rows[3], *old[3];
    gameTestMedia_t media;
    UnitBalance_t balance;
    edict_t *worker, *building;
} rlsFix_t;

static cstring_t const rls_tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };

/* Player 0's worker with `abilities` beside its barracks at half health, with resources to pay. */
static void rls_setup(rlsFix_t *fix, UnitAbilities_t *abilities) {
    char const *const text[3] = { rls_ability_slk, rls_buff_slk, rls_sound_slk };
    gameClient_t *client = &game.clients[0];
    FOR_LOOP(i, 3) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(rls_tables[i], fix->rows[i]);
    setup_test_world();
    fix->media = game_test_media;
    game_test_media.SoundIndexAlias = rls_sound_index;
    fix->worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    fix->building = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64, 0);
    fix->worker->data.UnitAbilities = abilities;
    fix->worker->stand = unit_stand;
    fix->worker->collision = 16.0f, fix->building->collision = 32.0f;
    fix->worker->s.player = fix->building->s.player = client->ps.number;
    fix->balance = *fix->building->data.UnitBalance;
    fix->balance.reptm = 10, fix->balance.goldRep = 5, fix->balance.lumberRep = 3;
    fix->building->data.UnitBalance = &fix->balance;
    fix->building->health.max_value = 1000.0f, fix->building->health.value = 500.0f;
    fix->building->svflags |= SVF_MONSTER;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 100;
}

static void rls_done(rlsFix_t *fix) {
    game_test_media = fix->media;
    FOR_LOOP(i, 3) G_SetSLKRows(rls_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* Runs the worker's repair move `frames` times as the scheduler would, with the owner's client detached as the
 * existing repair tests do (the work charges the player and needs no layout). */
static void rls_work(edict_t *worker, uint32_t frames) {
    gameClient_t *saved = g_edicts[0].client;
    g_edicts[0].client = NULL;
    FOR_LOOP(i, frames) if (worker->currentmove && worker->currentmove->think) worker->currentmove->think(worker);
    g_edicts[0].client = saved;
}

TEST(wc3_repair_loop_sound, renew_sounds_its_loop_while_the_worker_works_and_stops_with_it) {
    UnitAbilities_t abilities = { .abilList = "Aren" };
    rlsFix_t fix;
    rls_setup(&fix, &abilities);
    T_EQ(fix.worker->s.sound, 0);
    T_ASSERT(S_OrderRepair(fix.worker, fix.building, MAKEFOURCC('A','r','e','n')));
    T_STREQ(fix.worker->currentmove->animation, "stand work");
    T_EQ(fix.worker->s.sound, RLS_LOOP);
    rls_work(fix.worker, 20);
    T_ASSERT(fix.building->health.value > 500.0f);
    T_EQ(fix.worker->s.sound, RLS_LOOP); /* still working */
    rls_work(fix.worker, 400); /* the building is whole: the work ends */
    T_FEQ(fix.building->health.value, 1000.0f, 0.001f);
    T_EQ(fix.worker->s.sound, 0);
    rls_done(&fix);
}

TEST(wc3_repair_loop_sound, a_stopped_renew_stops_its_loop) {
    UnitAbilities_t abilities = { .abilList = "Aren" };
    rlsFix_t fix;
    rls_setup(&fix, &abilities);
    T_ASSERT(S_OrderRepair(fix.worker, fix.building, MAKEFOURCC('A','r','e','n')));
    rls_work(fix.worker, 5);
    T_EQ(fix.worker->s.sound, RLS_LOOP);
    unit_issueimmediateorder(fix.worker, "stop");
    T_ASSERT(!G_GetBuildwork(fix.worker) || !G_GetBuildwork(fix.worker)->ability);
    T_EQ(fix.worker->s.sound, 0);
    rls_done(&fix);
}

TEST(wc3_repair_loop_sound, repair_whose_rows_name_no_loop_sounds_none) {
    UnitAbilities_t abilities = { .abilList = "Ahrp" };
    rlsFix_t fix;
    rls_setup(&fix, &abilities);
    fix.building->class_id = MAKEFOURCC('h','b','a','r');
    T_ASSERT(S_OrderRepair(fix.worker, fix.building, MAKEFOURCC('A','h','r','p')));
    T_STREQ(fix.worker->currentmove->animation, "stand work");
    T_EQ(fix.worker->s.sound, 0);
    rls_done(&fix);
}
#endif
