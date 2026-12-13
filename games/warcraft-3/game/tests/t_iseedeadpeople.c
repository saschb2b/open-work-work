#ifdef BZ_TESTS
/*
 * t_iseedeadpeople.c — the iseedeadpeople chat cheat (issue #623), as 1.29.2 measured it
 * (docs/games/warcraft-3/chat-cheats.md): on, fog and the black mask go off as FogEnable(false) and
 * FogMaskEnable(false) turn them off, and the whole map is explored. A script's FogEnable(true) brings the fog back,
 * but units everywhere stay visible to the player while the cheat is on. Off, fog and mask come back whatever the
 * script had set, units in fog are hidden again, and the map stays explored.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define IS_FAR 1500.0f // world units; well past the footman's sight, inside the test map

typedef struct { edict_t *foe, *tree; } isWorld_t;

/* A footman of player 0 at the origin, an enemy footman and a tree far away; a script that turns fog on or off. */
static isWorld_t is_begin(void) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    game.clients[0].chat_cheats = 0;
    T_ASSERT(run_test_jass(
        "function fog_on takes nothing returns nothing\n"
        "  call FogEnable(true)\n"
        "  call FogMaskEnable(true)\n"
        "endfunction\n"
        "function fog_off takes nothing returns nothing\n"
        "  call FogEnable(false)\n"
        "  call FogMaskEnable(false)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    edict_t *mine = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f), *foe, *tree;
    mine->s.player = 0, mine->svflags |= SVF_MONSTER, mine->s.model = 1;
    foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), IS_FAR, IS_FAR);
    foe->s.player = 1, foe->svflags |= SVF_MONSTER, foe->s.model = 1;
    tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), -IS_FAR, IS_FAR);
    tree->s.player = PLAYER_NEUTRAL_PASSIVE, tree->svflags |= SVF_STATIC_SCENERY, tree->s.model = 1;
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    return (isWorld_t){ foe, tree };
}

static void is_end(void) {
    G_FowShutdown();
    reset_entities();
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    game.clients[0].chat_cheats = 0;
    level.started = level.scriptsStarted = false;
}

static void is_say(cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text });
    globals.RunFrame();
}

static void is_script(cstring_t func) {
    jass_callbyname(level.vm, func, false);
    globals.RunFrame();
}

static bool is_sees(edict_t *ent) { return globals.CanSeeEntity(0, ent); }
static bool is_fog(void) { return !(game.clients[0].ps.rdflags & RDF_NOFOG); }
static bool is_mask(void) { return !(game.clients[0].ps.rdflags & RDF_NOFOGMASK); }

/* On: no fog, no mask, everything seen. Off: fog and mask back, the far unit hidden, the far tree still sent. */
TEST(wc3_iseedeadpeople, it_reveals_the_map_and_off_leaves_it_explored) {
    isWorld_t w = is_begin();
    T_ASSERT(G_IsSinglePlayer());
    T_ASSERT(!is_sees(w.foe));
    T_ASSERT(!is_sees(w.tree));
    is_say("iseedeadpeople");
    T_ASSERT(!is_fog());
    T_ASSERT(!is_mask());
    T_ASSERT(is_sees(w.foe));
    is_say("ISeeDeadPeople");
    T_ASSERT(is_fog());
    T_ASSERT(is_mask());
    T_ASSERT(!is_sees(w.foe));
    T_ASSERT(is_sees(w.tree));
    is_end();
}

/* A script's FogEnable(true) under the cheat brings the fog back, but the far unit stays seen until the cheat goes. */
TEST(wc3_iseedeadpeople, units_stay_seen_through_a_script_s_fog) {
    isWorld_t w = is_begin();
    is_say("iseedeadpeople");
    is_script("fog_on");
    T_ASSERT(is_fog());
    T_ASSERT(is_sees(w.foe));
    is_say("iseedeadpeople");
    T_ASSERT(!is_sees(w.foe));
    is_end();
}

/* Off turns fog and mask on, though a script had turned them off. */
TEST(wc3_iseedeadpeople, off_turns_fog_on_over_a_script_s_fog_off) {
    isWorld_t w = is_begin();
    is_script("fog_off");
    is_say("iseedeadpeople");
    is_say("iseedeadpeople");
    T_ASSERT(is_fog());
    T_ASSERT(is_mask());
    T_ASSERT(!is_sees(w.foe));
    is_end();
}

/* A save keeps the cheat on: the loaded game still shows the far unit through a script's fog. */
TEST(wc3_iseedeadpeople, a_save_keeps_it_on) {
    cstring_t filename = Test_TempPath("wc3-iseedeadpeople.sav");
    isWorld_t w = is_begin();
    is_say("iseedeadpeople");
    is_script("fog_on");
    T_ASSERT(WriteGame(filename));
    game.clients[0].chat_cheats = 0;
    T_ASSERT(ReadGame(filename));
    T_ASSERT(game.clients[0].chat_cheats & CHAT_CHEAT_SEE_ALL);
    T_ASSERT(is_sees(w.foe));
    is_end();
    remove(filename);
}

#endif
