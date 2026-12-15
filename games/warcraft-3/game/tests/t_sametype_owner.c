#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_sametype_owner, same_type_uses_anchor_owner_with_shared_control) {
    reset_entities();
    setup_test_world();
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *cl = player->client;
    player_t *ally = G_GetPlayerByNumber(1);
    G_SetPlayerAlliance(&cl->ps, ally, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(ally, &cl->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(ally, &cl->ps, ALLIANCE_SHARED_CONTROL, true);
    edict_t *units[3];
    char ids[3][16];
    FOR_LOOP(i, 3) {
        units[i] = alloc_test_unit(FS_SLKKey("hfoo"), 64.0f * i, 64.0f);
        units[i]->s.player = i == 0 ? 0 : 1;
        units[i]->svflags |= SVF_MONSTER;
        snprintf(ids[i], sizeof(ids[i]), "%u", (unsigned)units[i]->s.number);
        T_ASSERT(G_UnitCanControl(cl, units[i]));
    }
    G_ClientCommand(player, 5, (cstring_t[]){ "select", ids[1], "sametype", ids[0], ids[2] });
    T_ASSERT(!G_IsEntitySelected(cl, units[0]));
    T_ASSERT(G_IsEntitySelected(cl, units[1]));
    T_ASSERT(G_IsEntitySelected(cl, units[2]));
    G_ClientCommand(player, 5, (cstring_t[]){ "select", ids[0], "sametype", ids[1], ids[2] });
    T_ASSERT(G_IsEntitySelected(cl, units[0]));
    T_ASSERT(!G_IsEntitySelected(cl, units[1]));
    T_ASSERT(!G_IsEntitySelected(cl, units[2]));
    G_SetPlayerAlliance(ally, &cl->ps, ALLIANCE_SHARED_CONTROL, false);
}
#endif
