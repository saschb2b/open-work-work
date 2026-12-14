#ifdef BZ_TESTS
/*
 * t_allies_race_overlay.c — the Allies dialog's race icons paint over the dialog's translucent backdrop, at the art's
 * full brightness (#1347). The client paints a plain FT_TEXTURE in the background pass, before every backdrop, so an
 * icon written without UIFLAG_TEXTURE_OVERLAY sat under AllianceBackdrop and showed at a third of its brightness, as
 * a disabled control would (docs/games/warcraft-3/allies-menu.md#race-icons).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define ARO_PLAYERS 2 // players; viewer 0 and its ally 1, whose row shows an icon
#define ARO_IMAGES 64 // images; distinct paths one Allies window registers, far fewer than this
#define ARO_ICONS "UI\\Widgets\\BattleNet\\chaticons\\tier2-" // the race icon set's path prefix

/* What the test reads of the written window: the registered paths and each race icon frame's flags. */
static struct {
    PATHSTR images[ARO_IMAGES];
    uint32_t nimages, nicons, overlay;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    int (*image)(cstring_t);
} aro_cap;
static mapInfo_t aro_info;

/* One index per distinct path, so a frame's texture index names the path the client would load. */
static int aro_image(cstring_t name) {
    FOR_LOOP(i, aro_cap.nimages) if (!strcmp(aro_cap.images[i], name)) return (int)i + 1;
    if (aro_cap.nimages == ARO_IMAGES) return 0;
    snprintf(aro_cap.images[aro_cap.nimages], sizeof(aro_cap.images[0]), "%s", name);
    return (int)++aro_cap.nimages;
}

static void aro_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIWINDOWFRAME || frame->flags.type != FT_TEXTURE || !frame->tex.index) return;
    if (frame->tex.index > aro_cap.nimages || strncmp(aro_cap.images[frame->tex.index - 1], ARO_ICONS, strlen(ARO_ICONS)))
        return;
    aro_cap.nicons++;
    if (frame->flagsvalue & UIFLAG_TEXTURE_OVERLAY) aro_cap.overlay++;
}
static void aro_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_allies_race_overlay, race_icons_paint_over_the_dialog_backdrop) {
    mapInfo_t const *saved;
    setup_test_world();
    memset(&aro_info, 0, sizeof(aro_info));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, ARO_PLAYERS) {
        gameClient_t *client = game.clients + i;
        aro_info.players[i].used = true, aro_info.players[i].playerType = kPlayerTypeHuman;
        client->mapplayer = aro_info.players + i;
        client->ps.number = i, client->ps.color = i, client->ps.name = i ? "Ally" : "Viewer";
        client->ps.race = i ? kPlayerRaceHuman : kPlayerRaceOrc;
        client->jass.name[0] = 0, client->jass.race_pref = 0, client->connected = true;
    }
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
    memset(&aro_cap, 0, sizeof(aro_cap));
    saved = level.mapinfo, level.mapinfo = &aro_info;
    aro_cap.write = gi.Write, aro_cap.unicast = gi.unicast, aro_cap.image = game_test_media.ImageIndex;
    gi.Write = aro_write, gi.unicast = aro_unicast, game_test_media.ImageIndex = aro_image;
    UI_ResetHud();
    UI_LoadHudAllies();
    UI_ShowAllies(g_edicts);
    UI_AlliesCancel(g_edicts);
    gi.Write = aro_cap.write, gi.unicast = aro_cap.unicast, game_test_media.ImageIndex = aro_cap.image;
    level.mapinfo = saved;
    T_EQ(aro_cap.nicons, 1u); /* the ally's Human icon */
    T_EQ(aro_cap.overlay, aro_cap.nicons);
}
#endif
