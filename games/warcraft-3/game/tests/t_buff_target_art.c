#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* Issue #604: 1.29.2 shows a buff's TargetArt at its Targetattach while the buff lasts, whichever ability applied
 * it. BOeq (Earthquake's slow) has no code of its own that draws it; its section in the fixture's
 * OrcAbilityFunc.txt names the model at chest. */
#define TA_BOEQ MAKEFOURCC('B','O','e','q') // rawcode; Earthquake's slow, art only from its section
#define TA_BOSF MAKEFOURCC('B','O','s','f') // rawcode; Feral Spirit's timed life, EffectArt only
#define TA_BNSI MAKEFOURCC('B','N','s','i') // rawcode; Silence, whose producer also asks for its art
#define TA_ANCH MAKEFOURCC('A','N','c','h') // rawcode; Charm, an ability whose section names TargetArt

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Charm's ability row: an ability rawcode used as a status is no buff, though its section names TargetArt. */
static char const buff_art_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y2;X1;K\"ANch\"\nC;Y2;X2;K\"ANch\"\nC;Y2;X3;K1\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *unit;
} buffArtFix_t;

static void buff_art_setup(buffArtFix_t *fix) {
    memset(fix, 0, sizeof(*fix));
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(buff_art_slk);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    fix->unit->svflags |= SVF_MONSTER;
    fix->unit->die = unit_die;
    fix->unit->s.radius = 32.0f;
    G_SetHealth(fix->unit, 100.0f);
}

static void buff_art_done(buffArtFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

/* Live art the status owns on this unit: tagged with the buff and following this incarnation. */
static uint32_t buff_art_count(edict_t *unit, uint32_t code, edict_t **found) {
    uint32_t count = 0;
    FILTER_EDICTS(effect, effect->status_effect_code == code && effect->goalentity == unit &&
                  effect->damage == unit->spawn_time) {
        if (found) *found = effect;
        count++;
    }
    return count;
}

TEST(wc3_buff_art, plain_buff_shows_its_target_art_at_its_attachment_until_expiry) {
    buffArtFix_t fix;
    edict_t *art = NULL;
    heroabilitystatus_t *status;
    buff_art_setup(&fix);
    T_ASSERT(unit_addtimedstatus(fix.unit, "BOeq", 1, 5.0f));
    status = unit_findstatus(fix.unit, TA_BOEQ);
    T_NOT_NULL(status);
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, &art), 1u);
    if (status) T_ASSERT(status->buff_flags & WC3_STATUS_BUFF_TARGET_ART);
    if (art) {
        T_EQ(art->s.model, G_RegisterModel("TestUI\\Models\\anim_pulse.mdx"));
        T_ASSERT(art->s.flags & EF_NAMED_ATTACHMENT);
        T_EQ(art->s.name, G_NameConfigstring("Chest"));
    }
    /* Applying it again (Earthquake does every second) keeps the same model playing instead of a new birth. */
    T_ASSERT(unit_addtimedstatus(fix.unit, "BOeq", 1, 5.0f));
    {
        edict_t *again = NULL;
        T_EQ(buff_art_count(fix.unit, TA_BOEQ, &again), 1u);
        T_ASSERT(again == art);
    }
    level.time += 5001; unit_updatestatuses(fix.unit);
    T_NULL(unit_findstatus(fix.unit, TA_BOEQ));
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, NULL), 0u);
    buff_art_done(&fix);
}

TEST(wc3_buff_art, dispel_and_death_take_the_art_away) {
    buffArtFix_t fix;
    buff_art_setup(&fix);
    T_ASSERT(unit_addtimedstatus(fix.unit, "BOeq", 1, 5.0f));
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, NULL), 1u);
    T_ASSERT(S_DispelUnitMagic(fix.unit) > 0);
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, NULL), 0u);
    T_ASSERT(unit_addtimedstatus(fix.unit, "BOeq", 1, 5.0f));
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, NULL), 1u);
    unit_die(fix.unit, NULL);
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, NULL), 0u);
    buff_art_done(&fix);
}

/* EffectArt is a buff's one-shot (a summon's expiry puff), and an ability rawcode used as a status is no buff. */
TEST(wc3_buff_art, effect_art_and_ability_statuses_show_nothing) {
    buffArtFix_t fix;
    buff_art_setup(&fix);
    T_ASSERT(unit_addtimedstatus(fix.unit, "BOsf", 1, 5.0f));
    T_ASSERT(unit_addtimedstatus(fix.unit, "ANch", 1, 5.0f));
    T_EQ(buff_art_count(fix.unit, TA_BOSF, NULL), 0u);
    T_EQ(buff_art_count(fix.unit, TA_ANCH, NULL), 0u);
    buff_art_done(&fix);
}

/* A producer that still asks for the art itself gets the status's one model, not a second. */
TEST(wc3_buff_art, producer_asking_for_the_art_gets_no_second_copy) {
    buffArtFix_t fix;
    heroabilitystatus_t *status;
    buff_art_setup(&fix);
    status = S_SpellApplyTimedStatus(fix.unit, "BNsi", 1, 5.0f);
    T_NOT_NULL(status);
    if (status) unit_status_enabletargetart(fix.unit, status, "overhead");
    T_EQ(buff_art_count(fix.unit, TA_BNSI, NULL), 1u);
    buff_art_done(&fix);
}

TEST(wc3_save, buff_target_art_round_trips_and_leaves_with_its_buff) {
    cstring_t filename = Test_TempPath("buff-target-art.bin");
    buffArtFix_t fix;
    buff_art_setup(&fix);
    T_ASSERT(unit_addtimedstatus(fix.unit, "BOeq", 1, 5.0f));
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, NULL), 1u);
    level.time += 5001; unit_updatestatuses(fix.unit);
    T_EQ(buff_art_count(fix.unit, TA_BOEQ, NULL), 0u);
    remove(filename);
    buff_art_done(&fix);
}

#endif
