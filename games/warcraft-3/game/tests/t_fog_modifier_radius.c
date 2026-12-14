#ifdef BZ_TESTS
/*
 * CreateFogModifierRadius's footprint (issue #1401). tools/parity/probes/fog-modifier-radius.j read
 * IsVisibleToPlayer / IsFoggedToPlayer at the centre of every terrain tile in a 16x16 block around started VISIBLE
 * modifiers in 1.29.2. The rows below are retail's, top row first (row 7, tile centres y = 960 down to -960, x =
 * -960 to 960). Retail lights whole tiles around the tile holding the centre, the radius rounded down to tiles: from
 * three tiles a midpoint circle without its northmost row, below that fixed shapes, nothing under one tile. We lit a
 * disc of 32-unit cells around the exact centre.
 */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define FMR_ROW(r) [7 - (r)]

typedef struct {
    float radius, x, y;
    char const *rows[16]; /* NULL: all masked */
} fmrCase_t;

static fmrCase_t const fmr_cases[] = {
    { 100, 0, 0, { NULL } },
    { 128, 0, 0, { FMR_ROW(0) = "MMMMMMMVVMMMMMMM", FMR_ROW(-1) = "MMMMMMMVVMMMMMMM" } },
    { 192, 0, 0, { FMR_ROW(0) = "MMMMMMMVVMMMMMMM", FMR_ROW(-1) = "MMMMMMMVVMMMMMMM" } },
    { 256, 0, 0, { FMR_ROW(2) = "MMMMMMMMVMMMMMMM", FMR_ROW(0) = "MMMMMMVVVMVMMMMM",
                   FMR_ROW(-1) = "MMMMMMMVVMMMMMMM", FMR_ROW(-2) = "MMMMMMMMVMMMMMMM" } },
    { 256, 100, 20, { FMR_ROW(2) = "MMMMMMMMVMMMMMMM", FMR_ROW(0) = "MMMMMMVVVMVMMMMM",
                      FMR_ROW(-1) = "MMMMMMMVVMMMMMMM", FMR_ROW(-2) = "MMMMMMMMVMMMMMMM" } },
    { 256, -37, -45, { FMR_ROW(1) = "MMMMMMMVMMMMMMMM", FMR_ROW(-1) = "MMMMMVVVMVMMMMMM",
                       FMR_ROW(-2) = "MMMMMMVVMMMMMMMM", FMR_ROW(-3) = "MMMMMMMVMMMMMMMM" } },
    { 384, 0, 0, { FMR_ROW(2) = "MMMMMMVVVVVMMMMM", FMR_ROW(1) = "MMMMMVVVVVVVMMMM", FMR_ROW(0) = "MMMMMVVVVVVVMMMM",
                   FMR_ROW(-1) = "MMMMMVVVVVVVMMMM", FMR_ROW(-2) = "MMMMMMVVVVVMMMMM",
                   FMR_ROW(-3) = "MMMMMMMVVVMMMMMM" } },
    { 512, 0, 0, { FMR_ROW(3) = "MMMMMVVVVVVVMMMM", FMR_ROW(2) = "MMMMMVVVVVVVMMMM", FMR_ROW(1) = "MMMMVVVVVVVVVMMM",
                   FMR_ROW(0) = "MMMMVVVVVVVVVMMM", FMR_ROW(-1) = "MMMMVVVVVVVVVMMM",
                   FMR_ROW(-2) = "MMMMMVVVVVVVMMMM", FMR_ROW(-3) = "MMMMMVVVVVVVMMMM",
                   FMR_ROW(-4) = "MMMMMMMVVVMMMMMM" } },
    { 896, 0, 0, { FMR_ROW(6) = "MMMMVVVVVVVVVMMM", FMR_ROW(5) = "MMMVVVVVVVVVVVMM", FMR_ROW(4) = "MMVVVVVVVVVVVVVM",
                   FMR_ROW(3) = "MMVVVVVVVVVVVVVM", FMR_ROW(2) = "MVVVVVVVVVVVVVVV", FMR_ROW(1) = "MVVVVVVVVVVVVVVV",
                   FMR_ROW(0) = "MVVVVVVVVVVVVVVV", FMR_ROW(-1) = "MVVVVVVVVVVVVVVV",
                   FMR_ROW(-2) = "MVVVVVVVVVVVVVVV", FMR_ROW(-3) = "MMVVVVVVVVVVVVVM",
                   FMR_ROW(-4) = "MMVVVVVVVVVVVVVM", FMR_ROW(-5) = "MMMVVVVVVVVVVVMM",
                   FMR_ROW(-6) = "MMMMVVVVVVVVVMMM", FMR_ROW(-7) = "MMMMMMVVVVVMMMMM" } },
};

/* The 512 circle is stopped, destroyed and replaced by a 256 one: its tiles stay fogged. */
static char const *const fmr_swap_rows[16] = {
    FMR_ROW(3) = "MMMMMFFFFFFFMMMM", FMR_ROW(2) = "MMMMMFFFVFFFMMMM", FMR_ROW(1) = "MMMMFFFFFFFFFMMM",
    FMR_ROW(0) = "MMMMFFVVVFVFFMMM", FMR_ROW(-1) = "MMMMFFFVVFFFFMMM", FMR_ROW(-2) = "MMMMMFFFVFFFMMMM",
    FMR_ROW(-3) = "MMMMMFFFFFFFMMMM", FMR_ROW(-4) = "MMMMMMMFFFMMMMMM",
};

static void fmr_world(void) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
}

static char fmr_letter(float x, float y) {
    uint32_t const state = G_FowPointState(0, &(vec2_t){ x, y });
    return state == WC3_FOG_STATE_VISIBLE ? 'V' : state == WC3_FOG_STATE_FOGGED ? 'F' : 'M';
}

/* Compares the 16x16 tile centres with the rows, each 'V' of them read as lit. */
static void fmr_expect(char const *const rows[16], float radius, char lit) {
    FOR_LOOP(index, 16) {
        char got[17] = { 0 }, want[17] = { 0 };
        FOR_LOOP(i, 16) {
            want[i] = rows[index] ? (rows[index][i] == 'V' ? lit : rows[index][i]) : 'M';
            got[i] = fmr_letter(-960.0f + 128.0f * (float)i, 960.0f - 128.0f * (float)index);
        }
        if (strcmp(got, want))
            printf("radius %g row %d: got %s, 1.29.2 %s\n", radius, 7 - (int)index, got, want);
        T_STREQ(got, want);
    }
}

/* Writes every case with one native call, head + "x, y, radius" + tail, runs one fog update and compares. */
static void fmr_run_cases(cstring_t head, cstring_t tail, char lit) {
    FOR_LOOP(n, sizeof(fmr_cases) / sizeof(fmr_cases[0])) {
        fmrCase_t const *c = &fmr_cases[n];
        char script[384];
        fmr_world();
        snprintf(script, sizeof(script), "function main takes nothing returns nothing\n  call %s, %g, %g, %g%s\nendfunction\n", head, c->x, c->y, c->radius, tail);
        T_ASSERT(run_test_jass(script));
        G_FowUpdate();
        fmr_expect(c->rows, c->radius, lit);
        G_FowShutdown();
    }
    reset_entities();
}

TEST(wc3_fog_modifier_radius, a_started_visible_radius_lights_whole_tiles_as_in_1_29_2) {
    fmr_run_cases("FogModifierStart(CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE", ", true, false))", 'V');
}

/* tools/parity/probes/fog-state-radius.j: direct SetFogStateRadius writes the same tiles, and by the next fog update
 * a visible write has turned fogged. */
TEST(wc3_fog_modifier_radius, set_fog_state_radius_writes_the_same_tiles) {
    fmr_run_cases("SetFogStateRadius(Player(0), FOG_OF_WAR_VISIBLE", ", true)", 'F');
    fmr_run_cases("SetFogStateRadius(Player(0), FOG_OF_WAR_FOGGED", ", true)", 'F');
}

TEST(wc3_fog_modifier_radius, a_replaced_radius_leaves_the_old_tiles_fogged) {
    fmr_world();
    T_ASSERT(run_test_jass(
        "globals\n  fogmodifier fmr_fm = null\nendglobals\n"
        "function fmr_swap takes nothing returns nothing\n"
        "  call FogModifierStop(fmr_fm)\n  call DestroyFogModifier(fmr_fm)\n"
        "  set fmr_fm = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0, 0, 256, true, false)\n"
        "  call FogModifierStart(fmr_fm)\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  set fmr_fm = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0, 0, 512, true, false)\n"
        "  call FogModifierStart(fmr_fm)\nendfunction\n"));
    G_FowUpdate();
    jass_callbyname(level.vm, "fmr_swap", false);
    G_FowUpdate();
    fmr_expect(fmr_swap_rows, 256, 'V');
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_FowShutdown();
    reset_entities();
}
#endif
