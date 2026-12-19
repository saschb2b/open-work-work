#ifdef BZ_TESTS
/*
 * t_building_sell_deconstruct.c - regression coverage for issue #2787:
 * selling and deconstructing completed structures via Charge Gold and Lumber
 * (AAns), zero-duration Wind Walk (AOwk), Channel (ANcl), ranged/self-cast
 * Unsummon Building (Auns), custom w3a command-card mana cost resolution, and
 * same-tick footprint release after RemoveUnit / KillUnit / ShowUnit(false).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define BSD_4CC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define BSD_AANS BSD_4CC('A', 'A', 'n', 's')
#define BSD_AUNS BSD_4CC('A', 'u', 'n', 's')
#define BSD_AOWK BSD_4CC('A', 'O', 'w', 'k')
#define BSD_ANCL BSD_4CC('A', 'N', 'c', 'l')
#define BSD_BUNS BSD_4CC('B', 'u', 'n', 's')
#define BSD_BOWK BSD_4CC('B', 'O', 'w', 'k')

/* Custom w3a rawcodes */
#define BSD_SELL_FREE BSD_4CC('A', '0', 'S', '0')   /* AAns: 0g/0l, order=unwindwalk */
#define BSD_SELL_COST BSD_4CC('A', '0', 'S', '1')   /* AAns: 100g/25l, order=roar */
#define BSD_SELL_COOL BSD_4CC('A', '0', 'S', '2')   /* AAns: 50g/0l, amcs=20, acdn=5, order=neutralspell */
#define BSD_SELL_PATR BSD_4CC('A', '0', 'S', '3')   /* AAns: 30g/0l, Ans6=0 (charge clicking player) */
#define BSD_SELL_WW0  BSD_4CC('A', '0', 'W', '0')   /* AOwk: 0 dur, 0 mana, Element TD Sell Tower */
#define BSD_SELL_CH   BSD_4CC('A', '0', 'C', '0')   /* ANcl: 0 follow, instant, visible, order=howlofterror */
#define BSD_AUNS_RNG  BSD_4CC('A', '0', 'U', '1')   /* Auns: Rng1=600, DataA=0.75, DataB=200 */
#define BSD_AUNS_SELF BSD_4CC('A', '0', 'U', '2')   /* Auns: targs=structure,self, DataA=0.5, DataB=500 */

#define BSD_UNWINDWALK_ID 852130 // order id for "unwindwalk"
#define BSD_ROAR_ID       852164 // order id for "roar"
#define BSD_NEUTRAL_ID    852630 // order id for "neutralspell"

static char const bsd_ability_slk[] =
    "ID;PWXL;N;E\nB;X15;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\nC;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\n"
    "C;X10;K\"DataA1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\nC;X13;K\"DataE1\"\nC;X14;K\"DataF1\"\nC;X15;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AAns\"\nC;X2;K\"AAns\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K50\nC;X11;K0\nC;X12;K0\nC;X13;K\"neutralspell\"\nC;X14;K1\nC;X15;K\"_\"\n"
    "C;X1;Y3;K\"Auns\"\nC;X2;K\"Auns\"\nC;X3;K1\nC;X4;K\"structure,player\"\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K0.5\nC;X11;K50\nC;X12;K0\nC;X13;K0\nC;X14;K0\nC;X15;K\"Buns\"\n"
    "C;X1;Y4;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K75\nC;X6;K5\nC;X7;K0\nC;X8;K20\nC;X9;K20\n"
    "C;X10;K0.6\nC;X11;K0.1\nC;X12;K40\nC;X13;K0\nC;X14;K0\nC;X15;K\"BOwk\"\n"
    "C;X1;Y5;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K50\nC;X6;K0\nC;X7;K500\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K180\nC;X11;K0\nC;X12;K0\nC;X13;K1\nC;X14;K\"channel\"\nC;X15;K\"_\"\n"
    "E\n";

static unitModification_t bsd_free_mods[] = {
    { BSD_4CC('a','a','r','t'), mod_string, 0, 0, "ReplaceableTextures\\CommandButtons\\BTNChestOfGold.blp" },
    { BSD_4CC('a','t','p','1'), mod_string, 1, 0, "Sell House" },
    { BSD_4CC('a','h','k','y'), mod_string, 0, 0, "X" },
    { BSD_4CC('a','b','p','x'), mod_int, 0, 0, &(int32_t){ 0 } },
    { BSD_4CC('a','b','p','y'), mod_int, 0, 0, &(int32_t){ 2 } },
    { BSD_4CC('N','d','t','1'), mod_int, 1, 1, &(int32_t){ 0 } },
    { BSD_4CC('N','d','t','2'), mod_int, 1, 2, &(int32_t){ 0 } },
    { BSD_4CC('A','n','s','5'), mod_string, 1, 5, "unwindwalk" },
};
static unitModification_t bsd_cost_mods[] = {
    { BSD_4CC('a','a','r','t'), mod_string, 0, 0, "ReplaceableTextures\\CommandButtons\\BTNReturnGoods.blp" },
    { BSD_4CC('a','t','p','1'), mod_string, 1, 0, "Charge Salvage" },
    { BSD_4CC('a','h','k','y'), mod_string, 0, 0, "G" },
    { BSD_4CC('a','b','p','x'), mod_int, 0, 0, &(int32_t){ 1 } },
    { BSD_4CC('a','b','p','y'), mod_int, 0, 0, &(int32_t){ 2 } },
    { BSD_4CC('N','d','t','1'), mod_int, 1, 1, &(int32_t){ 100 } },
    { BSD_4CC('N','d','t','2'), mod_int, 1, 2, &(int32_t){ 25 } },
    { BSD_4CC('A','n','s','5'), mod_string, 1, 5, "roar" },
};
static unitModification_t bsd_cool_mods[] = {
    { BSD_4CC('a','a','r','t'), mod_string, 0, 0, "ReplaceableTextures\\CommandButtons\\BTNReturnGoods.blp" },
    { BSD_4CC('a','t','p','1'), mod_string, 1, 0, "Neutral Charge" },
    { BSD_4CC('a','m','c','s'), mod_int, 1, 0, &(int32_t){ 20 } },
    { BSD_4CC('a','c','d','n'), mod_unreal, 1, 0, &(float){ 5.0f } },
};
static unitModification_t bsd_patr_mods[] = {
    { BSD_4CC('a','a','r','t'), mod_string, 0, 0, "ReplaceableTextures\\CommandButtons\\BTNReturnGoods.blp" },
    { BSD_4CC('a','t','p','1'), mod_string, 1, 0, "Patron Charge" },
    { BSD_4CC('N','d','t','1'), mod_int, 1, 1, &(int32_t){ 30 } },
    { BSD_4CC('A','n','s','6'), mod_int, 1, 6, &(int32_t){ 0 } },
};
static unitModification_t bsd_ww0_mods[] = {
    { BSD_4CC('a','a','r','t'), mod_string, 0, 0, "ReplaceableTextures\\CommandButtons\\BTNDemolish.blp" },
    { BSD_4CC('a','t','p','1'), mod_string, 1, 0, "Sell Tower" },
    { BSD_4CC('a','h','k','y'), mod_string, 0, 0, "S" },
    { BSD_4CC('a','b','p','x'), mod_int, 0, 0, &(int32_t){ 2 } },
    { BSD_4CC('a','b','p','y'), mod_int, 0, 0, &(int32_t){ 1 } },
    { BSD_4CC('a','h','e','r'), mod_int, 0, 0, &(int32_t){ 0 } },
    { BSD_4CC('a','m','c','s'), mod_int, 1, 0, &(int32_t){ 0 } },
    { BSD_4CC('a','c','d','n'), mod_unreal, 1, 0, &(float){ 0.0f } },
    { BSD_4CC('a','d','u','r'), mod_unreal, 1, 0, &(float){ 0.0f } },
    { BSD_4CC('a','h','d','u'), mod_unreal, 1, 0, &(float){ 0.0f } },
};
static unitModification_t bsd_ch_mods[] = {
    { BSD_4CC('a','a','r','t'), mod_string, 0, 0, "ReplaceableTextures\\CommandButtons\\BTNPillage.blp" },
    { BSD_4CC('a','t','p','1'), mod_string, 1, 0, "Channel Sell" },
    { BSD_4CC('a','h','k','y'), mod_string, 0, 0, "D" },
    { BSD_4CC('a','b','p','x'), mod_int, 0, 0, &(int32_t){ 3 } },
    { BSD_4CC('a','b','p','y'), mod_int, 0, 0, &(int32_t){ 1 } },
    { BSD_4CC('a','m','c','s'), mod_int, 1, 0, &(int32_t){ 0 } },
    { BSD_4CC('N','c','l','1'), mod_unreal, 1, 1, &(float){ 0.0f } },
    { BSD_4CC('N','c','l','2'), mod_int, 1, 2, &(int32_t){ 0 } },
    { BSD_4CC('N','c','l','3'), mod_int, 1, 3, &(int32_t){ 17 } },
    { BSD_4CC('N','c','l','5'), mod_int, 1, 5, &(int32_t){ 0 } },
    { BSD_4CC('N','c','l','6'), mod_string, 1, 6, "howlofterror" },
};
static unitModification_t bsd_auns_rng_mods[] = {
    { BSD_4CC('a','r','a','n'), mod_unreal, 1, 0, &(float){ 600.0f } },
    { BSD_4CC('S','a','l','1'), mod_unreal, 1, 1, &(float){ 0.75f } },
    { BSD_4CC('S','a','l','2'), mod_int, 1, 2, &(int32_t){ 200 } },
};
static unitModification_t bsd_auns_self_mods[] = {
    { BSD_4CC('a','t','a','r'), mod_string, 1, 0, "structure,self" },
    { BSD_4CC('S','a','l','1'), mod_unreal, 1, 1, &(float){ 0.5f } },
    { BSD_4CC('S','a','l','2'), mod_int, 1, 2, &(int32_t){ 500 } },
};
static unitData_t bsd_custom_abilities[] = {
    { BSD_AANS, BSD_SELL_FREE, sizeof(bsd_free_mods) / sizeof(*bsd_free_mods), bsd_free_mods },
    { BSD_AANS, BSD_SELL_COST, sizeof(bsd_cost_mods) / sizeof(*bsd_cost_mods), bsd_cost_mods },
    { BSD_AANS, BSD_SELL_COOL, sizeof(bsd_cool_mods) / sizeof(*bsd_cool_mods), bsd_cool_mods },
    { BSD_AANS, BSD_SELL_PATR, sizeof(bsd_patr_mods) / sizeof(*bsd_patr_mods), bsd_patr_mods },
    { BSD_AOWK, BSD_SELL_WW0,  sizeof(bsd_ww0_mods)  / sizeof(*bsd_ww0_mods),  bsd_ww0_mods  },
    { BSD_ANCL, BSD_SELL_CH,   sizeof(bsd_ch_mods)   / sizeof(*bsd_ch_mods),   bsd_ch_mods   },
    { BSD_AUNS, BSD_AUNS_RNG,  sizeof(bsd_auns_rng_mods)  / sizeof(*bsd_auns_rng_mods),  bsd_auns_rng_mods  },
    { BSD_AUNS, BSD_AUNS_SELF, sizeof(bsd_auns_self_mods) / sizeof(*bsd_auns_self_mods), bsd_auns_self_mods },
};
static mapInfo_t const bsd_map = {
    .num_userCreatedAbilities = sizeof(bsd_custom_abilities) / sizeof(*bsd_custom_abilities),
    .userCreatedAbilities = bsd_custom_abilities,
};

typedef struct {
    slkTestData_t *rows, *old;
    gameClient_t *client;
} bsdFix_t;

static void bsd_begin(bsdFix_t *f) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    f->rows = parse_slk_string(bsd_ability_slk);
    f->old = G_SetSLKRows("AbilityData", f->rows);
    G_SetMapAbilityOverrides(&bsd_map);
    f->client = &game.clients[0];
    f->client->ps.number = 0;
    g_edicts[0].client = f->client;
}

static void bsd_end(bsdFix_t *f) {
    G_SetMapAbilityOverrides(NULL);
    G_SetSLKRows("AbilityData", f->old);
    free_slk_rows(f->rows);
}

static edict_t *bsd_building(float x, float y, UnitAbilities_t const *ab, UnitBalance_t const *bal) {
    edict_t *b = alloc_test_unit(BSD_4CC('h', 'h', 'o', 'u'), x, y);
    b->s.player = 0;
    b->svflags |= SVF_MONSTER;
    b->s.flags |= EF_BUILDING;
    b->targtype = TARG_STRUCTURE;
    b->aiflags |= AI_IMMOBILE;
    b->movetype = MOVETYPE_NONE;
    b->collision = 64.0f;
    b->health.value = b->health.max_value = 500.0f;
    b->die = unit_die;
    b->stand = unit_stand;
    if (ab) b->data.UnitAbilities = ab;
    if (bal) b->data.UnitBalance = bal;
    return b;
}

static uint32_t bsd_count_events(edict_t *unit, EVENTTYPE type, int32_t value, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *ev = G_QueuedEvent(i);
        if (ev->type == type && ev->edict == unit && (value < 0 || ev->value == value)) n++;
    }
    return n;
}

static gameCommandButton_t const *bsd_find_button(gameCommandButton_t const *buttons, uint8_t count, cstring_t code) {
    FOR_LOOP(i, count)
        if (!strcmp(buttons[i].command, code)) return &buttons[i];
    return NULL;
}

/* Retail 1.29.2 (#2787): Charge Gold and Lumber (AAns) appears on a building's command card,
 * formats its DataA/DataB gold/lumber costs in tooltips, answers its DataE Base Order ID,
 * fires ISSUED_ORDER + SPELL_EFFECT (no CHANNEL/CAST/FINISH/ENDCAST), ignores mana/cooldown,
 * and deducts gold and lumber. */
TEST(wc3_building_sell, aans_command_card_tooltip_orders_and_resource_charge) {
    static UnitAbilities_t const ab_all = { .abilList = "A0S0,A0S1,A0S2" };
    static UnitAbilities_t const ab_free = { .abilList = "A0S0" };
    static UnitBalance_t const bal = { .maxHealth = 500, .isBuilding = true, .goldCost = 80, .lumberCost = 20 };
    bsdFix_t f;
    gameCommandButton_t buttons[12];
    char tip[1024];

    bsd_begin(&f);
    edict_t *house = bsd_building(0.0f, 0.0f, &ab_all, &bal);
    edict_t *player = &g_edicts[0];
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 200;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 50;

    uint8_t const count = G_GetCommandButtons(house, buttons, 12);
    gameCommandButton_t const *b_free = bsd_find_button(buttons, count, "A0S0");
    gameCommandButton_t const *b_cost = bsd_find_button(buttons, count, "A0S1");
    T_NOT_NULL(b_free);
    T_NOT_NULL(b_cost);
    if (b_free) T_EQ(b_free->hotkey, 'X');
    if (b_cost) T_EQ(b_cost->hotkey, 'G');

    /* Tooltip for A0S1 (DataA=100, DataB=25) shows gold and lumber cost icons. */
    if (b_cost) {
        G_SelectEntity(f.client, house);
        UI_SetCurrentClient(f.client);
        UI_FormatCommandTooltip(b_cost, tip, sizeof(tip));
        UI_SetCurrentClient(NULL);
        T_NOT_NULL(strstr(tip, "100"));
        T_NOT_NULL(strstr(tip, "25"));
    }

    /* Clicking A0S0 fires ISSUED_ORDER (unwindwalk) + SPELL_EFFECT ('A0S0') and no spell cast phases. */
    uint32_t from = level.events.write;
    cstring_t click_free[] = { "button", "A0S0" };
    G_ClientCommand(player, 2, click_free);
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_ISSUED_ORDER, BSD_UNWINDWALK_ID, from), 1u);
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_SELL_FREE, from), 1u);
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_CHANNEL, -1, from), 0u);
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_CAST, -1, from), 0u);
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_FINISH, -1, from), 0u);
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_ENDCAST, -1, from), 0u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 200);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 50);

    /* A0S1 (100g/25l) refuses insufficient gold and insufficient lumber without deducting or firing events. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 50;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 50;
    from = level.events.write;
    T_ASSERT(!unit_issueimmediateorder(house, "roar"));
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_EFFECT, -1, from), 0u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 50);

    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 100;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 10;
    from = level.events.write;
    T_ASSERT(!unit_issueimmediateorder(house, "roar"));
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_EFFECT, -1, from), 0u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 10);

    /* With sufficient gold and lumber, A0S1 succeeds, fires ISSUED_ORDER + SPELL_EFFECT, and deducts 100g/25l. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 200;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 50;
    from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(house, "roar"));
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_ISSUED_ORDER, BSD_ROAR_ID, from), 1u);
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_SELL_COST, from), 1u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 100);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 25);

    /* A0S2 (50g, amcs=20, acdn=5s) ignores mana and cooldown just like retail 1.29.2 CAbilityNeutralSpell. */
    house->mana.value = 0.0f;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 200;
    from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(house, "neutralspell"));
    T_ASSERT(unit_issueimmediateorder(house, "neutralspell"));
    T_EQ(bsd_count_events(house, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_SELL_COOL, from), 2u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 100);

    /* Negative control: building with ONLY A0S0 (DataE="unwindwalk") refuses "neutralspell" and takes "unwindwalk". */
    edict_t *only = bsd_building(256.0f, 0.0f, &ab_free, &bal);
    T_ASSERT(!unit_issueimmediateorder(only, "neutralspell"));
    from = level.events.write;
    T_ASSERT(G_IssueImmediateOrderById(only, BSD_UNWINDWALK_ID));
    T_EQ(bsd_count_events(only, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_SELL_FREE, from), 1u);

    /* Mobile unit with AAns also executes cleanly. */
    edict_t *foot = alloc_test_unit(BSD_4CC('h', 'f', 'o', 'o'), 512.0f, 0.0f);
    foot->s.player = 0; foot->svflags |= SVF_MONSTER; foot->targtype = TARG_GROUND;
    foot->health.value = foot->health.max_value = 420.0f;
    T_ASSERT(G_ActorAddSkill(foot, BSD_AANS));
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 100;
    from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(foot, "neutralspell"));
    T_EQ(bsd_count_events(foot, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_AANS, from), 1u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 50);

    /* Ans6=0 (Charge Owning Player = false): script order without clicking player returns false;
     * player click charges the clicking client. */
    static UnitAbilities_t const ab_patr = { .abilList = "A0S3" };
    edict_t *patr_b = bsd_building(768.0f, 0.0f, &ab_patr, &bal);
    T_ASSERT(!unit_issueimmediateorder(patr_b, "neutralspell"));
    G_DeselectEntity(f.client, house);
    G_SelectEntity(f.client, patr_b);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 100;
    from = level.events.write;
    cstring_t click_patr[] = { "button", "A0S3" };
    G_ClientCommand(player, 2, click_patr);
    T_EQ(bsd_count_events(patr_b, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_SELL_PATR, from), 1u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 70);

    /* SetPlayerAbilityAvailable(false) hides AAns from the command card and refuses execution. */
    G_SetPlayerAbilityAvailable(f.client, BSD_SELL_FREE, false);
    uint8_t const hidden_count = G_GetCommandButtons(only, buttons, 12);
    T_NULL(bsd_find_button(buttons, hidden_count, "A0S0"));
    T_ASSERT(!unit_issueimmediateorder(only, "unwindwalk"));
    G_ClearPlayerAbilityAvailability(f.client);

    bsd_end(&f);
}

/* Retail 1.29.2 (#2787): Zero-duration Wind Walk (Element TD Sell Tower) and Channel on a building
 * show their own w3a mana cost (not the base AOwk/ANcl cost) and cast cleanly on 0-mana buildings. */
TEST(wc3_building_sell, zero_duration_wind_walk_and_channel_sell_on_building) {
    static UnitAbilities_t const ab = { .abilList = "A0W0,A0C0" };
    static UnitBalance_t const bal = { .maxHealth = 500, .isBuilding = true };
    bsdFix_t f;
    gameCommandButton_t buttons[12];

    bsd_begin(&f);
    edict_t *tower = bsd_building(0.0f, 0.0f, &ab, &bal);
    tower->mana.value = tower->mana.max_value = 0.0f;

    uint8_t const count = G_GetCommandButtons(tower, buttons, 12);
    gameCommandButton_t const *b_ww = bsd_find_button(buttons, count, "A0W0");
    gameCommandButton_t const *b_ch = bsd_find_button(buttons, count, "A0C0");
    T_NOT_NULL(b_ww);
    T_NOT_NULL(b_ch);
    /* Custom w3a amcs=0 must override base AOwk (75) and ANcl (50) on the command card. */
    T_FEQ(b_ww->manacost, 0.0f, 0.001f);
    T_EQ(b_ww->mana_dimmed, 0);
    T_FEQ(b_ch->manacost, 0.0f, 0.001f);
    T_EQ(b_ch->mana_dimmed, 0);

    uint32_t from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(tower, "windwalk"));
    T_EQ(bsd_count_events(tower, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_SELL_WW0, from), 1u);
    T_EQ(G_UnitStatusLevel(tower, BSD_BOWK), 1u);

    from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(tower, "howlofterror"));
    T_EQ(bsd_count_events(tower, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)BSD_SELL_CH, from), 1u);
    bsd_end(&f);
}

/* Retail 1.29.2 (#2787): Custom Auns honors authored Rng1 (ranged worker cast without melee walk,
 * immobile building caster within Rng1, out-of-range refusal) and self-cast when targs includes self. */
TEST(wc3_building_sell, unsummon_honors_authored_range_immobile_caster_and_self_targs) {
    static UnitAbilities_t const ab_rng = { .abilList = "A0U1" };
    static UnitAbilities_t const ab_self = { .abilList = "A0U2" };
    static UnitAbilities_t const ab_stock = { .abilList = "Auns" };
    static UnitBalance_t const bal = { .maxHealth = 200, .isBuilding = true, .goldCost = 200, .lumberCost = 80 };
    static UnitData_t const undead = { .race = STR_UNDEAD }; /* the only race Unsummon Building takes (#2837) */
    bsdFix_t f;

    bsd_begin(&f);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;

    /* Ranged worker at dist 450 <= Rng1(600) starts demolition immediately without walking into melee. */
    edict_t *worker = alloc_test_unit(BSD_4CC('u', 'a', 'c', 'o'), -450.0f, 0.0f);
    worker->s.player = 0; worker->svflags |= SVF_MONSTER; worker->targtype = TARG_GROUND;
    worker->health.value = worker->health.max_value = 220.0f;
    worker->collision = 16.0f; worker->unitinfo.MoveSpeed = 220.0f;
    worker->movetype = MOVETYPE_STEP; worker->think = monster_think; worker->stand = unit_stand;
    worker->data.UnitAbilities = &ab_rng;
    edict_t *target = bsd_building(0.0f, 0.0f, NULL, &bal);
    target->data.UnitData = &undead;
    target->health.value = target->health.max_value = 200.0f;

    T_ASSERT(unit_issuetargetorder(worker, "unsummon", target));
    T_EQ(G_UnitStatusLevel(target, BSD_BUNS), 1u);
    T_FEQ(worker->s.origin2.x, -450.0f, 0.01f);

    /* Tick through demolition: DataB=200 DPS destroys 200 HP in 1.0s and refunds 75% (150g/60l). */
    FOR_LOOP(i, 12) { level.time += FRAMETIME; G_RunEntities(); }
    T_ASSERT(M_IsDead(target));
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 150);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 60);

    /* Immobile building with Rng1=600 unsummons another building at 400 and refuses one at 1000. */
    edict_t *caster_b = bsd_building(0.0f, 400.0f, &ab_rng, &bal);
    edict_t *near_b = bsd_building(400.0f, 400.0f, NULL, &bal);
    edict_t *far_b = bsd_building(1000.0f, 400.0f, NULL, &bal);
    near_b->data.UnitData = far_b->data.UnitData = &undead;
    near_b->health.value = near_b->health.max_value = 200.0f;
    far_b->health.value = far_b->health.max_value = 200.0f;
    T_ASSERT(!unit_issuetargetorder(caster_b, "unsummon", far_b));
    T_EQ(G_UnitStatusLevel(far_b, BSD_BUNS), 0u);
    T_ASSERT(unit_issuetargetorder(caster_b, "unsummon", near_b));
    T_EQ(G_UnitStatusLevel(near_b, BSD_BUNS), 1u);

    /* Self-cast Auns: targs="structure,self" succeeds; stock targs="structure,player" rejects self. */
    edict_t *self_ok = bsd_building(0.0f, 800.0f, &ab_self, &bal);
    self_ok->data.UnitData = &undead;
    self_ok->health.value = self_ok->health.max_value = 200.0f;
    T_ASSERT(unit_issuetargetorder(self_ok, "unsummon", self_ok));
    T_EQ(G_UnitStatusLevel(self_ok, BSD_BUNS), 1u);

    edict_t *self_no = bsd_building(400.0f, 800.0f, &ab_stock, &bal);
    self_no->data.UnitData = &undead;
    self_no->health.value = self_no->health.max_value = 200.0f;
    T_ASSERT(!unit_issuetargetorder(self_no, "unsummon", self_no));
    T_EQ(G_UnitStatusLevel(self_no, BSD_BUNS), 0u);

    bsd_end(&f);
}

/* Retail 1.29.2 (#2787): Removing (RemoveUnit), hiding (ShowUnit false), or killing/unsummoning
 * a building releases its placement footprint immediately on the same tick. */
TEST(wc3_building_sell, remove_hide_and_kill_release_placement_immediately) {
    static uint8_t cells[64 * 64];
    static UnitBalance_t const bal = { .maxHealth = 500, .isBuilding = true };
    bsdFix_t f;
    vec2_t const spot = { 0.0f, 0.0f };

    memset(cells, 0, sizeof(cells));
    bsd_begin(&f);
    setup_test_pathmap(64, 64, cells);
    edict_t *builder = alloc_test_unit(BSD_4CC('h', 'p', 'e', 'a'), -192.0f, 0.0f);
    builder->s.player = 0; builder->svflags |= SVF_MONSTER;

    /* 1. RemoveUnit (deferred free before G_RunDeferredFrees) opens the site and clears selection on the same tick. */
    edict_t *h1 = bsd_building(0.0f, 0.0f, NULL, &bal);
    CM_BakeStaticObstacles();
    G_SelectEntity(f.client, h1);
    T_EQ(G_GetMainSelectedUnit(f.client), h1);
    T_NE(G_EvaluateBuildPlacement(builder, BSD_4CC('h', 'h', 'o', 'u'), &spot, NULL), PLACE_OK);
    G_DeferScriptUnitRemoval(h1);
    T_NULL(G_GetMainSelectedUnit(f.client));
    T_EQ(G_EvaluateBuildPlacement(builder, BSD_4CC('h', 'h', 'o', 'u'), &spot, NULL), PLACE_OK);
    G_RunDeferredFrees();

    /* 2. ShowUnit(false) (UNIT_FLAG_SCRIPT_HIDDEN + RF_HIDDEN) opens the site on the same tick. */
    edict_t *h2 = bsd_building(0.0f, 0.0f, NULL, &bal);
    CM_BakeStaticObstacles();
    T_NE(G_EvaluateBuildPlacement(builder, BSD_4CC('h', 'h', 'o', 'u'), &spot, NULL), PLACE_OK);
    h2->s.renderfx |= RF_HIDDEN;
    G_SetUnitFlag(h2, UNIT_FLAG_SCRIPT_HIDDEN, true);
    CM_BakeStaticObstacles();
    T_EQ(G_EvaluateBuildPlacement(builder, BSD_4CC('h', 'h', 'o', 'u'), &spot, NULL), PLACE_OK);
    G_FreeEdict(h2);

    /* 3. KillUnit / Unsummon death opens the site immediately, including with an authored 4x4 pathtex. */
    edict_t *h3 = bsd_building(0.0f, 0.0f, NULL, &bal);
    pathTex_t *pt = gi.MemAlloc(sizeof(*pt) + 16 * sizeof(color32_t));
    T_NOT_NULL(pt);
    pt->width = pt->height = 4;
    FOR_LOOP(i, 16) pt->map[i] = (color32_t){ 255, 0, 255, 255 };
    h3->pathtex = pt;
    CM_BakeStaticObstacles();
    T_NE(G_EvaluateBuildPlacement(builder, BSD_4CC('h', 'h', 'o', 'u'), &spot, NULL), PLACE_OK);
    unit_die(h3, NULL);
    T_EQ(G_EvaluateBuildPlacement(builder, BSD_4CC('h', 'h', 'o', 'u'), &spot, NULL), PLACE_OK);
    h3->pathtex = NULL;
    gi.MemFree(pt);

    bsd_end(&f);
}
#endif
