#ifdef BZ_TESTS
/*
 * t_target_hint.c - "Select Target" (GlobalStrings SELECTTARGET) in the command error line while a command waits for
 * its target. 1.29.2 kept it as long as the mode lasted; here the line stayed empty
 * (docs/games/warcraft-3/select-target-hint.md, tools/parity/probes/input-target-hint.j).
 */
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"
#include "skills/s_skills.h"

#define THINT "SELECTTARGET" // the fixture has no GlobalStrings, so UI_GetString answers the key

static struct { char line[128]; int writes; bool ours; } thint; /* the player's error line as last sent */

static void thint_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_BYTE && data && *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR)
        thint.ours = true, thint.line[0] = '\0', thint.writes++;
    if (type == PF_UIFRAME && data && thint.ours && frame->text)
        snprintf(thint.line, sizeof(thint.line), "%s", frame->text);
}

static void thint_unicast(edict_t *ent) { (void)ent, thint.ours = false; }

/* What a server frame leaves on the line. */
static cstring_t thint_frame(void) {
    level.time += 50;
    G_UpdateCommandError(&g_edicts[0]);
    return thint.line;
}

static void thint_command(cstring_t button) { G_ClientCommand(&g_edicts[0], 2, (cstring_t[]){ "button", button }); }

typedef struct { void (*write)(pfWriteType_t, void const *); void (*unicast)(edict_t *); edict_t *player, *unit; } thintWorld_t;

/* Player 0, connected, with one Footman selected. */
static thintWorld_t thint_begin(void) {
    thintWorld_t w = { gi.Write, gi.unicast, &g_edicts[0], NULL };
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    w.player->client->ps.number = 0;
    G_SetClientConnected(w.player, true);
    w.unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    w.unit->svflags |= SVF_MONSTER, w.unit->health.value = w.unit->health.max_value = 420;
    w.unit->unit_state->attack1.type = ATK_NORMAL;
    G_SelectEntity(w.player->client, w.unit);
    memset(&thint, 0, sizeof(thint));
    gi.Write = thint_write, gi.unicast = thint_unicast;
    return w;
}

static void thint_end(thintWorld_t *w) {
    G_CancelTargetMode(w->player);
    memset(&w->player->client->menu, 0, sizeof(w->player->client->menu));
    w->player->client->cursor_signal = false;
    gi.Write = w->write, gi.unicast = w->unicast;
    G_SetClientConnected(w->player, false);
    G_CommandErrorReset();
}

/* 1.29.2: there 0.15 s after the key and 12 s later, gone with Escape. One message starts it and one ends it. */
TEST(wc3_target_hint, shows_while_attack_waits_and_goes_with_it) {
    thintWorld_t w = thint_begin();
    T_STREQ(thint_frame(), "");
    T_EQ(thint.writes, 0);
    thint_command("CmdAttack");
    T_STREQ(thint_frame(), THINT);
    level.time += 30000;
    T_STREQ(thint_frame(), THINT);
    T_EQ(thint.writes, 1);
    T_ASSERT(G_CancelTargetMode(w.player));
    T_STREQ(thint_frame(), "");
    thint_frame();
    T_EQ(thint.writes, 2);
    thint_end(&w);
}

/* A refused click replaces it with the error, which fades after its 10 s; the hint did not come back. */
TEST(wc3_target_hint, an_error_replaces_it_for_good) {
    thintWorld_t w = thint_begin();
    thint_command("CmdAttack");
    thint_frame();
    G_ShowCommandErrorText(w.player, "Must target a building.");
    T_STREQ(thint_frame(), "Must target a building.");
    level.time += 10000;
    T_STREQ(thint_frame(), "");
    T_STREQ(thint_frame(), "");
    /* Escape takes a younger error off the line at once. */
    G_ShowCommandErrorText(w.player, "Must target a building.");
    thint_frame();
    G_CancelTargetMode(w.player);
    T_STREQ(thint_frame(), "");
    thint_end(&w);
}

/* An error that comes with the end of the mode, as the order's refusal does, is new and stays its time. */
TEST(wc3_target_hint, an_error_that_ends_the_mode_stays) {
    thintWorld_t w = thint_begin();
    thint_command("CmdAttack");
    thint_frame();
    G_CancelTargetMode(w.player);
    G_ShowCommandErrorText(w.player, "Not enough mana.");
    T_STREQ(thint_frame(), "Not enough mana.");
    level.time += 5000;
    T_STREQ(thint_frame(), "Not enough mana.");
    level.time += 5000;
    T_STREQ(thint_frame(), "");
    thint_end(&w);
}

/* The signal pointer covers the waiting command and its hint; both came back after it. */
TEST(wc3_target_hint, the_signal_pointer_hides_it) {
    thintWorld_t w = thint_begin();
    thint_command("CmdAttack");
    thint_frame();
    w.player->client->cursor_signal = true;
    T_STREQ(thint_frame(), "");
    w.player->client->cursor_signal = false;
    T_STREQ(thint_frame(), THINT);
    thint_end(&w);
}

/* Escape is the waiting command's own Cancel button. 1.29.2's first Escape ended the signal and left Attack waiting;
 * here it ended the Attack below and left the signal. */
TEST(wc3_target_hint, escape_ends_the_signal_before_the_command) {
    thintWorld_t w = thint_begin();
    thint_command("CmdAttack");
    w.player->client->cursor_signal = true; /* set here: the fixture has no signal art, so `signal` drops it again */
    thint_command("CmdCancel");
    T_ASSERT(!w.player->client->cursor_signal);
    T_NOT_NULL(w.player->client->menu.on_entity_selected);
    T_STREQ(thint_frame(), THINT);
    thint_command("CmdCancel");
    T_NULL(w.player->client->menu.on_entity_selected);
    T_STREQ(thint_frame(), "");
    thint_end(&w);
}

/* Another command out of the waiting one starts over: its hint takes an old error's place. */
TEST(wc3_target_hint, the_next_command_shows_it_again) {
    thintWorld_t w = thint_begin();
    thint_command("CmdAttack");
    thint_frame();
    G_ShowCommandErrorText(w.player, "Must target a building.");
    thint_frame();
    thint_command("CmdMove");
    T_STREQ(thint_frame(), THINT);
    thint_end(&w);
}

/* 1.29.2 had none while a building was placed. */
TEST(wc3_target_hint, a_building_to_place_has_none) {
    thintWorld_t w = thint_begin();
    w.player->client->menu.on_location_selected = build_menu_send_builder;
    w.player->client->menu.build_project = MAKEFOURCC('h','h','o','u');
    T_STREQ(thint_frame(), "");
    T_EQ(thint.writes, 0);
    w.player->client->menu.build_project = 0;
    thint_end(&w);
}
#endif
