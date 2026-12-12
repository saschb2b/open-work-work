/* The loading bar's caption once this player has loaded (#519): 1.29.2 reads PRESS ANY KEY TO CONTINUE in a
 * single-player game, whatever number of human slots the map's war3map.w3i has (Sheep Tag 8.0, Cube Defense 5.2,
 * Legion TD Mega 3.44 with -loadfile), and WAITING FOR OTHER PLAYERS while other humans who joined are loading. */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../hud/hud_local.h"

static char caption_tip[64];

static void caption_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && frame->stat == UI_STAT_LOADING_STATUS_TEXT)
        strlcpy(caption_tip, frame->tooltip ? frame->tooltip : "", sizeof(caption_tip));
}

static void caption_unicast(edict_t *ent) { (void)ent; }

/* Writes the loading layout for a map with four human slots, of which `joined` were taken in the lobby (0: no
 * lobby, as `map` from the command line starts it), and returns the caption the client shows once loaded. */
static cstring_t caption_for(uint32_t joined, bool lobby) {
    mapInfo_t info = { .mapName = "Custom", .campaignBackgroundNumber = 0 };
    FOR_LOOP(i, 4) {
        info.players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = lobby };
        /* SV_ApplyLobbySettings: an open or unoccupied human slot resolves to no player. */
        if (lobby && i >= joined) info.players[i].playerType = kPlayerTypeNone;
    }
    caption_tip[0] = '\0';
    UI_WriteLoadingLayout(g_edicts, &info);
    return caption_tip;
}

TEST(wc3_loading, caption_counts_the_humans_who_joined_not_the_maps_human_slots) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_send = gi.unicast;
    char press[64], wait[64];

    UI_ResetHud(); UI_LoadHudLoading();
    T_NOT_NULL(hud.loading.LoadingBarText);
    if (!hud.loading.LoadingBarText) return;
    gi.Write = caption_write; gi.unicast = caption_unicast;
    strlcpy(press, UI_GetString("LOADING_PRESS_A_KEY"), sizeof(press));
    strlcpy(wait, UI_GetString("LOADING_WAITING_FOR_PLAYERS"), sizeof(wait));
    T_STREQ(press, "PRESS ANY KEY TO CONTINUE");
    T_STREQ(caption_for(0, false), press); /* `map` from the command line: only the local player */
    T_STREQ(caption_for(1, true), press);  /* single-player lobby: three open human slots */
    T_STREQ(caption_for(2, true), wait);   /* LAN game, two humans joined */
    T_STREQ(caption_for(4, true), wait);
    gi.Write = old_write; gi.unicast = old_send;
    UI_ResetHud();
}
#endif
