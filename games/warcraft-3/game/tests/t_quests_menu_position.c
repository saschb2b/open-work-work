#ifdef BZ_TESTS
/*
 * t_quests_menu_position.c — Quests (F9) and the Game Menu (F10) sit where 1.29.2 puts them (#876). Measured
 * 2026-12-13 at 800x600 (probes ml3, qm1: each box's visible edges against a shot without it): Quests spans y 30 or
 * 31 to 443 or 444, its centre 62.5 px above the screen's; the Game Menu's main, Options and Save Game panels are all
 * centred at y 239.5 to 241, 60 px above. Ours centred both
 * (docs/games/warcraft-3/quest-and-message-log-ui.md#modal-behavior).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static void qmp_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void qmp_unicast(edict_t *ent) { (void)ent; }

/* The frame's only anchor is its centre on the screen's, `lift` UI units up. */
static void qmp_assert_lifted(frameDef_t const *frame, float lift) {
    frameDef_t ref = { 0 };
    UI_SetPoint(&ref, FRAMEPOINT_CENTER, NULL, FRAMEPOINT_CENTER, 0.0f, lift);
    T_ASSERT(frame->Points.x[FPP_MID].used && frame->Points.y[FPP_MID].used);
    T_EQ(frame->Points.x[FPP_MID].offset, 0);
    T_EQ(frame->Points.y[FPP_MID].offset, ref.Points.y[FPP_MID].offset);
    T_EQ(frame->Points.y[FPP_MID].relativeTo, ref.Points.y[FPP_MID].relativeTo);
    T_ASSERT(!frame->Points.y[FPP_MIN].used && !frame->Points.y[FPP_MAX].used);
}

TEST(wc3_quests_menu_position, quests_sit_0_063_above_the_screen_centre) {
    setup_test_world();
    UI_ClearTemplates();
    memset(&hud.quest, 0, sizeof(hud.quest));
    UI_LoadHudQuests();
    T_NOT_NULL(hud.quest.QuestDialog);
    if (!hud.quest.QuestDialog) return;
    qmp_assert_lifted(hud.quest.QuestDialog, 0.063f);
    UI_ClearTemplates();
    memset(&hud.quest, 0, sizeof(hud.quest));
}

/* F10's main panel, then its Options and Save Game panels: each keeps the one lift as it resizes. */
TEST(wc3_quests_menu_position, the_game_menu_sits_0_06_above_the_screen_centre) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    edict_t *player = &g_edicts[0];

    setup_test_world();
    UI_ResetHud();
    UI_ClearTemplates();
    player->client = &game.clients[0];
    player->client->connected = true;
    player->client->ps.number = 0;
    gi.Write = qmp_write; gi.unicast = qmp_unicast;
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    hud.menu.MainPanel = UI_Spawn(FT_FRAME, hud.menu.EscMenuBackdrop);
    hud.menu.ReturnButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.MainPanel);
    G_ClientCommand(player, 1, (cstring_t[]){ "menu" });
    qmp_assert_lifted(hud.menu.EscMenuMainPanel, 0.06f);
    /* The backdrop is the panel's child: centred on it, it follows the lift once, not twice. */
    qmp_assert_lifted(hud.menu.EscMenuBackdrop, 0.0f);
    gi.Write = old_write; gi.unicast = old_unicast;
    UI_ClearTemplates();
    UI_ResetHud();
}
#endif
