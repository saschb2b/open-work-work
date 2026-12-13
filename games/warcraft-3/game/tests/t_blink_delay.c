#ifdef BZ_TESTS

/* Blink's cast point is its own Dur1, not its caster's castpt (issue #620). Measured in 1.29.2 with JASS probe maps
 * (docs/games/warcraft-3/spell-cast-phases.md#blink): a Warden (castpt 0.5, castbsw 0.83) facing the point fired
 * SPELL_EFFECT and stood at the point 0.336 s after the order, AEbl's Dur1 of 0.33; one facing away turned first and
 * blinked 0.336 s after her SPELL_CHANNEL; a map's Blink with Dur1 0.8 blinked 0.805 s after it. FINISH came the
 * Warden's castbsw after the blink in all three. The engine waited the Warden's 0.5 s. Each test casts through the
 * shared cast entry and runs whole simulation frames through G_RunEntities. */

#include "test.h"
#include "../skills/s_skills.h"

#define SBD(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SBD_BLINK SBD('A', 'E', 'b', 'l')
#define SBD_SLOW SBD('A', '0', 'B', 'L') /* the map's Blink, its Dur1 set to 0.8 */
#define SBD_X 256.0f // world x; the caster's place, inside the test world
#define SBD_Y 192.0f // world y; the caster's row and the point's
#define SBD_FAR 200.0f // world units; how far east the point is, inside Blink's 1000 range
#define SBD_POINT 0.5f // seconds; the caster's castpt, the Warden's in UnitWeapons
#define SBD_SWING 0.83f // seconds; the caster's castbsw, the Warden's
#define SBD_DUR 0.33f // seconds; AEbl's Dur1 in 1.29.2's AbilityData, its blink delay
#define SBD_SLOW_DUR 0.8f // seconds; the map's Blink's Dur1, as the probe map set it
#define SBD_LIMIT 30 // frames; the bound of every wait loop, above the 9 the slow Blink needs

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Blink as 1.29.2's AbilityData has it (DataA 1000, the most it carries; DataB 200, the least), and a copy with
 * Dur1 0.8. */
static char const sbd_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Cost1\"\nC;X4;K\"Rng1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\n"
    "C;X1;Y2;K\"AEbl\"\nC;X2;K\"AEbl\"\nC;X3;K50\nC;X4;K99999\nC;X5;K1000\nC;X6;K200\nC;X7;K0.33\nC;X8;K0\n"
    "C;X1;Y3;K\"A0BL\"\nC;X2;K\"AEbl\"\nC;X3;K50\nC;X4;K99999\nC;X5;K1000\nC;X6;K200\nC;X7;K0.8\nC;X8;K0\n"
    "E\n";

static UnitAbilities_t const sbd_spells = { .abilList = "AEbl,A0BL" };

/* The swapped-in AbilityData and the caster's own UnitData row, with its turn rate and cast timings. */
typedef struct { slkTestData_t *rows, *old; UnitData_t data; } sbdFix_t;

/* A Warden-timed caster at SBD_X looking along `angle`, with both Blinks. */
static edict_t *sbd_begin(sbdFix_t *fix, float angle) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(sbd_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    caster = alloc_test_unit(SBD('h', 'f', 'o', 'o'), SBD_X, SBD_Y);
    caster->spawn_time = G_Time(); caster->svflags |= SVF_MONSTER; caster->targtype = TARG_GROUND;
    caster->stand = unit_stand; caster->collision = 16.0f;
    caster->health.value = caster->health.max_value = 1000.0f;
    unit_stand(caster);
    fix->data = *caster->data.UnitData;
    fix->data.turnRate = 0.5f, fix->data.castPoint = SBD_POINT, fix->data.castBackSwing = SBD_SWING;
    caster->data.UnitData = &fix->data;
    caster->unitinfo.TurnSpeed = 0.5f; /* what spawn takes from the row */
    caster->data.UnitAbilities = &sbd_spells;
    caster->mana.value = 500.0f; caster->mana.max_value = 1000;
    caster->s.angle = angle;
    return caster;
}

static void sbd_end(sbdFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void sbd_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static uint32_t sbd_frames(float seconds) { return (uint32_t)ceilf(seconds * 1000.0f / FRAMETIME - 0.001f); }

/* Frames until `caster` stands east of where it began, or SBD_LIMIT + 1 when it never does. */
static uint32_t sbd_blink_frame(edict_t const *caster) {
    FOR_LOOP(i, SBD_LIMIT) {
        sbd_run(1);
        if (caster->s.origin.x > SBD_X + 1.0f) return i + 1;
    }
    return SBD_LIMIT + 1;
}

/* The first queued event of `type` `caster` fired since `from`, or level.events.write when none. */
static uint32_t sbd_event(edict_t const *caster, EVENTTYPE type, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == caster) return i;
    return level.events.write;
}

/* Facing the point, Blink takes its Dur1 (0.33 s), not the Warden's 0.5 s castpt, then she holds her backswing. */
TEST(wc3_blink_delay, blink_waits_its_own_dur1) {
    sbdFix_t fix;
    edict_t *caster = sbd_begin(&fix, 0.0f);
    vec2_t const at = { SBD_X + SBD_FAR, SBD_Y };
    uint32_t const from = level.events.write;

    T_ASSERT(S_CastPointTargetSpell(caster, SBD_BLINK, &at));
    T_EQ(sbd_blink_frame(caster), sbd_frames(SBD_DUR));
    T_FEQ(caster->s.origin.x, SBD_X + SBD_FAR, 1.0f);
    T_EQ(sbd_event(caster, EVENT_PLAYER_UNIT_SPELL_FINISH, from), level.events.write);
    sbd_run(sbd_frames(SBD_SWING) - 1);
    T_EQ(sbd_event(caster, EVENT_PLAYER_UNIT_SPELL_FINISH, from), level.events.write);
    sbd_run(1);
    T_ASSERT(sbd_event(caster, EVENT_PLAYER_UNIT_SPELL_FINISH, from) < level.events.write);
    sbd_end(&fix);
}

/* The delay is the row's: a map's Blink with Dur1 0.8 waits 0.8 s. */
TEST(wc3_blink_delay, a_maps_blink_waits_its_dur1) {
    sbdFix_t fix;
    edict_t *caster = sbd_begin(&fix, 0.0f);
    vec2_t const at = { SBD_X + SBD_FAR, SBD_Y };

    T_ASSERT(S_CastPointTargetSpell(caster, SBD_SLOW, &at));
    T_EQ(sbd_blink_frame(caster), sbd_frames(SBD_SLOW_DUR));
    sbd_end(&fix);
}

/* Facing away, she turns first; Dur1 counts from the cast's start, its SPELL_CHANNEL, as 1.29.2's does. */
TEST(wc3_blink_delay, a_turned_blink_waits_dur1_after_its_channel) {
    sbdFix_t fix;
    edict_t *caster = sbd_begin(&fix, (float)M_PI);
    vec2_t const at = { SBD_X + SBD_FAR, SBD_Y };
    uint32_t const from = level.events.write;
    uint32_t frames = 0;

    T_ASSERT(S_CastPointTargetSpell(caster, SBD_BLINK, &at));
    while (sbd_event(caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from) == level.events.write && frames < SBD_LIMIT)
        sbd_run(1), frames++;
    T_ASSERT(frames > 0 && frames < SBD_LIMIT);
    T_EQ(sbd_blink_frame(caster), sbd_frames(SBD_DUR));
    sbd_end(&fix);
}

#endif
