#ifdef BZ_TESTS

#include "t_utils.h"

static char const unraisable_decay_units[] =
    "ID;PWXL;N;EBB;Y7;X2\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"deathType\"\n"
    "C;Y2;X1;K\"ocat\"\nC;Y2;X2;K2\n"
    "C;Y3;X1;K\"umtw\"\nC;Y3;X2;K2\n"
    "C;Y4;X1;K\"hfoo\"\nC;Y4;X2;K3\n"
    "C;Y5;X1;K\"hhou\"\nC;Y5;X2;K2\n"
    "C;Y6;X1;K\"Hpal\"\nC;Y6;X2;K2\n"
    "C;Y7;X1;K\"hgyr\"\nC;Y7;X2;K0\nE\n";

static edict_t *unraisable_decay_start(uint32_t type, float x, uint32_t flags) {
    edict_t *corpse = alloc_test_unit(type, x, 0.0f);
    corpse->s.player = 0;
    corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
    corpse->aiflags |= flags;
    corpse->health.value = 0.0f;
    corpse->think = monster_think;
    unit_begin_decay(corpse);
    return corpse;
}

static void unraisable_decay_ticks(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

TEST(wc3_unraisable_corpse_decay, authored_decay_without_raise_starts_in_bones) {
    reset_entities();
    setup_test_world();
    float const old_flesh = game.constants.decayTime, old_bone = game.constants.boneDecayTime;
    float const old_structure = game.constants.structureDecayTime, old_dissipate = game.constants.dissipateTime;
    game.constants.decayTime = 2.0f;
    game.constants.boneDecayTime = 88.0f;
    game.constants.structureDecayTime = 30.0f;
    game.constants.dissipateTime = 3.0f;
    slkTestData_t *rows = parse_slk_string(unraisable_decay_units), *old = G_SetSLKRows("UnitData", rows);

    edict_t *demolisher = unraisable_decay_start(MAKEFOURCC('o','c','a','t'), 0.0f, 0);
    edict_t *wagon = unraisable_decay_start(MAKEFOURCC('u','m','t','w'), 100.0f, 0);
    edict_t *footman = unraisable_decay_start(MAKEFOURCC('h','f','o','o'), 200.0f, 0);
    edict_t *runtime = unraisable_decay_start(MAKEFOURCC('h','f','o','o'), 300.0f, AI_CORPSE_UNRAISABLE);
    edict_t *farm = unraisable_decay_start(MAKEFOURCC('h','h','o','u'), 400.0f, 0);
    edict_t *hero = unraisable_decay_start(MAKEFOURCC('H','p','a','l'), 500.0f, 0);
    edict_t *flyer = unraisable_decay_start(MAKEFOURCC('h','g','y','r'), 600.0f, 0);
    T_STREQ(demolisher->currentmove->animation, "decay bone");
    T_STREQ(wagon->currentmove->animation, "decay bone");
    T_FEQ(demolisher->wait, 88.0f, 0.001f);
    T_FEQ(wagon->wait, 88.0f, 0.001f);
    T_ASSERT(!G_UnitIsRaisableCorpse(demolisher));
    T_ASSERT(!G_UnitIsRaisableCorpse(wagon));
    T_STREQ(footman->currentmove->animation, "decay flesh");
    T_FEQ(footman->wait, 2.0f, 0.001f);
    T_ASSERT(G_UnitIsRaisableCorpse(footman));
    T_STREQ(runtime->currentmove->animation, "decay flesh");
    T_FEQ(runtime->wait, 2.0f, 0.001f);
    T_ASSERT(!G_UnitIsRaisableCorpse(runtime));
    T_STREQ(farm->currentmove->animation, "decay bone");
    T_FEQ(farm->wait, 30.0f, 0.001f);
    T_STREQ(hero->currentmove->animation, "dissipate");
    T_FEQ(hero->wait, 3.0f, 0.001f);
    T_STREQ(flyer->currentmove->animation, "death");
    unraisable_decay_ticks(1);
    T_ASSERT(!flyer->inuse);

    reset_entities();
    G_SetSLKRows("UnitData", old);
    free_slk_rows(rows);
    game.constants.decayTime = old_flesh;
    game.constants.boneDecayTime = old_bone;
    game.constants.structureDecayTime = old_structure;
    game.constants.dissipateTime = old_dissipate;
}

TEST(wc3_unraisable_corpse_decay, reload_keeps_remaining_bone_lifetime) {
    reset_entities();
    setup_test_world();
    float const old_flesh = game.constants.decayTime, old_bone = game.constants.boneDecayTime;
    game.constants.decayTime = 2.0f;
    game.constants.boneDecayTime = 4.0f;
    slkTestData_t *rows = parse_slk_string(unraisable_decay_units), *old = G_SetSLKRows("UnitData", rows);
    edict_t *corpse = unraisable_decay_start(MAKEFOURCC('o','c','a','t'), 0.0f, 0);
    uint32_t const slot = corpse->s.number;
    uint32_t const frames_second = 1000 / FRAMETIME;
    unraisable_decay_ticks(frames_second);
    T_FEQ(corpse->wait, 3.0f, 0.001f);
    cstring_t file = Test_TempPath("unraisable-corpse-bone-phase.sav");
    T_ASSERT(WriteGame(file));
    unraisable_decay_ticks(4 * frames_second);
    T_ASSERT(ReadGame(file));
    corpse = g_edicts + slot;
    T_ASSERT(corpse->inuse);
    T_STREQ(corpse->currentmove->animation, "decay bone");
    T_FEQ(corpse->wait, 3.0f, 0.001f);
    T_ASSERT(!G_UnitIsRaisableCorpse(corpse));
    unraisable_decay_ticks(3 * frames_second - 1);
    T_ASSERT(corpse->inuse);
    unraisable_decay_ticks(1);
    T_ASSERT(!corpse->inuse);

    reset_entities();
    G_SetSLKRows("UnitData", old);
    free_slk_rows(rows);
    game.constants.decayTime = old_flesh;
    game.constants.boneDecayTime = old_bone;
}

#endif
