#ifdef BZ_TESTS

/* A morph takes effect at its order and holds it for its Dur (issues #1382, #1383). Retail 1.29.2 (build/retail/morph.j,
 * heroprobe.py nightelf and neutral): Metamorphosis, Robo-Goblin, Chemical Rage and Bear Form fired CHANNEL, CAST and
 * EFFECT at the order, the caster's castpt skipped, kept the spell's order as the current order, and ended the cast
 * 1.5, 1.5, 0.35 and 1.45 s later, each its row's Dur, with FINISH and ENDCAST (Chemical Rage with ENDCAST alone); then
 * the order was over. A move ordered 0.2 s in waited for that end. The engine waited the castpt (0.6 s for the Tinker),
 * then ended Robo-Goblin, Chemical Rage and Bear Form at the effect, and Metamorphosis at once as an instant spell. */

#include "t_utils.h"

#define MCH_START 1000u // milliseconds; level.time when every test orders
#define MCH_POINT 0.6f // seconds; the caster's castpt, the Tinker's, which retail skipped
#define MCH_SWING 0.8f // seconds; the caster's castbsw, which retail did not hold

/* The four morphs as 1.29.2's AbilityData.slk has them: cost, cooldown, Dur, Hero Dur, normal and morphed form. */
static char const mch_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"UnitID1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AEme\"\nC;X2;K\"AEme\"\nC;X3;K1\nC;X4;K150\nC;X5;K180\nC;X6;K1.5\nC;X7;K60\nC;X8;K\"Edem\"\n"
    "C;X9;K\"Edmm\"\nC;X10;K\"BEme\"\n"
    "C;X1;Y3;K\"ANrg\"\nC;X2;K\"ANrg\"\nC;X3;K1\nC;X4;K25\nC;X5;K1\nC;X6;K1.5\nC;X7;K0\nC;X8;K\"Ntin\"\nC;X9;K\"Nrob\"\n"
    "C;X1;Y4;K\"ANcr\"\nC;X2;K\"ANcr\"\nC;X3;K1\nC;X4;K25\nC;X5;K30\nC;X6;K0.35\nC;X7;K15\nC;X8;K\"Nalc\"\n"
    "C;X9;K\"Nalm\"\nC;X10;K\"BNcr\"\n"
    "C;X1;Y5;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K25\nC;X5;K0\nC;X6;K1.45\nC;X7;K0\nC;X8;K\"edoc\"\nC;X9;K\"edcm\"\n"
    "E\n";
/* Both forms of each, with a model the fixture MPQ carries, so a form can be taken. */
static char const mch_unit_ui[] =
    "ID;PWXL;N;EBB;Y9;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"Ntin\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"Nrob\"\nC;Y5;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y6;X1;K\"Nalc\"\nC;Y6;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y7;X1;K\"Nalm\"\nC;Y7;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y8;X1;K\"edoc\"\nC;Y8;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y9;X1;K\"edcm\"\nC;Y9;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const mch_unit_data[] =
    "ID;PWXL;N;EBB;Y9;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
    "C;Y4;X1;K\"Ntin\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\n"
    "C;Y5;X1;K\"Nrob\"\nC;Y5;X2;K\"ground\"\nC;Y5;X3;K\"foot\"\n"
    "C;Y6;X1;K\"Nalc\"\nC;Y6;X2;K\"ground\"\nC;Y6;X3;K\"foot\"\n"
    "C;Y7;X1;K\"Nalm\"\nC;Y7;X2;K\"ground\"\nC;Y7;X3;K\"foot\"\n"
    "C;Y8;X1;K\"edoc\"\nC;Y8;X2;K\"ground\"\nC;Y8;X3;K\"foot\"\n"
    "C;Y9;X1;K\"edcm\"\nC;Y9;X2;K\"ground\"\nC;Y9;X3;K\"foot\"\nE\n";
static char const mch_unit_balance[] =
    "ID;PWXL;N;EBB;Y9;X2\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K700\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K700\n"
    "C;Y4;X1;K\"Ntin\"\nC;Y4;X2;K700\n"
    "C;Y5;X1;K\"Nrob\"\nC;Y5;X2;K700\n"
    "C;Y6;X1;K\"Nalc\"\nC;Y6;X2;K700\n"
    "C;Y7;X1;K\"Nalm\"\nC;Y7;X2;K700\n"
    "C;Y8;X1;K\"edoc\"\nC;Y8;X2;K700\n"
    "C;Y9;X1;K\"edcm\"\nC;Y9;X2;K700\nE\n";
static char const mch_profile[] =
    "[AEme]\nOrder=metamorphosis\n[ANrg]\nOrder=robogoblin\nUnorder=unrobogoblin\n[ANcr]\nOrder=chemicalrage\n"
    "[Abrf]\nOrder=bearform\nUnorder=unbearform\n";
static UnitAbilities_t const mch_bear = { .abilList = "Abrf" };

/* One morph: who casts it, by which order, the hold retail kept, and whether its end fired FINISH. */
typedef struct { uint32_t unit, code; cstring_t order; float hold; bool finish; } mchCase_t;

typedef struct { slkTestData_t *rows[4], *old[4]; UnitData_t data; } mchFix_t;

static void mch_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* How many of `type` the caster fired since queue index `from`. */
static uint32_t mch_count(edict_t const *caster, uint32_t from, EVENTTYPE type) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->edict == caster && evt->type == type;
    }
    return n;
}

/* The tables a morph reads, and the fixture each takes. */
static char const *const mch_tables[4] = { "AbilityData", "UnitUI", "UnitData", "UnitBalance" };

static edict_t *mch_begin(mchFix_t *fix, mchCase_t const *c) {
    char const *const texts[4] = { mch_abilities, mch_unit_ui, mch_unit_data, mch_unit_balance };
    edict_t *caster;

    reset_entities(); setup_test_world(); level.time = MCH_START;
    FOR_LOOP(i, 4) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(mch_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(mch_profile));
    caster = alloc_test_unit(c->unit, 0, 0);
    caster->spawn_time = G_Time(); caster->svflags |= SVF_MONSTER; caster->s.player = 0; caster->targtype = TARG_GROUND;
    caster->stand = unit_stand; caster->die = unit_die; unit_stand(caster);
    caster->health.value = caster->health.max_value = 700;
    caster->mana.value = caster->mana.max_value = 500;
    fix->data = *caster->data.UnitData, fix->data.castPoint = MCH_POINT, fix->data.castBackSwing = MCH_SWING;
    caster->data.UnitData = &fix->data;
    if (c->code == MAKEFOURCC('A','b','r','f')) caster->data.UnitAbilities = &mch_bear;
    else caster->unit_state->ranks[0] = MAKE(heroability_t, .code = c->code, .level = 1);
    return caster;
}

static void mch_end(mchFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 4) G_SetSLKRows(mch_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* Ordered by script from standing: EFFECT inside the order, the order current through the hold, FINISH and ENDCAST
 * (or ENDCAST alone) on the frame the hold runs out and not before, then no order. */
static void mch_cast(mchCase_t const *c) {
    mchFix_t fix;
    edict_t *caster = mch_begin(&fix, c);
    uint32_t const from = level.events.write, frames = (uint32_t)ceilf(c->hold * 1000.0f / FRAMETIME - 0.001f);

    T_ASSERT(unit_issueimmediateorder(caster, c->order));
    T_EQ(mch_count(caster, from, EVENT_PLAYER_UNIT_SPELL_EFFECT), 1u); /* no castpt waited */
    /* A Hero turns at once; a Druid keeps its type until the hold ends (#1670). */
    T_EQ(caster->class_id, c->code == MAKEFOURCC('A','b','r','f') ? c->unit : S_SpellUnitId(c->code, 1));
    T_EQ(G_GetCurrentOrderId(caster), G_OrderId(c->order));
    mch_run(frames - 1);
    T_EQ(mch_count(caster, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST), 0u);
    T_EQ(G_GetCurrentOrderId(caster), G_OrderId(c->order));
    T_ASSERT(S_SpellIsCasting(caster));
    mch_run(1);
    T_EQ(mch_count(caster, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST), 1u);
    T_EQ(mch_count(caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH), c->finish ? 1u : 0u);
    T_EQ(G_GetCurrentOrderId(caster), 0u);
    T_ASSERT(!S_SpellIsCasting(caster));
    T_EQ(caster->class_id, S_SpellUnitId(c->code, 1));
    mch_end(&fix);
}

TEST(wc3_morph_cast_hold, metamorphosis_holds_its_dur) {
    mch_cast(&(mchCase_t){ MAKEFOURCC('E','d','e','m'), MAKEFOURCC('A','E','m','e'), "metamorphosis", 1.5f, true });
}
TEST(wc3_morph_cast_hold, robo_goblin_holds_its_dur) {
    mch_cast(&(mchCase_t){ MAKEFOURCC('N','t','i','n'), MAKEFOURCC('A','N','r','g'), "robogoblin", 1.5f, true });
}
TEST(wc3_morph_cast_hold, chemical_rage_holds_its_dur_and_ends_without_finish) {
    mch_cast(&(mchCase_t){ MAKEFOURCC('N','a','l','c'), MAKEFOURCC('A','N','c','r'), "chemicalrage", 0.35f, false });
}
TEST(wc3_morph_cast_hold, bear_form_holds_its_dur) {
    mch_cast(&(mchCase_t){ MAKEFOURCC('e','d','o','c'), MAKEFOURCC('A','b','r','f'), "bearform", 1.45f, true });
}

#endif
