#ifdef BZ_TESTS
/* t_mine_workers.c — the Gold Mine Workers option (issue #565): over each mine the number of its harvesting player's
 * workers, a game-authored text tag sent only to a player whose client told the game cl_mine_workers is on
 * (docs/games/warcraft-3/economy-and-unit-presentation.md#gold-mine-workers). */
#include "test.h"
#include "../skills/s_skills.h"
#include "../hud/mine_workers.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void harvestgold_minegold(edict_t *ent);
bool run_test_jass(cstring_t src);

#define MWK_FIELDS 20 // fields; one text tag update is 18, a removal 5
#define MWK_LABELS 8  // labels; the most one test frame sends

/* One text tag the frame sent: what the client is told about a mine's label. */
typedef struct {
    int32_t id, players, attached;
    int32_t view; /* the machine of the player it is addressed to, -1 each */
    bool remove;
    char text[32];
} mwkLabel_t;

static struct {
    pfWriteType_t types[MWK_FIELDS];
    int32_t ints[MWK_FIELDS];
    char text[32];
    uint32_t count;
    mwkLabel_t labels[MWK_LABELS];
    uint32_t nlabels;
    int32_t view; /* the machine addressed now (gi.UnicastView) */
    uint32_t max_clients; /* game.max_clients before the test */
} mwk;

static char const mwk_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\nC;X6;K0\n"
    "C;X1;Y3;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K5\nC;X6;K200\n"
    "C;X1;Y4;K\"Aaha\"\nC;X2;K\"Aaha\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "E\n";

static void mwk_write(pfWriteType_t type, void const *value) {
    uint32_t const slot = mwk.count++;
    if (slot >= MWK_FIELDS || !value) return;
    mwk.types[slot] = type;
    if (type == PF_BYTE || type == PF_SHORT || type == PF_LONG) mwk.ints[slot] = *(int32_t const *)value;
    if (type == PF_STRING) strlcpy(mwk.text, value, sizeof(mwk.text));
}

/* A message sent to one client: keep it when it is a text tag with a game-owned id (the script's own run below
 * MAX_TEXTTAGS). */
static void mwk_unicast(edict_t *ent) {
    (void)ent;
    if (mwk.count >= 5 && mwk.ints[0] == svc_temp_entity && mwk.ints[1] == TE_TEXT_TAG && mwk.ints[2] >= MAX_TEXTTAGS &&
        mwk.nlabels < MWK_LABELS) {
        mwkLabel_t *l = &mwk.labels[mwk.nlabels++];
        *l = (mwkLabel_t){ .id = mwk.ints[2], .remove = mwk.ints[4] == 0, .view = mwk.view };
        if (!l->remove) l->players = mwk.ints[5], l->attached = mwk.ints[7], strlcpy(l->text, mwk.text, sizeof(l->text));
    }
    mwk.count = 0;
}

static void mwk_multicast(vec3_t const *origin, multicast_t to) { (void)origin, (void)to, mwk.count = 0; }
static void mwk_unicast_view(edict_t *ent, int32_t view) { (void)ent, mwk.view = view; }

/* What client i's player chose in Options, as its client tells the game before begin and on each change. */
static void mwk_option(uint32_t i, cstring_t value) {
    edict_t ent = { .client = &game.clients[i] };
    G_UserinfoCommand(&ent, 3, (cstring_t[]){ "userinfo", "cl_mine_workers", value });
}

/* The last label sent for a mine, NULL when none was. */
static mwkLabel_t const *mwk_label_for(edict_t const *mine) {
    mwkLabel_t const *found = NULL;
    FOR_LOOP(i, mwk.nlabels) if (mwk.labels[i].remove || mwk.labels[i].attached == (int32_t)(mine - globals.edicts))
        found = mwk.labels[i].remove ? found : &mwk.labels[i];
    return found;
}

static void mwk_frame(void) {
    mwk.nlabels = mwk.count = 0;
    G_UpdateMineWorkerLabels();
}

static edict_t *mwk_mine(float x) {
    static UnitAbilities_t const ab = { .abilList = "Agld" };
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), x, 0);
    mine->data.UnitAbilities = &ab, mine->resources = 12500, mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->health.value = mine->health.max_value = 9600.0f;
    return mine;
}

static edict_t *mwk_worker(uint32_t class_id, uint32_t player, float x) {
    edict_t *w = alloc_test_unit(class_id, x, -300.0f);
    w->s.player = player, w->stand = unit_stand, w->collision = 16.0f, w->unitinfo.MoveSpeed = 100.0f;
    unit_stand(w);
    return w;
}

/* Two clients, players 0 and 1, client 0 with the option on. */
static void mwk_begin(void) {
    memset(&mwk, 0, sizeof(mwk));
    mwk.max_clients = game.max_clients, mwk.view = -1;
    reset_entities(); setup_test_world(); level.time = 0;
    gi.Write = mwk_write, gi.multicast = mwk_multicast, gi.unicast = mwk_unicast, gi.UnicastView = mwk_unicast_view;
    game.max_clients = MAX(game.max_clients, 2u);
    game.clients[0].ps.number = 0, game.clients[1].ps.number = 1;
    mwk_option(0, "1"), mwk_option(1, "0");
    G_ResendMineWorkerLabels();
}

static void mwk_end(struct game_import const *saved, slkTestData_t *old, slkTestData_t *rows) {
    mwk_option(0, "0"), mwk_option(1, "0");
    mwk_frame(); /* frees every slot, so no later test inherits a label */
    game.max_clients = mwk.max_clients;
    gi = *saved;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Five Peasants on a mine show 5 to their player, one sent away shows 4, none removes the label. */
TEST(wc3_mine_workers, five_peasants_show_five_and_one_sent_away_shows_four) {
    struct game_import const saved = gi;
    slkTestData_t *rows = parse_slk_string(mwk_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *workers[5];
    mwkLabel_t const *label;

    mwk_begin();
    mine = mwk_mine(0);
    FOR_LOOP(i, 5) {
        workers[i] = mwk_worker(MAKEFOURCC('h','p','e','a'), 0, (float)i * 40.0f);
        T_ASSERT(harvest_gold_order(workers[i], mine));
        T_EQ(S_GoldMineOfWorker(workers[i]), mine);
    }
    mwk_frame();
    T_NOT_NULL(label = mwk_label_for(mine));
    if (label) {
        T_STREQ(label->text, "5");
        T_EQ(label->players, 1); /* player 0 only */
    }
    mwk_frame();
    T_EQ(mwk.nlabels, 0); /* an unchanged count sends nothing */

    unit_stand(workers[4]);
    T_NULL(S_GoldMineOfWorker(workers[4]));
    mwk_frame();
    T_NOT_NULL(label = mwk_label_for(mine));
    if (label) T_STREQ(label->text, "4");

    FOR_LOOP(i, 4) unit_stand(workers[i]);
    mwk_frame();
    T_EQ(mwk.nlabels, 1);
    T_ASSERT(mwk.labels[0].remove);

    mwk_end(&saved, old, rows);
}

/* A worker inside the mine and one carrying gold back still count: each is assigned to it, not only the occupant. */
TEST(wc3_mine_workers, the_miner_inside_and_the_one_returning_count) {
    struct game_import const saved = gi;
    slkTestData_t *rows = parse_slk_string(mwk_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *inside, *waiting;
    mwkLabel_t const *label;

    mwk_begin();
    mine = mwk_mine(0);
    inside = mwk_worker(MAKEFOURCC('o','p','e','o'), 0, 0);
    waiting = mwk_worker(MAKEFOURCC('o','p','e','o'), 0, 40);
    T_ASSERT(harvest_gold_order(inside, mine));
    T_ASSERT(harvest_gold_order(waiting, mine));
    harvestgold_minegold(inside);
    harvestgold_minegold(waiting); /* capacity 1: this one waits outside */
    T_ASSERT(S_GoldMineWorkerIsInside(inside));
    T_ASSERT(!S_GoldMineWorkerIsInside(waiting));
    mwk_frame();
    T_NOT_NULL(label = mwk_label_for(mine));
    if (label) T_STREQ(label->text, "2");

    mwk_end(&saved, old, rows);
}

/* Acolytes on a Haunted Gold Mine count for their player; the enemy, with no worker there, is shown nothing. */
TEST(wc3_mine_workers, an_enemys_haunted_mine_shows_nothing_to_the_other_player) {
    struct game_import const saved = gi;
    slkTestData_t *rows = parse_slk_string(mwk_slk), *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_bgm = { .abilList = "Abgm" };
    static UnitAbilities_t const ab_aha = { .abilList = "Aaha" };
    edict_t *parent, *haunted, *aco[3];
    mwkLabel_t const *label;

    mwk_begin();
    mwk_option(1, "1"); /* both players have it on: each is told only of its own workers */
    parent = mwk_mine(0);
    haunted = alloc_test_unit(MAKEFOURCC('u','g','o','l'), 0, 0);
    haunted->data.UnitAbilities = &ab_bgm, haunted->s.player = 1;
    haunted->health.value = haunted->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(haunted, parent));
    FOR_LOOP(i, 3) {
        aco[i] = mwk_worker(MAKEFOURCC('u','a','c','o'), 1, 0);
        aco[i]->data.UnitAbilities = &ab_aha;
        T_ASSERT(S_AcolyteHarvestOrder(aco[i], haunted));
        aco[i]->currentmove->think(aco[i]);
        T_EQ(S_GoldMineOfWorker(aco[i]), haunted);
    }
    mwk_frame();
    T_NULL(mwk_label_for(parent)); /* the hidden mine under the Haunted one carries none */
    T_NOT_NULL(label = mwk_label_for(haunted));
    if (label) {
        T_STREQ(label->text, "3");
        T_EQ(label->players, 1 << 1); /* player 1's own; player 0 is never told */
    }

    mwk_end(&saved, old, rows);
}

/* The option off shows nothing; turning it on in a game sends the label, turning it off takes it away. */
TEST(wc3_mine_workers, the_option_off_shows_nothing) {
    struct game_import const saved = gi;
    slkTestData_t *rows = parse_slk_string(mwk_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *workers[5];

    mwk_begin();
    mwk_option(0, "0");
    mine = mwk_mine(0);
    FOR_LOOP(i, 5) {
        workers[i] = mwk_worker(MAKEFOURCC('h','p','e','a'), 0, (float)i * 40.0f);
        T_ASSERT(harvest_gold_order(workers[i], mine));
    }
    mwk_frame();
    T_EQ(mwk.nlabels, 0);
    mwk_option(0, "1");
    mwk_frame();
    T_NOT_NULL(mwk_label_for(mine));
    mwk_option(0, "0");
    mwk_frame();
    T_EQ(mwk.nlabels, 1);
    T_ASSERT(mwk.labels[0].remove);

    mwk_end(&saved, old, rows);
}

/* Two machines on one player (the co-op campaign) choose for themselves, and each is told of its own labels alone. The
 * choice was the player's, so a guest's showed the counts on the host's screen or took them away (#3303). */
TEST(wc3_mine_workers, each_machine_of_a_player_shows_its_own) {
    struct game_import const saved = gi;
    slkTestData_t *rows = parse_slk_string(mwk_slk), *old = G_SetSLKRows("AbilityData", rows);
    static struct { uint32_t view; cstring_t box; bool remove; } const steps[] = {
        { 1, "0", false }, /* the guest's box off: the host's label, which was on, is the only one */
        { 1, "1", false }, /* on: its own */
        { 0, "0", true },  /* the host's off: the guest's stays */
        { 1, "0", true },
    };
    static int32_t const told[] = { 0, 1, 0, 1 }; /* the machine each step tells something */
    edict_t *mine;

    mwk_begin();
    mine = mwk_mine(0);
    T_ASSERT(harvest_gold_order(mwk_worker(MAKEFOURCC('h','p','e','a'), 0, 0), mine));
    FOR_LOOP(i, sizeof(steps) / sizeof(*steps)) {
        globals.ClientView(&g_edicts[0], steps[i].view, CLIENT_VIEW_ENTER);
        mwk_option(0, steps[i].box);
        globals.ClientView(&g_edicts[0], steps[i].view, CLIENT_VIEW_EXIT);
        mwk_frame();
        T_EQ(mwk.nlabels, 1);
        T_EQ(mwk.labels[0].view, told[i]);
        T_EQ(mwk.labels[0].remove, steps[i].remove);
        if (!steps[i].remove) T_STREQ(mwk.labels[0].text, "1");
    }
    G_ResetClientViews();
    mwk_end(&saved, old, rows);
}

/* A cutscene hides the player's interface and the counts with it, which stood over every mine its camera passed. They
 * are back when it ends. */
TEST(wc3_mine_workers, a_cutscene_hides_the_counts) {
    struct game_import const saved = gi;
    slkTestData_t *rows = parse_slk_string(mwk_slk), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t const ui = game.clients[0].ps.client_ui_state;
    edict_t *mine;

    mwk_begin();
    game.clients[0].ps.client_ui_state = CLIENT_UI_GAME;
    mine = mwk_mine(0);
    T_ASSERT(harvest_gold_order(mwk_worker(MAKEFOURCC('h','p','e','a'), 0, 0), mine));
    mwk_frame();
    T_NOT_NULL(mwk_label_for(mine));
    game.clients[0].ps.client_ui_state = CLIENT_UI_CINEMATIC;
    mwk_frame();
    T_EQ(mwk.nlabels, 1);
    T_ASSERT(mwk.labels[0].remove);
    mwk_frame();
    T_EQ(mwk.nlabels, 0);
    game.clients[0].ps.client_ui_state = CLIENT_UI_GAME;
    mwk_frame();
    T_NOT_NULL(mwk_label_for(mine));

    game.clients[0].ps.client_ui_state = ui;
    mwk_end(&saved, old, rows);
}

/* The real scheduler sends the labels, and a client that begins again (a load, a rejoin) is sent them anew. */
TEST(wc3_mine_workers, the_frame_sends_labels_and_a_begin_sends_them_again) {
    struct game_import const saved = gi;
    slkTestData_t *rows = parse_slk_string(mwk_slk), *old = G_SetSLKRows("AbilityData", rows);
    bool const started = level.started, scripts = level.scriptsStarted;
    edict_t *mine, *worker;

    mwk_begin();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* the frame runs its VM */
    mine = mwk_mine(0);
    worker = mwk_worker(MAKEFOURCC('h','p','e','a'), 0, 0);
    T_ASSERT(harvest_gold_order(worker, mine));
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    mwk.nlabels = 0;
    globals.RunFrame();
    T_NOT_NULL(mwk_label_for(mine));
    mwk_frame();
    T_NULL(mwk_label_for(mine));
    G_ResendMineWorkerLabels();
    mwk_frame();
    T_NOT_NULL(mwk_label_for(mine));

    level.started = started, level.scriptsStarted = scripts;
    mwk_end(&saved, old, rows);
}
#endif
