#ifdef BZ_TESTS
/*
 * The Flare Gun's and the Crystal Ball's reveal holds through the frames. tools/parity/probes/reveal-spells.j read
 * the Flare Gun's area in 1.29.2 three seconds after the shot: visible. Ours read fogged: the thinker wrote it
 * visible in its think, and the fog update that ends every frame rebuilt what is visible and re-applied Far Sight's
 * thinkers only, so the area was fogged again before any snapshot showed it.
 */
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"

/* The Flare Gun and the Crystal Ball at a non-stock area of 600 (theirs are 1800 and 900). */
static char const rtf_slk[] =
    "ID;PWXL;N;EBB;Y3;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Dur1\"\nC;Y1;X4;K\"Area1\"\n"
    "C;Y1;X5;K\"levels\"\nC;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AIfa\"\nC;Y2;X2;K\"AIfa\"\nC;Y2;X3;K\"45\"\nC;Y2;X4;K\"600\"\nC;Y2;X5;K\"1\"\n"
    "C;Y3;X1;K\"AIta\"\nC;Y3;X2;K\"AIta\"\nC;Y3;X3;K\"10\"\nC;Y3;X4;K\"600\"\nC;Y3;X5;K\"1\"\n"
    "C;Y3;X6;K\"3\"\nC;Y3;X7;K\"Bdet\"\nE\n";

static void rtf_cast(edict_t *caster, cstring_t code, vec2_t point) {
    abilityitem_t item = S_AbilityItem(FS_SLKKey(code));
    spellTarget_t target = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = point);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &target);
    S_AbilityMessage(caster, A_EXECUTE, &call);
}

static uint32_t rtf_state(float x, float y) { return G_FowPointState(0, &(vec2_t){ x, y }); }

TEST(wc3_reveal_thinker_fog, flare_and_crystal_ball_stay_visible_through_the_frames) {
    static cstring_t const codes[] = { "AIfa", "AIta" };
    slkTestData_t *rows = parse_slk_string(rtf_slk), *old = G_SetSLKRows("AbilityData", rows);
    FOR_LOOP(c, 2) {
        edict_t *caster, *player;
        reset_entities(); setup_test_world(); level.time = 1000;
        player = G_GetPlayerEntityByNumber(0);
        player->client->connected = true;
        level.started = level.scriptsStarted = true;
        T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* G_RunFrame runs the VM */
        G_FowInit(); G_FowConnectPlayer(0);
        game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
        caster = alloc_test_unit(MAKEFOURCC('H','p','a','l'), -896, -896);
        caster->s.player = 0; caster->spawn_time = level.time;
        caster->health.value = caster->health.max_value = 500;
        caster->runtime.sight_radius.day = caster->runtime.sight_radius.night = 0;
        rtf_cast(caster, codes[c], (vec2_t){ 0, 0 });
        FOR_LOOP(frame, 3) {
            G_RunFrame();
            T_EQ(rtf_state(64, 64), WC3_FOG_STATE_VISIBLE);
            T_EQ(rtf_state(64 + 384, 64), WC3_FOG_STATE_VISIBLE);
            T_EQ(rtf_state(64, 64 - 384), WC3_FOG_STATE_VISIBLE);
            T_ASSERT(rtf_state(832, 832) != WC3_FOG_STATE_VISIBLE);
        }
        G_FowShutdown();
    }
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows); reset_entities();
}
#endif
