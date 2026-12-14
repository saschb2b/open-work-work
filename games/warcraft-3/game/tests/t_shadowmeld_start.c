#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* When Shadowmeld hides (#1688), probe unit-shadowmeld.j in 1.29.2: an Archer made standing at night reads invisible
 * at once; Archers standing at nightfall, or stopping after a walk, fade in over Shm1; a hidden Archer ordered to
 * stop, hold position or Hide stays hidden, and one ordered to walk shows at once. */

#define SMS_ASHM MAKEFOURCC('A', 's', 'h', 'm') // Shadow Meld
#define SMS_FADE_MS 1200 // ms; the fixture's Shm1 (DataA) 1.2, not stock 1.5

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const sms_slk[] =
    "ID;PWXL;N;E14;Y2;X4\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"Ashm\"\nC;Y2;X2;K\"Ashm\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"1.2\"\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *unit;
} smsFix_t;

/* An Archer of player 0 standing at the origin, made at the given hour; player 1 watches. */
static void sms_setup(smsFix_t *fix, float hour) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(sms_slk); fix->old = G_SetSLKRows("AbilityData", fix->rows);
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    fix->unit = alloc_test_unit(MAKEFOURCC('e', 'a', 'r', 'c'), 0, 0);
    fix->unit->s.player = 0;
    fix->unit->svflags |= SVF_MONSTER;
    fix->unit->targtype = TARG_GROUND;
    fix->unit->movetype = MOVETYPE_STEP;
    fix->unit->collision = 16.0f;
    fix->unit->health.value = fix->unit->health.max_value = 300;
    fix->unit->unit_state->overrides.added[0] = SMS_ASHM;
    ARRAY_COUNT(fix->unit->unit_state->overrides.added) = 1;
    fix->unit->stand = unit_stand;
    unit_stand(fix->unit);
}

static void sms_done(smsFix_t *fix) { G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows); }

static void sms_tick(smsFix_t *fix, uint32_t ms) { level.time += ms; S_RunAbilityUpdates(fix->unit); }

static bool sms_hidden(smsFix_t *fix) { return S_UnitIsInvisibleToPlayer(fix->unit, 1); }

/* An Archer standing at nightfall: hidden once the fade has run. */
static void sms_hide_at_nightfall(smsFix_t *fix) {
    S_RunAbilityUpdates(fix->unit); /* its first update in daylight */
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    sms_tick(fix, 50);
    sms_tick(fix, SMS_FADE_MS);
}

TEST(wc3_shadowmeld_start, made_standing_at_night_hides_at_once) {
    smsFix_t fix;
    sms_setup(&fix, 0.0f);
    T_ASSERT(sms_hidden(&fix)); /* before its first update, as a script reads it right after CreateUnit */
    S_RunAbilityUpdates(fix.unit);
    T_ASSERT(sms_hidden(&fix));
    T_ASSERT(G_GetShadowMeld(fix.unit)->active);
    sms_done(&fix);
}

TEST(wc3_shadowmeld_start, standing_at_nightfall_still_fades) {
    smsFix_t fix;
    sms_setup(&fix, 12.0f);
    T_ASSERT(!sms_hidden(&fix));
    S_RunAbilityUpdates(fix.unit);
    T_ASSERT(!sms_hidden(&fix));
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    sms_tick(&fix, 50);
    T_ASSERT(!sms_hidden(&fix));
    sms_tick(&fix, SMS_FADE_MS - 1);
    T_ASSERT(!sms_hidden(&fix));
    sms_tick(&fix, 1);
    T_ASSERT(sms_hidden(&fix));
    sms_done(&fix);
}

TEST(wc3_shadowmeld_start, stop_hold_and_hide_keep_it_hidden) {
    smsFix_t fix;
    sms_setup(&fix, 12.0f);
    sms_hide_at_nightfall(&fix);
    T_ASSERT(sms_hidden(&fix));
    T_ASSERT(unit_issueimmediateorder(fix.unit, "stop"));
    sms_tick(&fix, 50);
    T_ASSERT(sms_hidden(&fix));
    T_ASSERT(unit_issueimmediateorder(fix.unit, "holdposition"));
    sms_tick(&fix, 50);
    T_ASSERT(sms_hidden(&fix));
    T_ASSERT(unit_issueimmediateorder(fix.unit, "ambush"));
    sms_tick(&fix, 50);
    T_ASSERT(sms_hidden(&fix));
    T_ASSERT(unit_issueimmediateorder(fix.unit, "stop"));
    sms_tick(&fix, 50);
    T_ASSERT(sms_hidden(&fix));
    sms_done(&fix);
}

TEST(wc3_shadowmeld_start, a_walk_shows_it_at_once) {
    smsFix_t fix;
    sms_setup(&fix, 12.0f);
    sms_hide_at_nightfall(&fix);
    T_ASSERT(sms_hidden(&fix));
    T_ASSERT(unit_issueorder(fix.unit, "move", &(vec2_t){ 300, 0 }));
    T_ASSERT(!sms_hidden(&fix));
    sms_done(&fix);
}

#endif
