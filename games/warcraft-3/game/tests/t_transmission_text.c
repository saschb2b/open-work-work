#ifdef BZ_TESTS
/* A gameplay transmission's subtitle among the game texts (#2108), measured in 1.29.2 with
 * tools/parity/probes/input-subtitle-fade.j: the line is an ordinary game text, given when the scene starts. */
#include "t_utils.h"
#include "hud/hud_local.h"
#include "jass/jass.h"

static char const ttx_script[] =
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function ttx_first takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call SetCinematicScene('Hpal', PLAYER_COLOR_RED, \"Paladin\", \"first line\", 4.0, 3.0)\n"
    "  endif\n"
    "endfunction\n"
    "function ttx_second takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call SetCinematicScene('Hpal', PLAYER_COLOR_RED, \"Paladin\", \"second line\", 4.0, 3.0)\n"
    "  endif\n"
    "endfunction\n"
    "function ttx_end takes nothing returns nothing\n"
    "  call EndCinematicScene()\n"
    "endfunction\n"
    "function ttx_clear takes nothing returns nothing\n"
    "  call ClearTextMessages()\n"
    "endfunction\n"
    "function ttx_hide takes nothing returns nothing\n"
    "  call ShowInterface(false, 0.0)\n"
    "endfunction\n"
    "function ttx_show takes nothing returns nothing\n"
    "  call ShowInterface(true, 0.0)\n"
    "endfunction\n";

#define TTX_FIRST "\n|cffffcc00Paladin:|r first line"
#define TTX_SECOND "\n|cffffcc00Paladin:|r second line"

static struct {
    __typeof__(gi.Write) old_write;
    __typeof__(gi.unicast) old_unicast;
    char text[8][128];
    uint8_t alpha[8];
    uint32_t count;
} ttx;

static void ttx_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;

    if (type != PF_UIFRAME || !frame || !frame->text || frame->flags.type != FT_TEXT || ttx.count >= 8) return;
    snprintf(ttx.text[ttx.count], sizeof(ttx.text[0]), "%s", frame->text);
    ttx.alpha[ttx.count++] = frame->color.a;
}

static void ttx_unicast(edict_t *ent) { (void)ent; }

static edict_t *ttx_begin(void) {
    setup_test_world();
    level.time = 1000;
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    ent->client->ps.client_ui_state = CLIENT_UI_GAME;
    G_SetClientConnected(ent, true);
    ttx.old_write = gi.Write;
    ttx.old_unicast = gi.unicast;
    gi.Write = ttx_write;
    gi.unicast = ttx_unicast;
    T_ASSERT(run_test_jass(ttx_script));
    UI_ShowText(ent, NULL, "older", 20.0f);
    return ent;
}

static void ttx_end(void) {
    gi.Write = ttx.old_write;
    gi.unicast = ttx.old_unicast;
}

/* The texts the player's message layer shows at `time`, newest first. */
static void ttx_at(edict_t *ent, uint32_t time) {
    level.time = time;
    ent->client->presentation_dirty = true;
    ttx.count = 0;
    G_RunClients();
}

static uint32_t ttx_texts(cstring_t part) {
    uint32_t count = 0;
    FOR_LOOP(i, ttx.count) count += strstr(ttx.text[i], part) ? 1 : 0;
    return count;
}

TEST(wc3_transmission_text, the_line_stands_under_a_blank_one_and_fades_where_it_is) {
    edict_t *ent = ttx_begin();
    jass_callbyname(level.vm, "ttx_first", false);
    ttx_at(ent, 2000);
    T_EQ(ttx.count, 2);
    T_STREQ(ttx.text[0], TTX_FIRST);
    T_STREQ(ttx.text[1], "older");
    T_EQ(ttx.alpha[0], 255);
    /* The scene ends at 5 s; its line takes the game texts' 3 s to fade and then keeps its place. */
    ttx_at(ent, 6500);
    T_EQ(ent->client->ps.cinematic_portrait, 0);
    T_EQ(ttx.count, 2);
    T_STREQ(ttx.text[0], TTX_FIRST);
    T_EQ(ttx.alpha[0], 127);
    ttx_at(ent, 8000);
    T_EQ(ttx.count, 2);
    T_EQ(ttx.alpha[0], 0);
    T_STREQ(ttx.text[1], "older");
    T_EQ(ttx.alpha[1], 255);
    ttx_end();
}

TEST(wc3_transmission_text, later_texts_and_scenes_push_the_line_up) {
    edict_t *ent = ttx_begin();
    jass_callbyname(level.vm, "ttx_first", false);
    UI_ShowText(ent, &MAKE(vec2_t, 0.2f, 0.1f), "later", 20.0f);
    level.time = 2000;
    jass_callbyname(level.vm, "ttx_second", false);
    ttx_at(ent, 2000);
    T_EQ(ttx.count, 4);
    T_STREQ(ttx.text[0], TTX_SECOND);
    T_STREQ(ttx.text[1], "later");
    T_STREQ(ttx.text[2], TTX_FIRST);
    T_STREQ(ttx.text[3], "older");
    T_FEQ(ent->client->message.position.x, 0.0f, 0.001f); /* a text's place moves the box; the line moves it back */
    /* Each line keeps the time of its own scene. */
    ttx_at(ent, 5500);
    T_EQ(ttx.alpha[0], 255);
    T_EQ(ttx.alpha[2], 212);
    ttx_end();
}

TEST(wc3_transmission_text, ending_the_scene_leaves_the_line_and_clearing_the_texts_leaves_the_scene) {
    edict_t *ent = ttx_begin();
    jass_callbyname(level.vm, "ttx_first", false);
    jass_callbyname(level.vm, "ttx_end", false);
    ttx_at(ent, 2000);
    T_EQ(ent->client->ps.cinematic_portrait, 0);
    T_EQ(ttx.count, 2);
    T_STREQ(ttx.text[0], TTX_FIRST);
    T_EQ(ttx.alpha[0], 255);

    jass_callbyname(level.vm, "ttx_second", false);
    jass_callbyname(level.vm, "ttx_clear", false);
    ttx_at(ent, 2500);
    T_EQ(ttx.count, 0);
    T_STREQ(ent->client->ps.texts[PLAYERTEXT_DIALOGUE], "second line");
    T_EQ(ent->client->cinematic_end_time, 6000);
    ttx_end();
}

/* ShowInterface ends the running scene whichever way it goes. A gameplay scene's line is a game text by then and stays
 * over the letterbox; a letterbox scene writes its line there and gives no game text. Typed chat waits for the
 * interface. */
TEST(wc3_transmission_text, switching_the_interface_ends_the_scene_and_hides_only_chat) {
    edict_t *ent = ttx_begin();
    gameClient_t *client = ent->client;
    G_ClientCommand(ent, 2, (cstring_t[]){ "say_all", "Chat" });
    jass_callbyname(level.vm, "ttx_first", false);
    ttx_at(ent, 1100);
    T_EQ(ttx.count, 3);
    jass_callbyname(level.vm, "ttx_hide", false);
    ttx_at(ent, 1200);
    T_EQ(client->ps.cinematic_portrait, 0);
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "");
    T_EQ(client->cinematic_end_time, 0);
    T_EQ(ttx_texts("first line"), 1);
    T_EQ(ttx_texts("older"), 1);
    T_EQ(ttx_texts("Chat"), 0);

    jass_callbyname(level.vm, "ttx_second", false);
    jass_callbyname(level.vm, "ttx_hide", false); /* already hidden: the scene goes on */
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "second line");
    T_STREQ(client->message.lines[0].text, TTX_FIRST);
    jass_callbyname(level.vm, "ttx_show", false);
    ttx_at(ent, 1300);
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "");
    T_EQ(client->cinematic_voice_end_time, 0);
    T_EQ(ttx_texts("second line"), 0);
    T_EQ(ttx_texts("Chat"), 1);
    ttx_end();
}
#endif
