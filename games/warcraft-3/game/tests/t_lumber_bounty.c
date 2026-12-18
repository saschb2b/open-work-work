/* A kill that pays lumber, as 1.29.2 shows it (#2903, tools/parity/probes/bounty-effect.j): the coins rise whether it
 * pays gold, lumber or both, and the lumber text needs LumberBountyText* keys, which no stock file has. */
#include "t_utils.h"

static uint32_t lumber_bounty_sent;

static void lumber_bounty_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void lumber_bounty_unicast(edict_t *ent) { (void)ent, lumber_bounty_sent++; }
static int lumber_bounty_font(cstring_t name, uint32_t size) { return (void)name, (void)size, 1; }

#define LUMBER_BOUNTY_MODEL 91 // model index; t_purge.c's, unused by the fixtures' maps; the coins' art in this test

static int lumber_bounty_model(cstring_t name) { return (void)name, LUMBER_BOUNTY_MODEL; }

static uint32_t lumber_bounty_coins(void) {
    uint32_t count = 0;
    FOR_LOOP(i, globals.num_edicts) count += g_edicts[i].inuse && (g_edicts[i].svflags & SVF_OWNER_ONLY) &&
        g_edicts[i].s.model == LUMBER_BOUNTY_MODEL;
    return count;
}

/* Kill one creep that pays `row` under the Misc keys in `misc`; texts sent and coin effects spawned. */
static void lumber_bounty_kill(UnitBalance_t const *row, cstring_t misc, uint32_t texts, uint32_t coins) {
    gameClient_t *human = game.clients, *creep = game.clients + 1;
    stbIniCache_t const saved_misc = game.config.misc;
    void (*saved_write)(pfWriteType_t, void const *) = gi.Write;
    void (*saved_unicast)(edict_t *) = gi.unicast;
    int (*saved_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    int (*saved_model)(cstring_t) = game_test_media.ModelIndex;

    setup_test_world();
    game.config.misc = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, misc));
    edict_t *killer = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    edict_t *victim = alloc_test_unit(MAKEFOURCC('n','k','o','b'), 128.0f, 0.0f);
    human->ps.number = 0, creep->ps.number = 1, human->connected = true;
    killer->s.player = 0, victim->s.player = 1;
    victim->data.UnitBalance = row;
    creep->ps.stats[PLAYERSTATE_GIVES_BOUNTY] = 1;
    gi.Write = lumber_bounty_write, gi.unicast = lumber_bounty_unicast;
    game_test_media.FontIndex = lumber_bounty_font, game_test_media.ModelIndex = lumber_bounty_model;
    human->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    G_RegisterModel("TestUI\\Models\\anim_oneshot.mdx"); /* names the index: an effect without an animation ends at once */
    lumber_bounty_sent = 0;
    uint32_t const before = lumber_bounty_coins();

    G_AwardKillBounty(victim, killer);
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], (uint32_t)row->lumberBountyBase);
    T_EQ(lumber_bounty_sent, texts);
    T_EQ(lumber_bounty_coins() - before, coins);

    gi.Write = saved_write, gi.unicast = saved_unicast;
    game_test_media.FontIndex = saved_font, game_test_media.ModelIndex = saved_model;
    Stb_IniCacheFree(&game.config.misc), game.config.misc = saved_misc;
}

TEST(wc3_lumber_bounty, coins_rise_and_the_lumber_text_needs_its_keys) {
    static UnitBalance_t const lumber = { .lumberBountyBase = 7, .maxHealth = 100.0f };
    static UnitBalance_t const both = { .goldBountyBase = 9, .lumberBountyBase = 7, .maxHealth = 100.0f };
    static UnitBalance_t const nothing = { .maxHealth = 100.0f };
    cstring_t const stock = "[Misc]\nBountyTextLifetime=3\n";
    cstring_t const authored = "[Misc]\nBountyTextLifetime=3\nLumberBountyTextLifetime=3\nLumberBountyTextHeight=0.024\n";

    lumber_bounty_kill(&lumber, stock, 0, 1);
    lumber_bounty_kill(&both, stock, 1, 1);
    lumber_bounty_kill(&nothing, stock, 0, 0);
    lumber_bounty_kill(&lumber, authored, 1, 1);
    lumber_bounty_kill(&both, authored, 2, 1);
}
