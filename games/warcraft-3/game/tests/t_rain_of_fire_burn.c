#ifdef BZ_TESTS
/*
 * t_rain_of_fire_burn.c - Rain of Fire's waves fall before they hit, and a unit carries one burn that each wave renews.
 *
 * 1.29.2 measured (tools/parity/probes/hero-effects-neutral1.j, round Rain of Fire; Pit Lord, an enemy Footman with
 * 0 armor): at level 1 (6 waves of 25, burn 5/s, Dur 3) the first wave lands 0.9 s after the EFFECT, with the shard
 * fall Blizzard has. Its 25 and a burn tick of 5 land together, and the burn ticks once a second until Dur - 1 s after
 * the last wave: 14 damage events, 190 = 6 x 25 + 8 x 5. BNrd stays until Dur after the last wave and BNrf one wave
 * interval after it. The engine hit at the EFFECT, started a 3-tick burn per wave (240 at level 1) and gave neither
 * buff (#1821).
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define RFB_START 1000u // milliseconds; level.time at the cast
#define RFB_FALL 800u // milliseconds; the shard fall before a wave's damage, as Blizzard's (wave-spell-timing.md)
#define RFB_WAVES 4u // fixture DataA; waves, not stock 6
#define RFB_HIT 20.0f // fixture DataB; damage a wave, not stock 25
#define RFB_BURN 7.0f // fixture DataE; burn damage a second, not stock 5
#define RFB_DUR 2u // fixture Dur1; seconds the burn lasts after a wave, not stock 3
#define RFB_FRAMES 90u // frames; 9 s, past the last burn tick
#define RFB_BNRD MAKEFOURCC('B', 'N', 'r', 'd') // buff; the burn, until Dur after the last wave
#define RFB_BNRF MAKEFOURCC('B', 'N', 'r', 'f') // buff; in the rain, until one interval after the last wave

/* ANrf as 1.29.2's AbilityData.slk shapes it, with non-stock waves, damage, burn and Dur. */
static char const rfb_abilities[] =
    "ID;PWXL;N;E\nB;X16;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cast1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"DataE1\"\n"
    "C;X13;K\"DataF1\"\nC;X14;K\"EfctID1\"\nC;X15;K\"BuffID1\"\nC;X16;K\"Rng1\"\n"
    "C;X1;Y2;K\"ANrf\"\nC;X2;K\"ANrf\"\nC;X3;K\"_\"\nC;X4;K1\nC;X5;K2\nC;X6;K2\n"
    "C;X7;K200\nC;X8;K4\nC;X9;K20\nC;X10;K6\nC;X11;K0.5\nC;X12;K7\nC;X13;K125\n"
    "C;X14;K\"XErf\"\nC;X15;K\"BNrd,BNrf\"\nC;X16;K800\n"
    "E\n";
static UnitAbilities_t const rfb_caster_abilities = { .abilList = "ANrf" };
static UnitBalance_t rfb_still; /* the Footman's row without regeneration, so each loss reads whole */

typedef struct { uint32_t at; float loss; bool bnrd, bnrf; } rfbFrame_t;

/* Casts ANrf from the origin on an enemy Footman 300 away and records, per frame, its loss and its two buffs. */
static void rfb_run(rfbFrame_t *frames) {
    slkTestData_t *rows = parse_slk_string(rfb_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *foe;
    reset_entities(); setup_test_world(); level.time = RFB_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), i ? 300.0f : 0.0f, 0);
        ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = i; ent->targtype = TARG_GROUND;
        ent->health.value = ent->health.max_value = 1000;
        ent->mana.value = ent->mana.max_value = 1000;
        ent->stand = unit_stand; unit_stand(ent);
        i ? (foe = ent) : (caster = ent);
    }
    caster->data.UnitAbilities = &rfb_caster_abilities;
    foe->unit_state->armor_value = 0.0f;
    rfb_still = *foe->data.UnitBalance, rfb_still.healthRegen = 0.0f, foe->data.UnitBalance = &rfb_still;
    T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey("ANrf"), &foe->s.origin2));
    FOR_LOOP(i, RFB_FRAMES) {
        float const before = foe->health.value;
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        frames[i] = MAKE(rfbFrame_t, .at = G_Time() - RFB_START, .loss = before - foe->health.value,
                         .bnrd = unit_findstatus(foe, RFB_BNRD) != NULL, .bnrf = unit_findstatus(foe, RFB_BNRF) != NULL);
    }
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Each wave and a burn tick land together from RFB_FALL on, a second apart; the burn ticks on Dur - 1 s past the
 * last wave: waves + Dur - 1 ticks, never one burn per wave. */
TEST(wc3_rain_of_fire_burn, one_renewed_burn_and_the_fall) {
    rfbFrame_t frames[RFB_FRAMES];
    uint32_t const last = RFB_FALL + (RFB_WAVES - 1) * 1000;
    float total = 0.0f;
    rfb_run(frames);
    FOR_LOOP(i, RFB_FRAMES) {
        uint32_t const at = frames[i].at;
        bool const wave = at >= RFB_FALL && at <= last && (at - RFB_FALL) % 1000 == 0;
        bool const tick = at >= RFB_FALL && at <= last + (RFB_DUR - 1) * 1000 && (at - RFB_FALL) % 1000 == 0;
        T_FEQ(frames[i].loss, (wave ? RFB_HIT : 0.0f) + (tick ? RFB_BURN : 0.0f), 0.001f);
        total += frames[i].loss;
    }
    T_FEQ(total, RFB_WAVES * RFB_HIT + (RFB_WAVES + RFB_DUR - 1) * RFB_BURN, 0.01f);
}

/* BNrd from the first wave until Dur after the last; BNrf until one interval after it. */
TEST(wc3_rain_of_fire_burn, buffs_follow_the_last_wave) {
    rfbFrame_t frames[RFB_FRAMES];
    uint32_t const last = RFB_FALL + (RFB_WAVES - 1) * 1000;
    rfb_run(frames);
    FOR_LOOP(i, RFB_FRAMES) {
        uint32_t const at = frames[i].at;
        T_EQ(frames[i].bnrd, at >= RFB_FALL && at < last + RFB_DUR * 1000);
        T_EQ(frames[i].bnrf, at >= RFB_FALL && at < last + 1000);
    }
}

#endif
