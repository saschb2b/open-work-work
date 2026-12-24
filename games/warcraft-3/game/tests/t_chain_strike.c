#ifdef BZ_TESTS
#include "t_utils.h"

/* The fog over the unit in the middle: the cells of its 128, from 128 to 256. */
static void chain_strike_fog(void) {
    box2_t const all = { .min = { -512, -512 }, .max = { 512, 512 } };
    box2_t const middle = { .min = { 140, -64 }, .max = { 244, 64 } };
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    G_FowSetStateRect(&(fogWrite_t){ 0, WC3_FOG_STATE_VISIBLE, false }, &all);
    G_FowSetStateRect(&(fogWrite_t){ 0, WC3_FOG_STATE_FOGGED, false }, &middle);
}

/* #1791: a late frame must not shift subsequent deadlines. The first strike follows the ordered target even when another
 * enemy is closer. While the first bolt flies (tools/parity/probes/bolt-cut.j, #3185): the target's edict gets another
 * unit, which ends the spell; the caster is removed, and the bolt still lands as the last one; the target dies, and the
 * chain goes on from it. A unit the caster's player does not see is passed (chain-sight.j). */
TEST(wc3_spell, chain_lightning_anchors_strikes_to_effect) {
    enum { WHOLE, REUSED, CASTER_GOES, TARGET_DIES, UNSEEN, WAYS };
    static float const life[WAYS][3] = {
        { 415, 427.75f, 438.5875f }, /* 85, less 15 % a jump, not cut to 72 (#3182) */
        { 500, 500, 500 },
        { 415, 500, 500 },
        { 0, 427.75f, 438.5875f },
        { 415, 500, 427.75f },
    };
    static char const data[] =
        "ID;PWXL;N;EBB;Y2;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"Rng1\"\n"
        "C;Y2;X1;K\"AOcl\"\nC;Y2;X2;K\"AOcl\"\nC;Y2;X3;K\"ground,enemy\"\n"
        "C;Y2;X4;K85\nC;Y2;X5;K3\nC;Y2;X6;K0.15\nC;Y2;X7;K500\nC;Y2;X8;K700\nE\n";
    uint32_t const code = MAKEFOURCC('A','O','c','l'), rdflags = game.clients[0].ps.rdflags;
    FOR_LOOP(way, WAYS) {
        uint32_t const second = way == UNSEEN ? 2 : 1;
        reset_entities();
        setup_test_world();
        level.time = 300;
        FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
        edict_t *caster = alloc_test_unit(MAKEFOURCC('O','f','a','r'), 0, 0);
        edict_t *units[3];
        caster->s.player = 0;
        caster->health.value = caster->health.max_value = 500;
        caster->svflags |= SVF_MONSTER;
        caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
        FOR_LOOP(i, 3) {
            units[i] = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300 - 100 * i, 0);
            units[i]->s.player = 1;
            units[i]->svflags |= SVF_MONSTER;
            units[i]->targtype = TARG_GROUND;
            units[i]->health.value = units[i]->health.max_value = 500;
        }
        T_ASSERT(S_CastUnitTargetSpell(caster, code, units[0]));
        T_FEQ(units[0]->health.value, 500, 0.001f);
        if (way == REUSED) units[0]->spawn_time++;
        if (way == CASTER_GOES) G_FreeEdict(caster);
        if (way == TARGET_DIES) units[0]->health.value = 0, units[0]->svflags |= SVF_DEADMONSTER;
        if (way == UNSEEN) chain_strike_fog();
        level.time = 549;
        G_RunEntities();
        T_FEQ(units[0]->health.value, way == TARGET_DIES ? 0 : 500, 0.001f);
        level.time = 600;
        G_RunEntities();
        T_FEQ(units[0]->health.value, life[way][0], 0.001f);
        T_FEQ(units[second]->health.value, 500, 0.001f);
        level.time = 800;
        G_RunEntities();
        T_FEQ(units[second]->health.value, life[way][second], 0.001f);
        T_FEQ(units[3 - second]->health.value, 500, 0.001f);
        level.time = 1050;
        G_RunEntities();
        FOR_LOOP(i, 3) T_FEQ(units[i]->health.value, life[way][i], 0.5f); /* the earlier ones regenerate meanwhile */
        if (way == UNSEEN) G_FowShutdown(), game.clients[0].ps.rdflags = rdflags;
        G_SetSLKRows("AbilityData", old);
        free_slk_rows(rows);
    }
}
#endif
