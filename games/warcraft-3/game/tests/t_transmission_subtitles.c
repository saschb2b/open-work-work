#ifdef BZ_TESTS
#include "t_utils.h"
#include "hud/hud_local.h"
#include "jass/jass.h"

static uint32_t tst_lines; /* subtitles among the game texts: each shown one stays there when the next scene starts */
static bool tst_map_text, tst_portrait;

static void tst_write(pfWriteType_t type, void const *value) {
    if (type != PF_UIFRAME || !value) return;
    uiFrame_t const *frame = value;
    if (frame->flags.type == FT_PORTRAIT) tst_portrait = true;
    if (frame->flags.type != FT_TEXT || !frame->text) return;
    if (strstr(frame->text, "Paladin:|r Listen")) tst_lines++;
    if (!strcmp(frame->text, "Choose now")) tst_map_text = true;
}

static void tst_unicast(edict_t *ent) { (void)ent; }

static void tst_expect(edict_t *ent, uint32_t lines, uint32_t logged) {
    tst_lines = 0, tst_map_text = tst_portrait = false;
    UI_WriteDialoguePresentation(ent);
    T_EQ(tst_lines, lines);
    T_ASSERT(tst_map_text);
    T_ASSERT(tst_portrait);
    T_STREQ(ent->client->ps.texts[PLAYERTEXT_DIALOGUE], "Listen");
    T_EQ(ent->client->message_log.count, logged);
}

TEST(wc3_transmission_subtitles, map_force_overrides_only_the_viewers_hidden_gameplay_line) {
    setup_test_world();
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    G_SetClientConnected(ent, true);
    ent->client->ps.client_ui_state = CLIENT_UI_GAME;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    gi.Write = tst_write;
    gi.unicast = tst_unicast;
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_subtitles", "0" });
    UI_ShowText(ent, NULL, "Choose now", 10);
    T_ASSERT(run_test_jass(
        "function tst_speak takes nothing returns nothing\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    call SetCinematicScene('Hpal', PLAYER_COLOR_RED, \"Paladin\", \"Listen\", 6, 4)\n"
        "  endif\n"
        "endfunction\n"
        "function tst_force takes nothing returns nothing\n"
        "  call ForceCinematicSubtitles(true)\n"
        "endfunction\n"
        "function tst_release takes nothing returns nothing\n"
        "  call ForceCinematicSubtitles(false)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call tst_speak()\n"
        "endfunction\n"));
    tst_expect(ent, 0, 2);
    jass_callbyname(level.vm, "tst_force", false);
    /* A force change during a 17-second scene did not reveal the line in 1.29.2. */
    tst_expect(ent, 0, 2);
    jass_callbyname(level.vm, "tst_speak", false);
    tst_expect(ent, 1, 3);
    jass_callbyname(level.vm, "tst_release", false);
    jass_callbyname(level.vm, "tst_speak", false);
    tst_expect(ent, 1, 4); /* hidden again; the forced one is still a game text */
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_subtitles", "1" });
    jass_callbyname(level.vm, "tst_speak", false);
    tst_expect(ent, 2, 5);
    gi.Write = old_write;
    gi.unicast = old_unicast;
}
#endif
