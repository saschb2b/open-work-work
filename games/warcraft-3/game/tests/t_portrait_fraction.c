#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/hud_local.h"

static char pfr_health[32];

static void pfr_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->stat == UI_STAT_SELECTION_HEALTH_TEXT && frame->text)
        strlcpy(pfr_health, frame->text, sizeof(pfr_health));
}

static void pfr_unicast(edict_t *player) { (void)player; }

TEST(wc3_portrait_fraction, life_rounds_up_and_mana_truncates) {
    static float const values[] = { 30, 30.25f, 30.75f, 30.99f, 31.01f, 31, 31.999872f, 32.127308f };
    static uint32_t const life[] = { 30, 31, 31, 31, 32, 31, 32, 33 };
    reset_entities();
    setup_test_world();
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    bool connected = client->connected;
    client->connected = true;
    edict_t *mage = alloc_test_unit(FS_SLKKey("Hamg"), 0, 0);
    mage->s.player = client->ps.number;
    mage->health.max_value = 450;
    mage->mana.max_value = 285;
    G_SelectEntity(client, mage);
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    gi.Write = pfr_write;
    gi.unicast = pfr_unicast;
    FOR_LOOP(i, sizeof(values) / sizeof(*values)) {
        mage->health.value = mage->mana.value = values[i];
        G_RefreshInfoPanel(player);
        T_EQ(client->ps.stats[UI_PLAYERSTAT_SELECTION_HEALTH], life[i]);
        T_EQ(client->ps.stats[UI_PLAYERSTAT_SELECTION_MANA], (uint32_t)values[i]);
        T_EQ(mage->health.value, values[i]);
    }
    pfr_health[0] = 0;
    UI_WriteSelectedPortraitLayer(player);
    T_STREQ(pfr_health, "33 / 450");
    gi.Write = write;
    gi.unicast = unicast;
    client->connected = connected;
    reset_entities();
}
#endif
