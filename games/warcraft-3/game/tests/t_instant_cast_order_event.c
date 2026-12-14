#ifdef BZ_TESTS

/* A script's no-target cast issues its order before its spell events (issue #2184). 1.29.2, measured with
 * tools/parity/probes/hero-morphs.j (row robo) and instant-cast-order.j: IssueImmediateOrder fired the issued-order
 * trigger first, then CHANNEL, CAST and EFFECT inside the call, for Robo-Goblin and its way back, Avatar, Wind Walk,
 * Divine Shield and War Stomp (whose EFFECT comes at its cast point). The engine published the order after the cast,
 * so a map that sets state in its order trigger and reads it in its cast trigger read the two the wrong way round. */

#include "t_utils.h"

#define ICO_HOLD_FRAMES 17 // frames; past Robo-Goblin's Dur 1.5 s hold, so the way back can be ordered

static char const ico_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"UnitID1\"\n"
    "C;X1;Y2;K\"ANrg\"\nC;X2;K\"ANrg\"\nC;X3;K1\nC;X4;K25\nC;X5;K1\nC;X6;K1.5\nC;X7;K0\nC;X8;K\"Ntin\"\nC;X9;K\"Nrob\"\nE\n";
static char const ico_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Ntin\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Nrob\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const ico_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\n"
    "C;Y2;X1;K\"Ntin\"\nC;Y2;X2;K700\nC;Y2;X3;K500\nC;Y3;X1;K\"Nrob\"\nC;Y3;X2;K700\nC;Y3;X3;K500\nE\n";
static char const ico_profile[] = "[ANrg]\nOrder=robogoblin\nUnorder=unrobogoblin\n";
#define ICO_TABLES 3 // the SLK tables Robo-Goblin reads
static char const *const ico_tables[ICO_TABLES] = { "AbilityData", "UnitUI", "UnitBalance" };

typedef struct { slkTestData_t *rows[ICO_TABLES], *old[ICO_TABLES]; edict_t *tinker; } icoWorld_t;

static icoWorld_t ico_begin(void) {
    char const *const texts[ICO_TABLES] = { ico_abilities, ico_unit_ui, ico_unit_balance };
    icoWorld_t w;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, ICO_TABLES) w.rows[i] = parse_slk_string(texts[i]), w.old[i] = G_SetSLKRows(ico_tables[i], w.rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(ico_profile));
    w.tinker = alloc_test_unit(MAKEFOURCC('N','t','i','n'), 0, 0);
    w.tinker->spawn_time = G_Time(); w.tinker->svflags |= SVF_MONSTER; w.tinker->s.player = 0;
    w.tinker->targtype = TARG_GROUND; w.tinker->stand = unit_stand; w.tinker->die = unit_die; unit_stand(w.tinker);
    w.tinker->health.value = w.tinker->health.max_value = 700;
    w.tinker->mana.value = w.tinker->mana.max_value = 500;
    w.tinker->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','r','g'), .level = 1);
    return w;
}

static void ico_end(icoWorld_t *w) {
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, ICO_TABLES) G_SetSLKRows(ico_tables[i], w->old[i]), free_slk_rows(w->rows[i]);
}

/* The queue index of the first `type` event of `unit` from `from` on, or UINT32_MAX for none. */
static uint32_t ico_event(edict_t const *unit, EVENTTYPE type, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == type) return i;
    return UINT32_MAX;
}

/* Orders `order` and checks both issued-order events come ahead of CHANNEL, which comes ahead of EFFECT. */
static void ico_order_first(edict_t *unit, cstring_t order) {
    uint32_t const from = level.events.write;
    uint32_t chan;
    T_ASSERT(unit_issueimmediateorder(unit, order));
    chan = ico_event(unit, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from);
    T_ASSERT(chan != UINT32_MAX);
    T_ASSERT(ico_event(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from) < chan);
    T_ASSERT(ico_event(unit, EVENT_UNIT_ISSUED_ORDER, from) < chan);
    T_ASSERT(chan < ico_event(unit, EVENT_PLAYER_UNIT_SPELL_EFFECT, from));
    T_EQ((uint32_t)G_QueuedEvent(ico_event(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from))->value, G_OrderId(order));
}

TEST(wc3_instant_cast_order_event, robogoblin_and_its_way_back_issue_their_order_first) {
    icoWorld_t w = ico_begin();
    ico_order_first(w.tinker, "robogoblin");
    FOR_LOOP(i, ICO_HOLD_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_EQ(w.tinker->class_id, MAKEFOURCC('N','r','o','b'));
    ico_order_first(w.tinker, "unrobogoblin");
    ico_end(&w);
}

/* A refused cast issues no order: the order is published once the cast is accepted, not before it is tried. */
TEST(wc3_instant_cast_order_event, a_refused_cast_issues_no_order) {
    icoWorld_t w = ico_begin();
    uint32_t const from = level.events.write;
    w.tinker->mana.value = 10.0f; /* short of Cost1 25 */
    T_ASSERT(!unit_issueimmediateorder(w.tinker, "robogoblin"));
    T_EQ(ico_event(w.tinker, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), UINT32_MAX);
    T_EQ(ico_event(w.tinker, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from), UINT32_MAX);
    ico_end(&w);
}

#endif
