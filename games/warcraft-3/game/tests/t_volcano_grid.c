#ifdef BZ_TESTS
#include "t_volcano_fixture.h"

/* Removing BNva after each hit exposed every blast, including the ones
 * completely hidden inside a previous blast on the unmodified grid. */
TEST(wc3_volcano_rocks, custom_ring_counts_and_spacing) {
    static uint32_t const expected[] = { 1, 5, 7, 9, 10 };
    for (uint32_t rings = 1; rings <= 8; rings++) {
        vrFix_t fix;
        edict_t *rocks[64];
        uint32_t counts[5] = {0};
        float const step = 500.0f / (rings + 0.5f);
        vr_setup(&fix, rings);
        T_ASSERT(S_CastPointTargetSpell(fix.caster, FS_SLKKey("ANvc"), &(vec2_t){0}));
        uint32_t const n = vr_rocks(rocks, 64);
        T_ASSERT(n <= 32);
        FOR_LOOP(i, MIN(n, 64u)) {
            float const d = Vector2_len(&rocks[i]->s.origin2);
            uint32_t const ring = (uint32_t)roundf(d / step);
            T_ASSERT(ring <= 4 && ring <= rings);
            if (ring <= 4)
                counts[ring]++;
        }
        FOR_LOOP(i, 5)
            T_EQ(counts[i], i <= rings ? expected[i] : 0u);
        vr_done(&fix);
    }
}

/* Select a rock's landing point and clock while keeping its real payload
 * and impact callback. At two rings the full and half radii are 100 and 200. */
static void vr_land_at(edict_t *rock, float x, uint32_t now) {
    rock->s.origin2 = (vec2_t){ x, 0 };
    level.time = rock->freetime = now;
    volcano_rock_land_wait(rock);
}

TEST(wc3_volcano_rocks, only_first_full_overlap_renews_a_half_hit) {
    vrFix_t fix;
    edict_t *rocks[16];
    uint32_t const buff = FS_SLKKey("BNva");
    vr_setup(&fix, 2);
    edict_t *u = vr_spawn(FS_SLKKey("hfoo"), 1, 0, 0, &vr_unit);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, FS_SLKKey("ANvc"), &(vec2_t){0}));
    T_ASSERT(vr_rocks(rocks, 16) >= 5);
    vr_land_at(rocks[0], 150, 2000);
    T_FEQ(u->health.value, VR_LIFE - VR_HALF, .001f);
    vr_land_at(rocks[1], 145, 2500);
    heroabilitystatus_t const *guard = unit_findstatus(u, buff);
    T_NOT_NULL(guard);
    if (guard)
        T_EQ(guard->timestamp, 2000u + VR_INTERVAL);
    cstring_t path = Test_TempPath("volcano-guard.bin");
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    vr_land_at(rocks[2], 80, 5500);
    vr_land_at(rocks[3], 70, 5800);
    guard = unit_findstatus(u, buff);
    T_NOT_NULL(guard);
    if (guard)
        T_EQ(guard->timestamp, 5500u + VR_INTERVAL);
    T_FEQ(u->health.value, VR_LIFE - VR_HALF, .001f);
    edict_t *far = vr_spawn(FS_SLKKey("hfoo"), 1, 200, 0, &vr_unit);
    edict_t *near = vr_spawn(FS_SLKKey("hfoo"), 1, 120, 0, &vr_unit);
    vr_land_at(rocks[4], 0, 6100);
    T_FEQ(u->health.value, VR_LIFE - VR_HALF, .001f);
    T_FEQ(far->health.value, VR_LIFE - VR_HALF, .001f);
    T_FEQ(near->health.value, VR_LIFE - VR_FULL, .001f);
    vr_done(&fix);
}
#endif
