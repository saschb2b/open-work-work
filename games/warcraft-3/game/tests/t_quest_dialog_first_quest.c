#ifdef BZ_TESTS
/* Opening the quest log shows the first discovered required quest, as UI_ShowQuests documents and 1.29.2 does. The
 * scan's `break` only left FOR_EACH_QUEST's inner loop, so the scan ran on and the dialog opened on the last one:
 * Pudge Wars opened on "Credits", the sixth of its six quests, instead of "Mode Selection". */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static void first_quest_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void first_quest_unicast(edict_t *ent) { (void)ent; }

static frameDef_t *first_quest_frame(FRAMETYPE type, frameDef_t *parent, cstring_t name) {
    frameDef_t *frame = UI_Spawn(type, parent);
    if (frame) snprintf(frame->Name, sizeof(frame->Name), "%s", name);
    return frame;
}

TEST(wc3_quest_dialog, opens_on_the_first_required_quest) {
    static cstring_t const titles[] = { "Mode Selection", "Powerups", "Credits" };
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    frameDef_t *backdrop;

    setup_test_world(); UI_ClearTemplates(); memset(&hud, 0, sizeof(hud));
    memset(level.quests, 0, sizeof(level.quests));
    game.clients[0].connected = true; g_edicts[0].client = &game.clients[0];
    FOR_LOOP(i, 3) level.quests[i] = (quest_t){ .inuse = true, .enabled = true, .required = true, .discovered = true,
        .title = (string_t)titles[i], .description = "About it." };
    /* An optional quest before them must not win over a required one either. */
    level.quests[3] = level.quests[0], level.quests[3].required = false, level.quests[3].title = "Side";

    hud.quest.QuestDialog = first_quest_frame(FT_FRAME, NULL, "QuestDialog");
    hud.quest.QuestTitleValue = first_quest_frame(FT_TEXT, hud.quest.QuestDialog, "QuestTitleValue");
    hud.quest.QuestSubtitleValue = first_quest_frame(FT_TEXT, hud.quest.QuestDialog, "QuestSubtitleValue");
    hud.quest.QuestMainTitle = first_quest_frame(FT_TEXT, hud.quest.QuestDialog, "QuestMainTitle");
    hud.quest.QuestMainContainer = first_quest_frame(FT_FRAME, hud.quest.QuestDialog, "QuestMainContainer");
    hud.quest.QuestOptionalTitle = first_quest_frame(FT_TEXT, hud.quest.QuestDialog, "QuestOptionalTitle");
    hud.quest.QuestOptionalContainer = first_quest_frame(FT_FRAME, hud.quest.QuestDialog, "QuestOptionalContainer");
    backdrop = first_quest_frame(FT_FRAME, hud.quest.QuestDialog, "QuestDisplayBackdrop");
    hud.quest.QuestDetailsTitle = first_quest_frame(FT_TEXT, backdrop, "QuestDetailsTitle");
    hud.quest.QuestItemListContainer = first_quest_frame(FT_FRAME, backdrop, "QuestItemListContainer");
    hud.quest.QuestDisplay = first_quest_frame(FT_TEXT, backdrop, "QuestDisplay");
    hud.quest.QuestAcceptButton = first_quest_frame(FT_GLUEBUTTON, hud.quest.QuestDialog, "QuestAcceptButton");
    hud.quest.QuestAcceptButtonText = first_quest_frame(FT_TEXT, hud.quest.QuestAcceptButton, "QuestAcceptButtonText");
    hud.quest_row = first_quest_frame(FT_FRAME, NULL, "QuestListItem");
    first_quest_frame(FT_GLUEBUTTON, hud.quest_row, "QuestListItemButton");
    first_quest_frame(FT_TEXT, hud.quest_row, "QuestListItemTitle");
    hud.quest_item = first_quest_frame(FT_FRAME, NULL, "QuestItemListItem");
    first_quest_frame(FT_TEXT, hud.quest_item, "QuestItemListItemTitle");
    gi.Write = first_quest_write; gi.unicast = first_quest_unicast;

    /* The selected quest's title labels its description box (#877). */
    UI_ShowQuests(&g_edicts[0]);
    T_STREQ(hud.quest.QuestDetailsTitle->Text, "Mode Selection");

    /* Not yet discovered, the first required quest still opens, as "Undiscovered Quest" (1.29.2, probe qm4). */
    FOR_LOOP(i, 3) level.quests[i].discovered = false;
    UI_ShowQuests(&g_edicts[0]);
    T_STREQ(hud.quest.QuestDetailsTitle->Text, UI_GetString("UNDISCOVERED_QUEST"));

    /* With no required quest listed, the first optional one opens. */
    FOR_LOOP(i, 3) level.quests[i].enabled = false;
    level.quests[4] = level.quests[3], level.quests[4].title = "Later side";
    UI_ShowQuests(&g_edicts[0]);
    T_STREQ(hud.quest.QuestDetailsTitle->Text, "Side");

    gi.Write = old_write; gi.unicast = old_unicast;
    g_edicts[0].client = NULL; game.clients[0].connected = false;
    memset(level.quests, 0, sizeof(level.quests)); memset(&hud, 0, sizeof(hud));
    UI_ClearTemplates();
}
#endif
