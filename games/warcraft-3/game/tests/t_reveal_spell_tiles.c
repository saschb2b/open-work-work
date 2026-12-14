#ifdef BZ_TESTS
/*
 * Far Sight and the Flare Gun reveal whole terrain tiles. tools/parity/probes/reveal-spells.j read IsVisibleToPlayer
 * at the centre of every tile around their points in 1.29.2: they light the tiles a radius fog modifier of the same
 * area lights (docs/games/warcraft-3/fog-and-cinematics.md#radius-modifiers), wherever in its tile the point fell.
 * Far Sight 600 lit the rows below; Far Sight 1800 and the Flare Gun's 1800 the same 29-tile circle. We revealed a
 * disc of 32-unit cells around the exact point, a tile wider than retail's on most sides.
 */
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"

#define RVT_ROW(r) [7 - (r)]

/* Area 600 around the tile holding the point; the test world's tile centres x = -960..960, y = 960 (row 7) down. */
static char const *const rvt_rows600[16] = {
    RVT_ROW(3) = "MMMMMVVVVVVVMMMM", RVT_ROW(2) = "MMMMMVVVVVVVMMMM", RVT_ROW(1) = "MMMMVVVVVVVVVMMM",
    RVT_ROW(0) = "MMMMVVVVVVVVVMMM", RVT_ROW(-1) = "MMMMVVVVVVVVVMMM", RVT_ROW(-2) = "MMMMMVVVVVVVMMMM",
    RVT_ROW(-3) = "MMMMMVVVVVVVMMMM", RVT_ROW(-4) = "MMMMMMMVVVMMMMMM",
};

/* Far Sight at its first level's 600, and the Flare Gun at 600 (its own is 1800) to show the area is read. */
static char const rvt_slk[] =
    "ID;PWXL;N;EBB;Y3;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Dur1\"\n"
    "C;Y1;X4;K\"Area1\"\nC;Y1;X5;K\"levels\"\nC;Y1;X6;K\"targs\"\n"
    "C;Y2;X1;K\"AOfs\"\nC;Y2;X2;K\"AOfs\"\nC;Y2;X3;K\"8\"\nC;Y2;X4;K\"600\"\nC;Y2;X5;K\"1\"\nC;Y2;X6;K\"\"\n"
    "C;Y3;X1;K\"AIfa\"\nC;Y3;X2;K\"AIfa\"\nC;Y3;X3;K\"45\"\nC;Y3;X4;K\"600\"\nC;Y3;X5;K\"1\"\nC;Y3;X6;K\"\"\nE\n";

static void rvt_cast(edict_t *caster, cstring_t code, vec2_t point) {
    abilityitem_t item = S_AbilityItem(FS_SLKKey(code));
    spellTarget_t target = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = point);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &target);
    S_AbilityMessage(caster, A_EXECUTE, &call);
}

/* Compares the 16x16 tile centres with rvt_rows600. */
static void rvt_expect(cstring_t code, vec2_t point, cstring_t when) {
    FOR_LOOP(index, 16) {
        char got[17] = { 0 }, want[17] = { 0 };
        FOR_LOOP(i, 16) {
            uint32_t const state = G_FowPointState(0, &(vec2_t){ -960.0f + 128.0f * (float)i, 960.0f - 128.0f * (float)index });
            want[i] = rvt_rows600[index] ? rvt_rows600[index][i] : 'M';
            got[i] = state == WC3_FOG_STATE_VISIBLE ? 'V' : state == WC3_FOG_STATE_FOGGED ? 'F' : 'M';
        }
        if (strcmp(got, want))
            printf("%s at %g,%g %s, row %d: got %s, 1.29.2 %s\n", code, point.x, point.y, when, 7 - (int)index, got, want);
        T_STREQ(got, want);
    }
}

TEST(wc3_reveal_spell_tiles, far_sight_and_flare_light_whole_tiles_as_in_1_29_2) {
    static cstring_t const codes[] = { "AOfs", "AIfa" };
    static vec2_t const points[] = { { 0, 0 }, { 37, 45 } };
    slkTestData_t *rows = parse_slk_string(rvt_slk), *old = G_SetSLKRows("AbilityData", rows);
    FOR_LOOP(c, 2) {
        FOR_LOOP(p, 2) {
            edict_t *caster;
            reset_entities(); setup_test_world(); level.time = 1000;
            G_FowInit(); G_FowConnectPlayer(0);
            game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
            caster = alloc_test_unit(MAKEFOURCC('O','f','a','r'), -896, -896);
            caster->s.player = 0; caster->spawn_time = level.time;
            caster->health.value = caster->health.max_value = 500;
            caster->runtime.sight_radius.day = caster->runtime.sight_radius.night = 0;
            rvt_cast(caster, codes[c], points[p]);
            rvt_expect(codes[c], points[p], "on the cast");
            if (!c) {
                /* Far Sight is written again after each fog update rebuilds what is visible. */
                G_FowUpdate();
                rvt_expect(codes[c], points[p], "after a fog update");
            }
            G_FowShutdown();
        }
    }
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows); reset_entities();
}
#endif
