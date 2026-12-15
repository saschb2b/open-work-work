#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/command_card_refresh.h"

static unsigned sh_buttons, sh_messages;

static void sh_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && frame && frame->flags.type == FT_COMMANDBUTTON) sh_buttons++;
}

static void sh_unicast(edict_t *ent) {
    (void)ent;
    sh_messages++;
}

/* A selected Hero must lose and regain the card without another selection event (#2401). */
TEST(wc3_selection_hud, script_pause_clears_and_restores_the_card) {
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) send = gi.unicast;
    setup_test_world();
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    bool connected = client->connected;
    edict_t *hero = alloc_test_unit(FS_SLKKey("Hamg"), 0, 0);
    hero->data.UnitBalance = &(UnitBalance_t){ .speed = 320, .intelligence = 19 };
    T_ASSERT(G_TestPushAbilityConfig("[CmdStop]\nArt=BTNStop.blp\nButtonpos=1,0\n"));
    hero->s.player = client->ps.number;
    client->connected = true;
    gi.Write = sh_write;
    gi.unicast = sh_unicast;
    G_SelectEntity(client, hero);
    sh_buttons = 0;
    Get_Commands_f(player);
    unsigned const normal = sh_buttons;
    T_ASSERT(normal > 0);
    sh_buttons = sh_messages = 0;
    G_PauseUnit(hero, true);
    G_UpdateClientCommandCards();
    T_ASSERT(sh_messages > 0);
    T_EQ(sh_buttons, 0);
    T_EQ(G_GetMainSelectedUnit(client), hero);
    G_DeselectEntity(client, hero);
    G_SelectEntity(client, hero);
    Get_Commands_f(player);
    T_EQ(sh_buttons, 0);
    sh_buttons = 0;
    G_PauseUnit(hero, false);
    G_UpdateClientCommandCards();
    T_EQ(sh_buttons, normal);
    G_DeselectEntity(client, hero);
    Get_Commands_f(player);
    gi.Write = write;
    gi.unicast = send;
    client->connected = connected;
    G_TestPopAbilityConfig();
    reset_entities();
}

/* The shared header must clear the localized classification on the next living selection (#2363). */
TEST(wc3_selection_hud, abomination_then_footman) {
    SimpleInfoPanel_t simple = hud.simple;
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) send = gi.unicast;
    setup_test_world();
    gi.Write = sh_write;
    gi.unicast = sh_unicast;
    FOR_LOOP(i, sizeof(simple) / sizeof(*frames)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    hud.simple.SimpleClassValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelUnitDetail);
    T_ASSERT(G_TestPushAbilityConfig("[Categories]\nUndeadClass=Untot\n"));
    edict_t *abo = alloc_test_unit(FS_SLKKey("uabo"), 0, 0);
    edict_t *foot = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);
    abo->data.UnitBalance = &(UnitBalance_t){ .type = "undead" };
    UI_WriteSingleInfo(abo, NULL);
    T_ASSERT(!hud.simple.SimpleClassValue->hidden);
    T_STREQ(hud.simple.SimpleClassValue->Text, "Untot");
    UI_WriteSingleInfo(foot, NULL);
    T_ASSERT(hud.simple.SimpleClassValue->hidden);
    T_STREQ(hud.simple.SimpleClassValue->Text, "");
    G_TestPopAbilityConfig();
    hud.simple = simple;
    gi.Write = write;
    gi.unicast = send;
    reset_entities();
}
#endif
