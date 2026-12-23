#ifdef BZ_TESTS

/* A unit made with its autocast on issues that autocast's on order (#938). 1.29.2, measured on Lost Temple
 * (ai-heal-autocast.j and ai-heal-mana.j, in the AI workers' notes), each event inside CreateUnit: a Neutral Hostile
 * Forest Troll Shadow Priest issued `creephealon`, player 0's Shadow Priest `creephealon`, player 0's Priest `healon`
 * and Sorceress `slowon`; player 0's Footman and Paladin, with no autocast, issued nothing. The engine switched the
 * autocast on and issued nothing. */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define AB(a, b, c, d) MAKEFOURCC(a, b, c, d)

extern player_t *currentplayer;

/* The creeps' Heal and the Priest's as 1.29.2's AbilityData.slk has them at rank 1. */
static char const ab_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X1;Y2;K\"Anh1\"\nC;X2;K\"Anhe\"\nC;X3;K1\nC;X4;K5\nC;X5;K15\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "C;X1;Y3;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K5\nC;X5;K25\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "E\n";

/* The profile lines as 1.29.2's NeutralAbilityFunc.txt and HumanAbilityFunc.txt have them. */
static char const ab_profile[] =
    "[Anh1]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n"
    "[Ahea]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n";

static UnitAbilities_t const ab_shadow = { .abilList = "Anh1", .defaultActiveAbility = AB('A', 'n', 'h', 'e') };
static UnitAbilities_t const ab_priest = { .abilList = "Ahea", .defaultActiveAbility = AB('A', 'h', 'e', 'a') };
static UnitAbilities_t const ab_none = { .abilList = "" };

typedef struct { slkTestData_t *rows, *old; } abWorld_t;

static abWorld_t ab_begin(void) {
    abWorld_t w = { parse_slk_string(ab_abilities), NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ab_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    return w;
}

static void ab_end(abWorld_t *w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* `player`'s unit `class_id` with `spells`, made as the spawn makes it: its default autocast applied last. */
static edict_t *ab_make(uint32_t class_id, uint32_t player, UnitAbilities_t const *spells) {
    edict_t *unit = alloc_test_unit(class_id, 0, 0);
    unit->svflags |= SVF_MONSTER, unit->die = unit_die, unit->stand = unit_stand;
    unit->s.player = player;
    unit->data.UnitAbilities = spells;
    G_ApplyDefaultAutocast(unit);
    return unit;
}

/* How many immediate issued-order events `unit` published since event `from`. */
static uint32_t ab_orders(edict_t *unit, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++)
        n += G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && G_QueuedEvent(i)->edict == unit;
    return n;
}

/* A creep Shadow Priest issues `creephealon` as it is made, and has no current order for it. */
TEST(wc3_autocast_birth_order, a_creep_shadow_priest_issues_creephealon) {
    abWorld_t w = ab_begin();
    uint32_t const from = level.events.write;
    edict_t *priest = ab_make(AB('n', 'f', 's', 'p'), PLAYER_NEUTRAL_AGGRESSIVE, &ab_shadow);
    T_ASSERT(G_UnitAutocastIsOn(priest, AB('A', 'n', 'h', '1')));
    T_EQ(ab_orders(priest, from), 1u);
    T_EQ(G_GetIssuedOrderId(priest), G_OrderId("creephealon"));
    T_EQ(G_GetCurrentOrderId(priest), 0u);
    ab_end(&w);
}

/* A player's Priest issues `healon`. */
TEST(wc3_autocast_birth_order, a_players_priest_issues_healon) {
    abWorld_t w = ab_begin();
    uint32_t const from = level.events.write;
    edict_t *priest = ab_make(AB('h', 'm', 'p', 'r'), 0, &ab_priest);
    T_EQ(ab_orders(priest, from), 1u);
    T_EQ(G_GetIssuedOrderId(priest), G_OrderId("healon"));
    T_EQ(G_GetCurrentOrderId(priest), 0u);
    ab_end(&w);
}

/* A trigger that hears it reads no current order (crow-landing-autocast.j), other than at a guard's "stop" (#3334). */
TEST(wc3_autocast_birth_order, its_event_reads_no_current_order) {
    abWorld_t w = ab_begin();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(
        "globals\n  string seen = \"\"\nendglobals\n"
        "function ordered takes nothing returns nothing\n"
        "  set seen = seen + OrderId2String(GetIssuedOrderId()) + I2S(GetUnitCurrentOrder(GetTriggerUnit()))\n"
        "endfunction\n"
        "function check takes nothing returns nothing\n"
        "  call BJassAssert(seen == \"healon0\", seen)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerAddAction(t, function ordered)\n"
        "endfunction\n"));
    ab_make(AB('h', 'm', 'p', 'r'), 0, &ab_priest);
    G_RunEventsNow();
    jass_callbyname(level.vm, "check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    ab_end(&w);
}

/* A unit with no autocast issues nothing. */
TEST(wc3_autocast_birth_order, a_unit_without_an_autocast_issues_nothing) {
    abWorld_t w = ab_begin();
    uint32_t const from = level.events.write;
    edict_t *footman = ab_make(AB('h', 'f', 'o', 'o'), 0, &ab_none);
    T_EQ(ab_orders(footman, from), 0u);
    ab_end(&w);
}

#endif
