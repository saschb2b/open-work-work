#ifdef BZ_TESTS

/* The orders of the creeps' Heal (#873). Its profile (NeutralAbilityFunc.txt) gives Anhe, Anh1 and Anh2 the Priest's
 * Order "heal", Orderon "healon" and Orderoff "healoff", but 1.29.2 binds the class to orders of its own, the order
 * table's "creepheal", "creephealon" and "creephealoff". Measured with a probe on Lost Temple (the results are in
 * docs/games/warcraft-3/autocast.md): a Forest Troll Shadow Priest issued `creephealon` as it was created and
 * `creepheal` at each wounded friend it healed; IssueImmediateOrder(u, "healoff") returned false and issued nothing, on
 * a High Priest too; "creephealoff" returned true and issued `creephealoff`. Lost Temple's own script sends "healoff"
 * to its Shadow Priests: the engine took it as the Heal's off order, switched their autocast off and published the
 * order, which the probe's triggers saw. */

#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define CH(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CH_HEAL CH('A', 'n', 'h', '1') // the Shadow Priest's Heal; its AbilityData code is Anhe
#define CH_PRIEST CH('A', 'h', 'e', 'a') // the Priest's Heal, whose orders the creeps' profile names

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The two Heals as 1.29.2's AbilityData.slk has them at rank 1. */
static char const ch_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X1;Y2;K\"Anhe\"\nC;X2;K\"Anhe\"\nC;X3;K1\nC;X4;K5\nC;X5;K15\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "C;X1;Y3;K\"Anh1\"\nC;X2;K\"Anhe\"\nC;X3;K1\nC;X4;K5\nC;X5;K15\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "C;X1;Y4;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K5\nC;X5;K25\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "E\n";

/* The profile lines as 1.29.2's NeutralAbilityFunc.txt and HumanAbilityFunc.txt have them. */
static char const ch_profile[] =
    "[Anhe]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n"
    "[Anh1]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n"
    "[Ahea]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n";

static UnitAbilities_t const ch_spells = { .abilList = "Anh1", .defaultActiveAbility = CH('A', 'n', 'h', 'e') };

typedef struct { slkTestData_t *rows, *old; edict_t *priest; } chWorld_t;

/* A Neutral Hostile Forest Troll Shadow Priest with its Heal's autocast on from birth, as G_ApplyDefaultAutocast
 * puts it. */
static chWorld_t ch_begin(void) {
    chWorld_t w = { parse_slk_string(ch_abilities), NULL, NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ch_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    w.priest = alloc_test_unit(CH('n', 'f', 's', 'p'), 0, 0);
    w.priest->svflags |= SVF_MONSTER, w.priest->die = unit_die, w.priest->stand = unit_stand;
    w.priest->targtype = TARG_GROUND;
    w.priest->health.value = w.priest->health.max_value = 300;
    w.priest->mana.value = w.priest->mana.max_value = 200;
    w.priest->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    w.priest->data.UnitAbilities = &ch_spells;
    G_ApplyDefaultAutocast(w.priest);
    return w;
}

static void ch_end(chWorld_t *w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* How many immediate issued-order events `unit` published since event `from`. */
static uint32_t ch_orders(edict_t *unit, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++)
        n += G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && G_QueuedEvent(i)->edict == unit;
    return n;
}

/* The creeps' Heal answers its class's orders, not its profile's; the Priest's Heal keeps the profile's. */
TEST(wc3_creep_heal_orders, the_creep_heal_has_its_own_orders) {
    chWorld_t w = ch_begin();
    T_STREQ(G_AbilityProfileText(CH_HEAL, "Orderoff"), "healoff"); /* the stock profile the test means */
    T_STREQ(S_AbilityOrder(w.priest, CH_HEAL), "creepheal");
    T_STREQ(S_ToggleOrder(CH_HEAL, true), "creephealon");
    T_STREQ(S_ToggleOrder(CH_HEAL, false), "creephealoff");
    T_STREQ(S_ToggleOrder(CH_PRIEST, false), "healoff");
    ch_end(&w);
}

/* Lost Temple's "healoff" is no order of the Shadow Priest's: refused, nothing issued, its Heal stays on. */
TEST(wc3_creep_heal_orders, healoff_is_refused_and_issues_nothing) {
    chWorld_t w = ch_begin();
    uint32_t const from = level.events.write;
    T_ASSERT(G_UnitAutocastIsOn(w.priest, CH_HEAL));
    T_ASSERT(!G_IssueImmediateOrderById(w.priest, G_OrderId("healoff")));
    T_EQ(ch_orders(w.priest, from), 0u);
    T_ASSERT(G_UnitAutocastIsOn(w.priest, CH_HEAL));
    ch_end(&w);
}

/* "creephealoff" is its order: taken and issued. */
TEST(wc3_creep_heal_orders, creephealoff_is_taken_and_issued) {
    chWorld_t w = ch_begin();
    uint32_t const from = level.events.write;
    T_ASSERT(G_IssueImmediateOrderById(w.priest, G_OrderId("creephealoff")));
    T_EQ(ch_orders(w.priest, from), 1u);
    T_EQ(G_GetIssuedOrderId(w.priest), G_OrderId("creephealoff"));
    ch_end(&w);
}

#endif
