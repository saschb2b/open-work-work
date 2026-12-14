#ifdef BZ_TESTS

/* Immolation's and Mana Shield's on orders are instant casts (issue #1381). 1.29.2 (build/retail/heroprobe.py
 * nightelf and neutral, the order issued by script to an idle, a walking, an attacking and a casting hero) fired
 * CHANNEL, CAST, EFFECT, FINISH and ENDCAST inside the order call, spent the cost (paid between EFFECT and FINISH)
 * and started Mana Shield's cooldown; GetUnitCurrentOrder read nothing right after the call, the walking hero
 * stopped, and the casting one's cast was cut (its ENDCAST before the toggle's events). The engine turned the toggle
 * on with no cast: no event, no cooldown, Mana Shield for free, and the order stayed current. */

#include "t_utils.h"

#define ITE(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ITE_MANA 500.0f // mana; the caster's, plenty for either toggle
#define ITE_FRAMES 10u // frames; 1 s for a walker that was not stopped to show it

/* Non-stock costs (stock: Immolation 35, Mana Shield 25) and a non-stock Mana Shield cooldown (stock 7). */
static char const ite_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"Cool1\"\nC;Y1;X9;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AEim\"\nC;Y2;X2;K\"AEim\"\nC;Y2;X3;K1\nC;Y2;X4;K40\nC;Y2;X5;K160\nC;Y2;X6;K10\nC;Y2;X7;K7\n"
    "C;Y2;X8;K0\nC;Y2;X9;K\"BEim\"\n"
    "C;Y3;X1;K\"ANms\"\nC;Y3;X2;K\"ANms\"\nC;Y3;X3;K1\nC;Y3;X4;K30\nC;Y3;X6;K1\nC;Y3;X7;K1\nC;Y3;X8;K6\n"
    "C;Y3;X9;K\"BNms\"\nE\n";
static char const ite_profile[] =
    "[AEim]\nOrder=immolation\nUnorder=unimmolation\n"
    "[ANms]\nOrder=manashieldon\nUnorder=manashieldoff\n";

static EVENTTYPE const ite_phases[] = {
    EVENT_PLAYER_UNIT_SPELL_CHANNEL, EVENT_PLAYER_UNIT_SPELL_CAST, EVENT_PLAYER_UNIT_SPELL_EFFECT,
    EVENT_PLAYER_UNIT_SPELL_FINISH, EVENT_PLAYER_UNIT_SPELL_ENDCAST,
};

typedef struct { slkTestData_t *rows, *old; } iteWorld_t;

static iteWorld_t ite_begin(void) {
    iteWorld_t w = { parse_slk_string(ite_abilities), NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ite_profile));
    return w;
}

static void ite_end(iteWorld_t *w) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* A fresh world and a living, thinking unit of player 0 that has `list`, with mana to spare. */
static edict_t *ite_caster(cstring_t list) {
    static UnitAbilities_t abilities;
    edict_t *unit;
    abilities = MAKE(UnitAbilities_t, .abilList = (char *)list);
    reset_entities(); setup_test_world(); level.time = 1000;
    unit = alloc_test_unit(ITE('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = 0;
    unit->health.value = unit->health.max_value = 500;
    unit->mana.value = unit->mana.max_value = ITE_MANA;
    unit->data.UnitAbilities = &abilities;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    G_InitUnitState(unit);
    unit_stand(unit);
    return unit;
}

static void ite_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* Orders `order` to a walking `unit` and checks the instant cast 1.29.2 made of it: the five events once each in
 * their order inside the call, the cost spent, the order over at once, the walk stopped. */
static void ite_expect(edict_t *unit, uint32_t code, cstring_t order) {
    vec2_t const far = { 2000.0f, 0.0f };
    uint32_t from, seen = 0;
    vec3_t at;
    T_ASSERT(unit_issueorder(unit, "move", &far));
    ite_run(2);
    from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(unit, order));
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *ev = G_QueuedEvent(i);
        FOR_LOOP(p, sizeof(ite_phases) / sizeof(*ite_phases))
            if (ev->type == ite_phases[p] && ev->edict == unit) {
                T_EQ(seen, p); /* each phase once, in order */
                T_EQ((uint32_t)ev->value, code);
                seen++;
            }
    }
    T_EQ(seen, 5u);
    T_EQ(unit->mana.value, ITE_MANA - S_SpellNumber(code, ABILITY_NUMBER_COST, 1));
    T_EQ(G_GetCurrentOrderId(unit), 0u);
    at = unit->s.origin;
    ite_run(ITE_FRAMES);
    T_ASSERT(fabsf(unit->s.origin.x - at.x) < 1.0f);
}

TEST(wc3_instant_toggle_events, immolation_on_is_an_instant_cast) {
    iteWorld_t w = ite_begin();
    edict_t *unit = ite_caster("AEim");
    ite_expect(unit, ITE('A','E','i','m'), "immolation");
    T_NOT_NULL(unit_findstatus(unit, ITE('B','E','i','m')));
    T_EQ(S_SpellCooldownRemaining(unit, ITE('A','E','i','m')), 0.0f);
    ite_end(&w);
}

TEST(wc3_instant_toggle_events, mana_shield_on_is_an_instant_cast_with_its_cooldown) {
    iteWorld_t w = ite_begin();
    edict_t *unit = ite_caster("ANms");
    ite_expect(unit, ITE('A','N','m','s'), "manashieldon");
    T_ASSERT(G_UnitStatusLevel(unit, ITE('B','N','m','s')));
    /* Cool1 6 s, started at the order, read ITE_FRAMES later */
    T_ASSERT(fabsf(S_SpellCooldownRemaining(unit, ITE('A','N','m','s')) - (6.0f - ITE_FRAMES * FRAMETIME / 1000.0f)) < 0.01f);
    ite_end(&w);
}

#endif
