#ifdef BZ_TESTS
/*
 * t_iocainepowder.c — the iocainepowder chat cheat (issue #623), as 1.29.2 measured it
 * (docs/games/warcraft-3/chat-cheats.md): a corpse that begins to decay while it is on decays 16 times faster to the
 * end, the code turned off or not; a corpse already decaying keeps its time. The death animation keeps its length.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void unit_begin_decay(edict_t *self);

#define IOC_FOOTMAN MAKEFOURCC('h','f','o','o')
#define IOC_FARM MAKEFOURCC('h','h','o','u')

/* UnitData.slk's deathType as 1.29.2 authors it: the Footman's 3 (raise and decay), the Farm's 2 (decay). */
static const char ioc_units[] =
    "ID;PWXL;N;EBB;Y3;X2\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"deathType\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K3\n"
    "C;Y3;X1;K\"hhou\"\nC;Y3;X2;K2\nE\n";

static void ioc_say(cstring_t text) { G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text }); }

/* A unit of player 0 whose death animation just ended: its decay begins. */
static edict_t *ioc_corpse(uint32_t type) {
    edict_t *corpse = alloc_test_unit(type, 0.0f, 0.0f);
    corpse->s.player = 0;
    corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
    corpse->health.value = 0.0f;
    unit_begin_decay(corpse);
    return corpse;
}

/* The flesh phase ends: the corpse's bone phase begins. */
static void ioc_flesh_ends(edict_t *corpse) {
    corpse->wait = (float)FRAMETIME / 1000.0f;
    corpse->currentmove->think(corpse);
}

/* 1.29.2's MiscData times: flesh 2 s and bones 88 s, a footman gone 5.6 s after its death animation with the code
 * on (in place of 90 s); a structure's 30 s, a farm's 1.9 s. */
TEST(wc3_iocainepowder, a_corpse_that_begins_to_decay_with_the_code_on_decays_sixteen_times_faster) {
    float const flesh = game.constants.decayTime, bone = game.constants.boneDecayTime;
    float const structure = game.constants.structureDecayTime;
    slkTestData_t *rows = parse_slk_string(ioc_units), *old;
    edict_t *slow, *fast, *farm;
    reset_entities(); setup_test_world();
    old = G_SetSLKRows("UnitData", rows);
    game.clients[0].chat_cheats = 0;
    game.constants.decayTime = 2.0f, game.constants.boneDecayTime = 88.0f, game.constants.structureDecayTime = 30.0f;
    T_ASSERT(G_IsSinglePlayer());
    slow = ioc_corpse(IOC_FOOTMAN);
    T_FEQ(slow->wait, 2.0f, 0.001f);
    ioc_say("iocainepowder");
    fast = ioc_corpse(IOC_FOOTMAN);
    T_FEQ(fast->wait, 0.125f, 0.001f);
    farm = ioc_corpse(IOC_FARM);
    T_ASSERT(G_UnitIsStructure(farm));
    T_FEQ(farm->wait, 1.875f, 0.001f);
    ioc_flesh_ends(slow);
    T_FEQ(slow->wait, 88.0f, 0.001f);
    ioc_say("iocainepowder");
    ioc_flesh_ends(fast);
    T_FEQ(fast->wait, 5.5f, 0.001f);
    game.clients[0].chat_cheats = 0;
    game.constants.decayTime = flesh, game.constants.boneDecayTime = bone, game.constants.structureDecayTime = structure;
    reset_entities(); setup_test_world();
    G_SetSLKRows("UnitData", old);
    free_slk_rows(rows);
}

#endif
