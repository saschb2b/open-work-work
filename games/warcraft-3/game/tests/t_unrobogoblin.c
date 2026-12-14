#ifdef BZ_TESTS

/* unrobogoblin is a cast (issue #2023). Retail 1.29.2 (tools/parity/probes/hero-morphs.j, row robo): a Robo-Goblin
 * ordered unrobogoblin by script took the order, fired CHANNEL, CAST and EFFECT at once, paid Cost1 (25), and turned
 * back into the Tinker at the end of the Dur 1.5 hold with FINISH and ENDCAST, as the way out does. The engine refused
 * the order. */

#include "t_utils.h"

#define URG_HOLD_FRAMES 15 // frames; Robo-Goblin's Dur 1.5 s

static char const urg_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"UnitID1\"\n"
    "C;X1;Y2;K\"ANrg\"\nC;X2;K\"ANrg\"\nC;X3;K1\nC;X4;K25\nC;X5;K1\nC;X6;K1.5\nC;X7;K0\nC;X8;K\"Ntin\"\nC;X9;K\"Nrob\"\nE\n";
static char const urg_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Ntin\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Nrob\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const urg_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\n"
    "C;Y2;X1;K\"Ntin\"\nC;Y2;X2;K700\nC;Y2;X3;K500\nC;Y3;X1;K\"Nrob\"\nC;Y3;X2;K700\nC;Y3;X3;K500\nE\n";
static char const urg_profile[] = "[ANrg]\nOrder=robogoblin\nUnorder=unrobogoblin\n";
#define URG_TABLES 3 // the SLK tables Robo-Goblin reads
static char const *const urg_tables[URG_TABLES] = { "AbilityData", "UnitUI", "UnitBalance" };

static void urg_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* The `type` events the caster fired since queue index `from`. */
static uint32_t urg_count(edict_t const *caster, uint32_t from, EVENTTYPE type) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->edict == caster && evt->type == type;
    }
    return n;
}

TEST(wc3_unrobogoblin, the_way_back_is_a_cast_that_pays_and_holds_its_dur) {
    char const *const texts[URG_TABLES] = { urg_abilities, urg_unit_ui, urg_unit_balance };
    slkTestData_t *rows[URG_TABLES], *old[URG_TABLES];
    uint32_t from;
    edict_t *tinker;
    float mana;

    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, URG_TABLES) rows[i] = parse_slk_string(texts[i]), old[i] = G_SetSLKRows(urg_tables[i], rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(urg_profile));
    tinker = alloc_test_unit(MAKEFOURCC('N','t','i','n'), 0, 0);
    tinker->spawn_time = G_Time(); tinker->svflags |= SVF_MONSTER; tinker->s.player = 0; tinker->targtype = TARG_GROUND;
    tinker->stand = unit_stand; tinker->die = unit_die; unit_stand(tinker);
    tinker->health.value = tinker->health.max_value = 700;
    tinker->mana.value = tinker->mana.max_value = 500;
    tinker->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','r','g'), .level = 1);
    T_ASSERT(unit_issueimmediateorder(tinker, "robogoblin"));
    urg_run(URG_HOLD_FRAMES + 2);
    T_EQ(tinker->class_id, MAKEFOURCC('N','r','o','b'));
    T_EQ(G_GetCurrentOrderId(tinker), 0u); /* the cast is over: 1.29.2 reads no order a second later */

    from = level.events.write, mana = tinker->mana.value;
    T_ASSERT(unit_issueimmediateorder(tinker, "unrobogoblin"));
    T_EQ(urg_count(tinker, from, EVENT_PLAYER_UNIT_SPELL_EFFECT), 1u);
    T_FEQ(tinker->mana.value, mana - 25.0f, 0.5f); /* Cost1 paid */
    T_EQ(G_GetCurrentOrderId(tinker), G_OrderId("unrobogoblin"));
    urg_run(URG_HOLD_FRAMES - 1);
    T_EQ(tinker->class_id, MAKEFOURCC('N','r','o','b')); /* still robot through the hold */
    urg_run(1);
    T_EQ(tinker->class_id, MAKEFOURCC('N','t','i','n'));
    T_EQ(urg_count(tinker, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST), 1u);
    urg_run(2);
    T_EQ(G_GetCurrentOrderId(tinker), 0u); /* as after the way out (hero-morphs.j, t=216) */

    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, URG_TABLES) G_SetSLKRows(urg_tables[i], old[i]), free_slk_rows(rows[i]);
}

#endif
