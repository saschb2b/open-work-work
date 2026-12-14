#ifdef BZ_TESTS
/* #537. Observe the choice window and the console sent to its viewer without advancing the paused game. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

static uiFrame_t first;
static color32_t vote, solo;
static char labels[4][64];
static uint32_t count;

/* The four upper buttons are the first simple buttons of the console. */
static void CaptureDialogChoices(pfWriteType_t type, void const *data) {
    uiFrame_t const *f = data;
    if (type == PF_UIFRAME && f->flags.type == FT_SIMPLEBUTTON && count < 4) {
        snprintf(labels[count++], sizeof(labels[0]), "%s", f->text ? f->text : "");
    }
    if (type != PF_UIWINDOWFRAME) return;
    if (f->flags.type == FT_GLUETEXTBUTTON && !first.number) first = *f;
    if (f->flags.type != FT_TEXT || !first.number) return;
    if (f->parent == first.number) vote = f->color;
    else solo = f->color;
}

static void DiscardDialogChoices(edict_t *ent) { (void)ent; }

TEST(wc3_dialog_choices, empty_title_initial_highlight_and_upper_bar) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    mapInfo_t *map;
    jassDialog_t *dialog;
    jassDialogButton_t *button;

    setup_test_world();
    map = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, MAX_PLAYERS) {
        map->players[i].used = i == 0;
        map->players[i].playerType = i ? kPlayerTypeComputer : kPlayerTypeHuman;
    }
    G_SetClientConnected(g_edicts, true);
    UI_ResetHud();
    UI_LoadHudConsole();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n call CreateQuest()\nendfunction\n"));
    dialog = G_JassDialogCreate();
    button = G_JassDialogAddButton(dialog, "Vote", NULL);
    T_NOT_NULL(button);
    T_NOT_NULL(G_JassDialogAddButton(dialog, "Solo", NULL));
    gi.Write = CaptureDialogChoices, gi.unicast = DiscardDialogChoices;
    G_RefreshResourceBar(g_edicts);
    first = (uiFrame_t){ 0 };
    memset(labels, 0, sizeof(labels));
    vote = solo = (color32_t){ 0 };
    count = 0;
    G_JassDialogDisplay(&game.clients[0].ps, dialog, true);
    T_ASSERT(first.number);
    T_EQ(first.points.y[FPP_MIN].relativeTo, first.parent);
    T_EQ(first.points.y[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(first.points.y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE, -0.025f, 0.0001f); /* t_dialog_heights.c */
    /* The fixture gives the highlight more blue and the normal label more red. */
    T_ASSERT(vote.b > vote.r);
    T_ASSERT(solo.r > solo.b);
    T_EQ(count, 4);
    T_STREQ(labels[0], UI_GetString("QUESTS"));
    T_STREQ(labels[1], UI_GetString("MENU"));
    T_STREQ(labels[2], UI_GetString("ALLIES"));
    T_STREQ(labels[3], UI_GetString("LOG"));
    T_STREQ(hud.upper.UpperButtonBarMenuButton->OnClick, "");
    count = 0;
    G_JassDialogClick(g_edicts, dialog->id, button->id);
    T_EQ(count, 4);
    T_STREQ(labels[0], UI_GetString("KEY_QUESTS"));
    T_STREQ(labels[1], UI_GetString("KEY_MENU"));
    T_STREQ(labels[2], UI_GetString("ALLIES"));
    T_STREQ(labels[3], UI_GetString("KEY_LOG"));
    T_STREQ(hud.upper.UpperButtonBarChatButton->OnClick, "log");
    gi.Write = write, gi.unicast = send;
    G_JassDialogDestroy(dialog);
    G_SetClientConnected(g_edicts, false);
    UI_ResetHud();
}
#endif
