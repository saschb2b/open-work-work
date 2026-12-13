#ifdef BZ_TESTS
/* What the Quests dialog (F9) reads, as 1.29.2 fills it (probes qm1, qm3, qm4, qm6 at 800x600, #877): the map's
 * loading-screen title over its subtitle when both are set, "Quests" alone otherwise; the selected quest's title over
 * its description, "Undiscovered Quest" over "Quest Not Yet Discovered" for one not yet discovered; a green square for
 * a discovered quest's icon that names no file or none, the "?" only for an undiscovered quest. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static void qdt_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void qdt_unicast(edict_t *ent) { (void)ent; }

static frameDef_t *qdt_frame(FRAMETYPE type, frameDef_t *parent, cstring_t name) {
    frameDef_t *frame = UI_Spawn(type, parent);
    if (frame) snprintf(frame->Name, sizeof(frame->Name), "%s", name);
    return frame;
}

/* The dialog's frames by QuestDialog.fdf's names, without its art: enough for UI_ShowQuest to fill. */
static void qdt_spawn_dialog(void) {
    frameDef_t *backdrop;
    hud.quest.QuestDialog = qdt_frame(FT_FRAME, NULL, "QuestDialog");
    hud.quest.QuestTitleValue = qdt_frame(FT_TEXT, hud.quest.QuestDialog, "QuestTitleValue");
    hud.quest.QuestSubtitleValue = qdt_frame(FT_TEXT, hud.quest.QuestDialog, "QuestSubtitleValue");
    hud.quest.QuestMainContainer = qdt_frame(FT_FRAME, hud.quest.QuestDialog, "QuestMainContainer");
    hud.quest.QuestOptionalContainer = qdt_frame(FT_FRAME, hud.quest.QuestDialog, "QuestOptionalContainer");
    backdrop = qdt_frame(FT_FRAME, hud.quest.QuestDialog, "QuestDisplayBackdrop");
    hud.quest.QuestDetailsTitle = qdt_frame(FT_TEXT, backdrop, "QuestDetailsTitle");
    hud.quest.QuestItemListContainer = qdt_frame(FT_FRAME, backdrop, "QuestItemListContainer");
    hud.quest.QuestDisplay = qdt_frame(FT_TEXT, backdrop, "QuestDisplay");
    hud.quest.QuestAcceptButton = qdt_frame(FT_GLUEBUTTON, hud.quest.QuestDialog, "QuestAcceptButton");
    hud.quest_row = qdt_frame(FT_FRAME, NULL, "QuestListItem");
    qdt_frame(FT_BACKDROP, hud.quest_row, "QuestListItemIconContainer");
    qdt_frame(FT_GLUEBUTTON, hud.quest_row, "QuestListItemButton");
    qdt_frame(FT_TEXT, hud.quest_row, "QuestListItemTitle");
    hud.quest_item = qdt_frame(FT_FRAME, NULL, "QuestItemListItem");
    qdt_frame(FT_TEXT, hud.quest_item, "QuestItemListItemTitle");
}

static frameDef_t *qdt_icon(uint32_t row) { return UI_FindChildFrame(hud.required_rows[row], "QuestListItemIconContainer"); }
static bool qdt_tint(uint32_t row, uint8_t r, uint8_t g, uint8_t b) {
    color32_t const c = qdt_icon(row)->Color;
    return c.r == r && c.g == g && c.b == b && c.a == 255;
}

TEST(wc3_quest_dialog_text, the_dialog_reads_as_retail_fills_it) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    mapInfo_t const *old_info = level.mapinfo;
    mapInfo_t info = { 0 };

    setup_test_world(); UI_ClearTemplates(); memset(&hud, 0, sizeof(hud));
    memset(level.quests, 0, sizeof(level.quests));
    game.clients[0].connected = true; g_edicts[0].client = &game.clients[0];
    level.mapinfo = &info;
    /* The first required quest is not yet discovered; retail opens on it all the same. */
    level.quests[0] = (quest_t){ .inuse = true, .enabled = true, .required = true, .title = "Hidden",
        .description = "Secret." };
    level.quests[1] = (quest_t){ .inuse = true, .enabled = true, .required = true, .discovered = true,
        .title = "Probe quest", .description = "About it." };
    level.quests[2] = level.quests[1], level.quests[2].iconPath = "ReplaceableTextures\\CommandButtons\\BTNNoSuch.blp";
    level.quests[3] = level.quests[1], level.quests[3].iconPath = "TestUI\\Textures\\solid_white.blp";
    qdt_spawn_dialog();
    gi.Write = qdt_write; gi.unicast = qdt_unicast;

    UI_ShowQuests(&g_edicts[0]);
    T_STREQ(hud.quest.QuestTitleValue->Text, " ");
    T_STREQ(hud.quest.QuestSubtitleValue->Text, UI_GetString("QUESTS"));
    T_STREQ(hud.quest.QuestDetailsTitle->Text, UI_GetString("UNDISCOVERED_QUEST"));
    T_STREQ(hud.quest.QuestDisplay->Text, UI_GetString("QUESTNOTDISCOVERED"));
    /* Icons: the undiscovered "?" untinted; green for no path and for a path naming no file; a real file as is. */
    T_ASSERT(qdt_icon(0)->Backdrop.Background != UI_LoadTexture("Textures\\white.blp", false));
    T_ASSERT(qdt_tint(0, 255, 255, 255));
    FOR_LOOP(row, 2) {
        T_EQ(qdt_icon(1 + row)->Backdrop.Background, UI_LoadTexture("Textures\\white.blp", false));
        T_ASSERT(qdt_tint(1 + row, 0, 255, 0));
    }
    T_EQ(qdt_icon(3)->Backdrop.Background, UI_LoadTexture("TestUI\\Textures\\solid_white.blp", false));
    T_ASSERT(qdt_tint(3, 255, 255, 255));

    /* A discovered quest's title labels its description; one loading-screen text alone still heads it "Quests". */
    info.loadingScreenTitle = "Chapter Probe";
    UI_ShowQuest(&g_edicts[0], &level.quests[1]);
    T_STREQ(hud.quest.QuestDetailsTitle->Text, "Probe quest");
    T_STREQ(hud.quest.QuestDisplay->Text, "About it.");
    T_STREQ(hud.quest.QuestTitleValue->Text, " ");
    T_STREQ(hud.quest.QuestSubtitleValue->Text, UI_GetString("QUESTS"));
    info.loadingScreenTitle = NULL, info.loadingScreenSubtitle = "Sub Probe";
    UI_ShowQuest(&g_edicts[0], &level.quests[1]);
    T_STREQ(hud.quest.QuestTitleValue->Text, " ");
    T_STREQ(hud.quest.QuestSubtitleValue->Text, UI_GetString("QUESTS"));
    /* Both set: the title over the subtitle. */
    info.loadingScreenTitle = "Chapter Probe";
    UI_ShowQuest(&g_edicts[0], &level.quests[1]);
    T_STREQ(hud.quest.QuestTitleValue->Text, "Chapter Probe");
    T_STREQ(hud.quest.QuestSubtitleValue->Text, "Sub Probe");

    gi.Write = old_write; gi.unicast = old_unicast;
    level.mapinfo = old_info;
    g_edicts[0].client = NULL; game.clients[0].connected = false;
    memset(level.quests, 0, sizeof(level.quests)); memset(&hud, 0, sizeof(hud));
    UI_ClearTemplates();
}
#endif
