#ifdef BZ_TESTS
/* F11 ("cmd allies") does nothing in a single-player game (#1873). 1.29.2 (tools/parity/probes/input-hud.j, Lost
 * Temple against three computers): the top bar's Allies button is greyed and F11 leaves the frame as it was. The
 * engine greyed the button (hud_console.c) but the command opened the Alliances dialog anyway. With a second human the
 * dialog opens as before. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static uint32_t asp_unicasts;
static void asp_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void asp_unicast(edict_t *ent) { (void)ent; asp_unicasts++; }

/* Runs player 0's `allies` command with player 1 a human or a computer; the messages it sent. */
static uint32_t asp_allies(bool second_human) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    mapInfo_t const *saved = level.mapinfo;
    mapInfo_t info = { 0 };

    setup_test_world();
    FOR_LOOP(i, 2) {
        info.players[i].used = true;
        info.players[i].playerType = i == 0 || second_human ? kPlayerTypeHuman : kPlayerTypeComputer;
        game.clients[i].mapplayer = info.players + i;
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
    }
    level.mapinfo = &info;
    asp_unicasts = 0;
    gi.Write = asp_write, gi.unicast = asp_unicast;
    UI_ResetHud();
    UI_LoadHudAllies();
    G_ClientCommand(G_GetPlayerEntityByNumber(0), 1, (cstring_t[]){ "allies" });
    UI_AlliesCancel(G_GetPlayerEntityByNumber(0));
    gi.Write = old_write, gi.unicast = old_unicast;
    level.mapinfo = saved;
    return asp_unicasts;
}

TEST(wc3_allies_single_player, f11_opens_nothing_without_another_human) {
    T_EQ(asp_allies(false), 0u);
    T_ASSERT(asp_allies(true) > 0);
}

#endif
