#ifdef BZ_TESTS
/* #2947: what the info panel tells about another player's unit, measured in 1.29.2 with
 * tools/parity/probes/input-ally-panel.j. A building of an ally who shares vision shows the ally's gold, lumber, food and
 * upkeep under the ally's name, where ours had the food the building makes; and only a Hero the player commands shows the
 * experience bar, where ours filled it for an ally's and an enemy's too. */
#include "t_utils.h"
#include "../hud/hud_local.h"

#define APN_ALLY 1 // player slot of the selected unit's owner; player 0 looks at it
#define APN_SHARES ((1u << ALLIANCE_PASSIVE) | (1u << ALLIANCE_SHARED_VISION))

static UnitBalance_t const apn_balance = { .foodMade = 4711, .level = 1 };
static struct {
    SimpleInfoPanel_t simple;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    char text[64][64];
    uint32_t texts, bars;
} apn;

static void apn_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_SIMPLESTATUSBAR) apn.bars++;
    if (frame->text && apn.texts < 64) strlcpy(apn.text[apn.texts++], frame->text, sizeof(apn.text[0]));
}
static void apn_unicast(edict_t *ent) { (void)ent; }

/* What the owner grants player 0, who answers a passive alliance alone. */
static void apn_grant(uint32_t alliance) {
    level.alliances[APN_ALLY][0] = alliance;
    level.alliances[0][APN_ALLY] = alliance & (1u << ALLIANCE_PASSIVE);
}

static bool apn_shows(cstring_t text) {
    FOR_LOOP(i, apn.texts) if (!strcmp(apn.text[i], text)) return true;
    return false;
}

/* A frame for every name of the panel's layout, the ally's block with its lines and the Hero's bar among them. */
static edict_t *apn_begin(uint32_t class_id, uint32_t player) {
    frameDef_t **frames = (frameDef_t **)&hud.simple, *root;
    edict_t *unit;

    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, game.clients[i].connected = !i;
    apn.simple = hud.simple, apn.write = gi.Write, apn.unicast = gi.unicast;
    FOR_LOOP(i, sizeof(hud.simple) / sizeof(*frames)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    root = hud.simple.SimpleInfoPanelIconAlly;
    hud.simple.InfoPanelIconAllyTitle = UI_Spawn(FT_TEXT, root);
    hud.simple.InfoPanelIconAllyGoldValue = UI_Spawn(FT_TEXT, root);
    hud.simple.InfoPanelIconAllyWoodValue = UI_Spawn(FT_TEXT, root);
    hud.simple.InfoPanelIconAllyFoodValue = UI_Spawn(FT_TEXT, root);
    hud.simple.InfoPanelIconAllyUpkeep = UI_Spawn(FT_TEXT, root);
    hud.simple.InfoPanelIconValue_4 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconFood);
    hud.simple.SimpleHeroLevelBar = UI_Spawn(FT_SIMPLESTATUSBAR, hud.simple.SimpleInfoPanelUnitDetail);
    g_edicts[0].client = &game.clients[0];
    strlcpy(game.clients[APN_ALLY].jass.name, "Uther", sizeof(game.clients[0].jass.name));
    game.clients[APN_ALLY].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1234;
    game.clients[APN_ALLY].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 567;
    game.clients[APN_ALLY].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 6;
    game.clients[APN_ALLY].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 18;
    unit = make_combat_unit(class_id, 100, 0, 0);
    unit->s.player = player, unit->s.model = 1;
    unit->svflags |= SVF_MONSTER;
    if (!G_UnitIsHero(unit)) unit->data.UnitBalance = &apn_balance;
    return unit;
}

static void apn_end(void) {
    reset_entities();
    apn_grant(0);
    memset(game.clients[APN_ALLY].ps.stats, 0, sizeof(game.clients[0].ps.stats));
    game.clients[APN_ALLY].jass.name[0] = '\0';
    g_edicts[0].client = NULL;
    hud.simple = apn.simple;
    setup_test_world();
}

/* What a server frame sends player 0: the panel only when something in it changed. */
static void apn_frame(void) {
    apn.texts = apn.bars = 0;
    gi.Write = apn_write, gi.unicast = apn_unicast;
    G_RefreshInfoPanel(&g_edicts[0]);
    gi.Write = apn.write, gi.unicast = apn.unicast;
}

static void apn_select(edict_t *unit) {
    G_SelectEntity(&game.clients[0], unit);
    game.clients[0].infopanel.entity = 0;
    apn_frame();
}

TEST(wc3_ally_panel, an_allys_building_shows_the_allys_resources) {
    edict_t *hall = apn_begin(FS_SLKKey("htow"), APN_ALLY);
    apn_grant(APN_SHARES);
    hall->s.flags |= EF_BUILDING;
    apn_select(hall);
    T_ASSERT(apn_shows("Uther") && apn_shows("1234") && apn_shows("567") && apn_shows("6/18"));
    T_ASSERT(!apn_shows("4711"));
    apn_frame();
    T_EQ(apn.texts, 0);
    game.clients[APN_ALLY].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 517; /* the ally spends */
    apn_frame();
    T_ASSERT(apn_shows("1234") && apn_shows("517"));
    apn_grant(1u << ALLIANCE_PASSIVE); /* and shares its sight no longer */
    apn_frame();
    T_ASSERT(!apn_shows("Uther") && !apn_shows("1234") && apn_shows("4711"));
    apn_end();
}

/* Not for a unit of the ally, an enemy's building that sees for the player, the player's own or a neutral one. */
TEST(wc3_ally_panel, nobody_elses_panel_shows_resources) {
    static struct { uint32_t player, alliance; bool building; } const cases[] = {
        { APN_ALLY, APN_SHARES, false },
        { APN_ALLY, 1u << ALLIANCE_SHARED_VISION, true },
        { APN_ALLY, 0, true },
        { 0, 0, true },
        { PLAYER_NEUTRAL_PASSIVE, 0, true },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        edict_t *unit = apn_begin(FS_SLKKey("htow"), cases[i].player);
        apn_grant(cases[i].alliance);
        if (cases[i].building) unit->s.flags |= EF_BUILDING;
        else unit->s.flags &= ~EF_BUILDING;
        apn_select(unit);
        T_ASSERT(apn.texts > 0 && !apn_shows("Uther") && !apn_shows("567"));
        T_EQ(apn_shows("4711"), cases[i].building);
        apn_end();
    }
}

TEST(wc3_ally_panel, only_a_commanded_hero_shows_its_experience) {
    static struct { uint32_t player, alliance; bool bar; } const cases[] = {
        { 0, 0, true },
        { APN_ALLY, APN_SHARES | (1u << ALLIANCE_SHARED_CONTROL), true },
        { APN_ALLY, APN_SHARES, false },
        { APN_ALLY, 0, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        edict_t *hero = apn_begin(FS_SLKKey("Hpal"), cases[i].player);
        apn_grant(cases[i].alliance);
        apn_select(hero);
        T_ASSERT(apn.texts > 0);
        T_EQ(apn.bars, cases[i].bar ? 1 : 0);
        apn_end();
    }
}
#endif
