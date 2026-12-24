#ifdef BZ_TESTS
/*
 * t_allies_units_box.c — the boxes of the Allies dialog in a LAN game with Lock Teams off, as two 1.29.2 machines
 * showed them (#2924, docs/games/warcraft-3/allies-menu.md#alliance-editing). Share Units is grey until both Ally and
 * Share Vision are ticked. Here it was open at any time and ticked the other two along with itself.
 */
#include "t_utils.h"
#include "../hud/hud_local.h"

#define AUB_ALLY 0x1Fu // alliance bits 0-4: passive, help request and response, shared experience, shared spells
#define AUB_VISION (1u << ALLIANCE_SHARED_VISION) // alliance bit 5
#define AUB_UNITS (1u << ALLIANCE_SHARED_CONTROL) // alliance bit 6, all that the box sets

static mapInfo_t aub_info;
static mapInfo_t const *aub_saved;
static uint32_t aub_boxes, aub_grey;
static __typeof__(gi.Write) aub_old_write;
static __typeof__(gi.unicast) aub_old_unicast;

static void aub_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIWINDOWFRAME || (frame->flags.type != FT_CHECKBOX && frame->flags.type != FT_GLUECHECKBOX)) return;
    aub_boxes++;
    if (frame->flagsvalue & UIFRAME_DISABLED) aub_grey++;
}
static void aub_unicast(edict_t *ent) { (void)ent; }

static void aub_begin(void) {
    reset_entities(); setup_test_world();
    aub_saved = level.mapinfo, level.mapinfo = &aub_info;
    memset(&aub_info, 0, sizeof(aub_info));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        gameClient_t *client = game.clients + i;
        aub_info.players[i].used = true, aub_info.players[i].playerType = kPlayerTypeHuman;
        client->mapplayer = aub_info.players + i, client->ps.name = i ? "Ben" : "Anna";
        client->ps.number = i, client->connected = true;
    }
    aub_old_write = gi.Write, aub_old_unicast = gi.unicast;
    gi.Write = aub_write, gi.unicast = aub_unicast;
    UI_ResetHud();
    UI_LoadHudAllies();
    UI_ShowAllies(g_edicts);
}

static void aub_end(void) {
    UI_AlliesCancel(g_edicts);
    gi.Write = aub_old_write, gi.unicast = aub_old_unicast;
    level.mapinfo = aub_saved;
    FOR_LOOP(i, 2) game.clients[i].mapplayer = NULL, game.clients[i].connected = false;
    memset(level.alliances, 0, sizeof(level.alliances));
}

/* Clicks one box of Ben's row and tells how many of the dialog's boxes are drawn grey afterwards. */
static uint32_t aub_click(PLAYERALLIANCE type) {
    aub_boxes = aub_grey = 0;
    UI_AlliesToggle(g_edicts, 1, type);
    return aub_grey;
}

/* What the dialog would set, as Accept does. */
static uint32_t aub_accept(void) {
    UI_AlliesAccept(g_edicts);
    uint32_t const mask = level.alliances[0][1];
    UI_ShowAllies(g_edicts);
    return mask;
}

TEST(wc3_allies_units_box, share_units_waits_for_ally_and_share_vision) {
    aub_begin();
    aub_click(ALLIANCE_SHARED_CONTROL);
    T_EQ(aub_accept(), 0u);
    T_EQ(aub_click(ALLIANCE_PASSIVE), 1u); /* the three boxes of the row and Allied Victory, Share Units grey */
    T_EQ(aub_boxes, 4u);
    aub_click(ALLIANCE_SHARED_CONTROL);
    T_EQ(aub_accept(), AUB_ALLY);
    T_EQ(aub_click(ALLIANCE_SHARED_VISION), 0u);
    aub_click(ALLIANCE_SHARED_CONTROL);
    T_EQ(aub_accept(), AUB_ALLY | AUB_VISION | AUB_UNITS);
    aub_end();
}

/* Vision is lent without an alliance too, and stays as Ally is cleared, which takes Share Units along. */
TEST(wc3_allies_units_box, share_vision_stands_by_itself) {
    aub_begin();
    FOR_LOOP(type, 3) aub_click(((PLAYERALLIANCE[]){ ALLIANCE_PASSIVE, ALLIANCE_SHARED_VISION, ALLIANCE_SHARED_CONTROL })[type]);
    T_EQ(aub_accept(), AUB_ALLY | AUB_VISION | AUB_UNITS);
    T_EQ(aub_click(ALLIANCE_PASSIVE), 1u);
    T_EQ(aub_accept(), AUB_VISION);
    aub_click(ALLIANCE_SHARED_VISION);
    T_EQ(aub_accept(), 0u);
    aub_click(ALLIANCE_SHARED_VISION);
    T_EQ(aub_accept(), AUB_VISION);
    aub_end();
}

/* Lock Teams greys Ally, Share Vision and Allied Victory (measured, docs/games/warcraft-3/lobby-options.md): they took
 * no click but looked open. */
TEST(wc3_allies_units_box, locked_teams_grey_what_takes_no_click) {
    uint32_t const flags = level.setup.map_flags;
    aub_begin();
    level.alliances[0][1] = AUB_ALLY | AUB_VISION;
    level.setup.map_flags = WC3_MAP_LOCK_ALLIANCE_CHANGES;
    UI_ShowAllies(g_edicts);
    T_EQ(aub_click(ALLIANCE_SHARED_CONTROL), 3u);
    T_EQ(aub_boxes, 4u);
    T_EQ(aub_accept(), AUB_ALLY | AUB_VISION | AUB_UNITS);
    level.setup.map_flags = flags;
    aub_end();
}
#endif
