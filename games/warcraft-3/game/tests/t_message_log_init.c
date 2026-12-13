#ifdef BZ_TESTS
/* #987. Run the same text native at map start and in the first second of play (1.29.2 probes lh2 and lh3). */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

static void init_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void init_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_message_log_init, map_start_text_is_visible_but_only_timer_text_is_logged) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*unicast)(edict_t *) = gi.unicast;

    reset_entities();
    setup_test_world();
    /* Skip the harness's first call to main. Run the probe under G_StartScripts. */
    T_ASSERT(run_test_jass(
        "globals\n"
        "  boolean ready = false\n"
        "endglobals\n"
        "function Later takes nothing returns nothing\n"
        "  call DisplayTextToPlayer(Player(0),0,0,\"One second later\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  if ready then\n"
        "    call DisplayTextToPlayer(Player(0),0,0,\"Map initialization\")\n"
        "    call TimerStart(CreateTimer(),1.0,false,function Later)\n"
        "  endif\n"
        "  set ready = true\n"
        "endfunction\n"));
    G_SetClientConnected(&g_edicts[0], true);
    gi.Write = init_write;
    gi.unicast = init_unicast;
    level.started = true;
    level.scriptsStarted = false;
    globals.RunFrame();

    gameClient_t *client = &game.clients[0];
    T_STREQ(client->message.lines[0].text, "Map initialization");
    T_STREQ(UI_MessageLogText(client), "");

    FOR_LOOP(frame, 1000 / FRAMETIME + 2) globals.RunFrame();
    T_STREQ(client->message.lines[0].text, "One second later");
    T_STREQ(UI_MessageLogText(client), "One second later");

    gi.Write = write;
    gi.unicast = unicast;
    G_SetClientConnected(&g_edicts[0], false);
    level.started = level.scriptsStarted = false;
    reset_entities();
}
#endif
