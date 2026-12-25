#ifdef BZ_TESTS
/* #3394: common.ai's counts and town questions read the list of units ai/g_bot_units.c keeps instead of every edict. It
 * has to hold what a walk of the edicts finds, after a unit is made, dies, is removed and has its slot given away. */
#include "test.h"
#include "t_utils.h"
#include "ai/bot_units.h"

enum {
    BUN_FOOT = MAKEFOURCC('h', 'f', 'o', 'o'),
    BUN_TREE = MAKEFOURCC('L', 'T', 'l', 't'),
    BUN_PLAYER = 2, // player slot; the bot fixtures' usual computer player
};

static edict_t *bun_unit(float x) {
    edict_t *unit = alloc_test_unit(BUN_FOOT, x, 0);
    unit->svflags |= SVF_MONSTER, unit->s.player = BUN_PLAYER;
    unit->health.value = unit->health.max_value = 100;
    return unit;
}

/* Whether the list names the units a walk of all edicts finds, in its order. */
static bool bun_as_walk(void) {
    edict_t *const *at = G_BotUnits();
    FILTER_EDICTS(ent, ent->inuse && (ent->svflags & SVF_MONSTER)) {
        while (*at && !(*at)->inuse) at++;
        if (*at != ent) return false;
        at++;
    }
    while (*at && !(*at)->inuse) at++;
    return !*at;
}

TEST(wc3_bot_units, the_list_is_what_a_walk_of_the_edicts_finds) {
    edict_t *units[4];
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 4) {
        units[i] = bun_unit(i * 100.0f);
        alloc_test_unit(BUN_TREE, 50 + i * 100.0f, 500)->targtype = TARG_TREE; /* no unit */
    }
    T_ASSERT(bun_as_walk());
    uint32_t const walks = G_TestBotUnitWalks();
    G_FreeEdict(units[1]);
    T_ASSERT(bun_as_walk());
    T_EQ(G_TestBotUnitWalks(), walks); /* asked again with nothing new, no walk */
    level.time += 2000; /* past a freed slot's rest */
    T_ASSERT(bun_unit(900) == units[1]);
    T_ASSERT(bun_as_walk());
    level.time += 2000;
    G_FreeEdict(units[2]);
    level.time += 2000;
    T_ASSERT(alloc_test_unit(BUN_TREE, 700, 700) == units[2]);
    T_ASSERT(bun_as_walk());
    T_EQ(G_TestBotUnitWalks(), walks + 2);
}

/* The list is made anew while a walk is on it, once the body has made something and asks for units itself. The walk went on
 * at its old place in the new list: a unit freed before had moved all others up by one, so a shop beside one that had just
 * sold something was passed over (#1575). */
TEST(wc3_bot_units, a_walk_goes_on_behind_its_unit_in_a_new_list) {
    edict_t *units[4];
    uint32_t met = 0;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 4) units[i] = bun_unit(i * 100.0f);
    T_ASSERT(bun_as_walk());
    G_FreeEdict(units[0]);
    FILTER_BOT_UNITS(unit, unit->inuse) {
        if (met < 3) T_ASSERT(unit == units[met + 1]);
        if (!met++) bun_unit(900);
        T_ASSERT(*G_BotUnits() == units[1]);
    }
    T_EQ(met, 4); /* the new one too, as a walk of the edicts meets it */
}

/* A load brings back the serial counter of its save: a list made after that save lacks a unit that died since. */
TEST(wc3_bot_units, a_new_game_begins_a_new_list) {
    reset_entities();
    setup_test_world();
    edict_t *unit = bun_unit(0);
    unit->inuse = false;
    T_NULL(*G_BotUnits());
    unit->inuse = true;
    G_BotShutdown();
    T_ASSERT(*G_BotUnits() == unit);
}

#endif
