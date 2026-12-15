#ifdef BZ_TESTS
#include "t_utils.h"

static unsigned qr_count, qr_flags, qr_player;

static void qr_receive(edict_t *ent, vec2_t const *pos, float seconds, color32_t tint, uint32_t flags) {
    (void)pos; (void)seconds; (void)tint;
    qr_count++;
    qr_flags = flags;
    qr_player = ent->client->ps.number;
}

TEST(wc3_quick_recall, local_setter_resets_only_the_callers_alert_history) {
    __typeof__(gi.MinimapPing) previous = gi.MinimapPing;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
        g_edicts[i].client = &game.clients[i];
    }
    qr_count = qr_flags = qr_player = 0;
    gi.MinimapPing = qr_receive;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        " if GetLocalPlayer() == Player(1) then\n"
        "  call SetCameraQuickPosition(680., -6348.)\n"
        " endif\n"
        "endfunction\n"));
    gi.MinimapPing = previous;
    T_EQ(qr_count, 1);
    T_EQ(qr_player, 1);
    T_EQ(qr_flags, MINIMAP_PING_RESET_RECALL);
    T_ASSERT(game.clients[1].camera.quick_position_set);
    T_FEQ(game.clients[1].camera.quick_position.x, 680, 0.01f);
    FOR_LOOP(i, 2) game.clients[i].connected = false;
    reset_entities();
    setup_test_world();
}
#endif
