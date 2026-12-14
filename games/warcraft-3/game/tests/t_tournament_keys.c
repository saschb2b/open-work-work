#ifdef BZ_TESTS
/* t_tournament_keys.c — the observer's Tournament boards show each player's upkeep and open by key (issue #1262):
 * Stats names every player's upkeep tier from their food used and the map's thresholds, and S, H, P, A, T and C
 * open Stats, Heroes, Production, Army, Trends and Cinema, the open board's key closing it again. A key is the
 * frame's hotkey beside its OnClick, which the client sends as a click (SCR_LayoutKeyEvent, last frame first). */
#include "test.h"
#include "../g_local.h"
#include "../g_tournament.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);

#define TK_MAX_KEYS 64 // frames with a key a board can carry; the board writes at most one per tab
static char tk_text[8192];
static struct { uint8_t key; char command[64]; } tk_keys[TK_MAX_KEYS];
static uint32_t tk_count;

static void tk_capture(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->text) strlcat(tk_text, frame->text, sizeof(tk_text));
    strlcat(tk_text, "|", sizeof(tk_text));
    if (!frame->hotkey || !frame->onclick || tk_count == TK_MAX_KEYS) return;
    tk_keys[tk_count].key = frame->hotkey;
    strlcpy(tk_keys[tk_count++].command, frame->onclick, sizeof(tk_keys[0].command));
}

static void tk_unicast(edict_t *ent) { (void)ent; }

static void tk_refresh(void) {
    tk_text[0] = 0;
    tk_count = 0;
    G_UpdateClientUnitShortcuts();
}

/* Presses a key the way the client does: the last frame carrying it sends its OnClick as a string command. */
static bool tk_press(uint32_t slot, char key) {
    for (uint32_t i = tk_count; i > 0; i--) {
        if (toupper(tk_keys[i - 1].key) != key) continue;
        char line[64], *argv[4];
        uint32_t argc = 0;
        strlcpy(line, tk_keys[i - 1].command, sizeof(line));
        for (char *tok = strtok(line, " "); tok && argc < 4; tok = strtok(NULL, " ")) argv[argc++] = tok;
        G_ClientCommand(&g_edicts[slot], argc, (cstring_t *)argv);
        tk_refresh();
        return true;
    }
    return false;
}

static void tk_setup(void) {
    reset_entities();
    setup_test_world();
    UI_ResetHud();
    FOR_LOOP(i, 4) {
        game.clients[i].connected = true;
        game.clients[i].shortcuts.dirty = false;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = i == 3;
        game.clients[i].ps.client_ui_state = CLIENT_UI_GAME;
    }
    game.clients[0].ps.name = "North";
    game.clients[1].ps.name = "East";
    game.clients[2].ps.name = "South";
    game.clients[3].ps.name = "Ref";
    level.framenum = 60000 / FRAMETIME;
}

static void tk_done(void) {
    FOR_LOOP(i, 4) {
        game.clients[i].ps.name = NULL;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
        game.clients[i].connected = false;
    }
    G_TournamentReset();
    UI_ResetHud();
}

TEST(wc3_tournament_keys, stats_shows_each_players_upkeep_tier) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    __typeof__(game.constants) const old = game.constants;
    tk_setup();
    /* Not the stock 50 and 80: the tier must come from the map's thresholds. */
    game.constants.upkeepUsageCount = 2;
    game.constants.upkeepUsage[0] = 30.0f;
    game.constants.upkeepUsage[1] = 60.0f;
    int32_t const food[3] = { 30, 31, 61 };
    cstring_t const tier[3] = { "None", "Low", "High" };
    FOR_LOOP(i, 3) game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = food[i];
    gi.Write = tk_capture;
    gi.unicast = tk_unicast;
    G_ClientCommand(&g_edicts[3], 2, (cstring_t[]){ "tournament", "stats" });
    tk_refresh();
    T_ASSERT(strstr(tk_text, "Supply|Upkeep|APM|"));
    FOR_LOOP(i, 3) {
        char cell[48];
        snprintf(cell, sizeof(cell), "%d/%d|%s|", food[i], G_GetEffectiveFoodCap(&game.clients[i]), tier[i]);
        T_ASSERT(strstr(tk_text, cell));
        T_EQ(G_GetPlayerUpkeepTier(&game.clients[i]), i);
    }
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 75; /* the next second's board follows the state */
    level.framenum += 1000 / FRAMETIME;
    G_TournamentFrame();
    tk_refresh();
    char cell[48];
    snprintf(cell, sizeof(cell), "75/%d|High|", G_GetEffectiveFoodCap(&game.clients[0]));
    T_ASSERT(strstr(tk_text, cell));
    gi.Write = write;
    gi.unicast = send;
    game.constants = old;
    tk_done();
}

TEST(wc3_tournament_keys, each_board_has_a_key_that_opens_and_closes_it) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    static struct { char key; tournamentPanel_t panel; cstring_t title; } const boards[] = {
        { 'S', TV_STATS, "|cffffcc00S|rtats" },
        { 'H', TV_HEROES, "|cffffcc00H|reroes" },
        { 'P', TV_PRODUCTION, "|cffffcc00P|rroduction" },
        { 'A', TV_ARMY, "|cffffcc00A|rrmy" },
        { 'T', TV_TRENDS, "|cffffcc00T|rrends" },
        { 'C', TV_CINEMA, "|cffffcc00C|rinema" },
    };
    tournamentView_t const *view = &tournament.views[3];
    tk_setup();
    gi.Write = tk_capture;
    gi.unicast = tk_unicast;
    G_ClientCommand(&g_edicts[3], 2, (cstring_t[]){ "tournament", "close" });
    tk_refresh();
    FOR_LOOP(i, sizeof(boards) / sizeof(*boards)) {
        T_ASSERT(tk_press(3, boards[i].key)); /* from the collapsed bar */
        T_EQ(view->panel, boards[i].panel);
        T_ASSERT(boards[i].panel == TV_CINEMA || strstr(tk_text, boards[i].title)); /* the tab shows its key */
        T_ASSERT(tk_press(3, boards[i].key)); /* the open board's key closes it */
        T_EQ(view->panel, TV_CLOSED);
    }
    T_ASSERT(tk_press(3, 'C'));
    FOR_LOOP(i, sizeof(boards) / sizeof(*boards)) {
        T_ASSERT(tk_press(3, boards[i].key)); /* from another board, straight to this one */
        T_EQ(view->panel, boards[i].panel);
    }
    T_ASSERT(tk_press(3, 'C'));
    T_EQ(view->panel, TV_CLOSED);
    T_ASSERT(!(game.clients[3].ps.uiflags & TV_HIDE_HUD));
    gi.Write = write;
    gi.unicast = send;
    tk_done();
}
#endif
