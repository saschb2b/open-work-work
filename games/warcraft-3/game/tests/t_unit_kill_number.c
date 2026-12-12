#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

/* `unit kill <number>` kills the unit it names whatever is selected (docs/cheat-commands.md). The campaign completion
 * check (tools/wc3_campaign_complete.py) sent `select N` and `unit kill`; while a target command was armed, `select N`
 * was taken as that command's target click, the selection stayed on the player's own hero and `unit kill` killed it
 * (NightElf02: Tyrande, and the mission's defeat). */

static cstring_t unit_kill_cheat_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "sv_cheats") ? "1" : fallback;
}

TEST(wc3_unit_kill_number, kills_the_named_unit_and_spares_the_selection) {
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    edict_t *hero, *enemy, *clent = &g_edicts[0];
    char number[16];
    cstring_t kill[] = { "unit", "kill", number }, bad[] = { "unit", "kill", "x9" };

    setup_test_world();
    clent->client->connected = true;
    clent->client->ps.number = 0;
    gi.CvarString = unit_kill_cheat_cvar;
    hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 64, 64);
    hero->s.player = 0, hero->svflags |= SVF_MONSTER, hero->die = unit_die;
    enemy = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 640, 64);
    enemy->s.player = 7, enemy->svflags |= SVF_MONSTER, enemy->die = unit_die;
    G_SetUnitFlag(enemy, UNIT_FLAG_INVULNERABLE, true);
    G_SelectEntity(clent->client, hero);
    snprintf(number, sizeof(number), "%u", (unsigned)enemy->s.number);

    G_ClientCommand(clent, 3, kill);
    T_ASSERT(enemy->svflags & SVF_DEADMONSTER);
    T_EQ(enemy->health.value, 0);
    T_ASSERT(!(hero->svflags & SVF_DEADMONSTER));
    T_ASSERT(hero->selected & 1);

    /* not a unit number: nothing dies, the selection included */
    G_ClientCommand(clent, 3, bad);
    T_ASSERT(!(hero->svflags & SVF_DEADMONSTER));
    gi.CvarString = old_cvar;
}
#endif
