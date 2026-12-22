#ifdef BZ_TESTS

/* A script cannot order the spells that pick their own corpse (issue #656). Measured in 1.29.2 with JASS probe maps
 * (docs/games/warcraft-3/raise-dead.md#script-orders): IssueImmediateOrder(necro, "raisedead") and its ById form
 * return false with a corpse in reach, autocast on or off, and IssueTargetOrder and IssuePointOrder do too, the
 * corpse given as the target; so do "carrionscarabs" and a hurt Ghoul's "cannibalize". Nothing is cast: no event
 * fires, no corpse is eaten. The command card's button still raises. The engine cast all of them through the order
 * natives. Each test orders through the natives' entry points (G_Issue*OrderById) and runs whole simulation frames
 * through G_RunEntities. UnitUseItem of a Rod of Necromancy is issue #710. */

#include "test.h"
#include "../skills/s_skills.h"

#define RDO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define RDO_RAISE RDO('A', 'r', 'a', 'i')
#define RDO_EAT RDO('A', 'c', 'a', 'n')
#define RDO_X 256.0f // world x; the caster's place, inside the test world
#define RDO_Y 192.0f // world y; caster and corpse share it
#define RDO_GAP 150.0f // world units; the corpse east of the caster, inside both spells' reach
#define RDO_FRAMES 30 // frames; walk-in, cast point and backswing of one cast with room to spare

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Raise Dead, Cannibalize and Carrion Beetles as 1.29.2's AbilityData has them where the casts read them. */
static char const rdo_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"Dur1\"\nC;X11;K\"Cost1\"\nC;X12;K\"DataE1\"\n"
    "C;X1;Y2;K\"Arai\"\nC;X2;K\"Arai\"\nC;X3;K1\nC;X4;K\"dead\"\nC;X5;K600\nC;X6;K900\nC;X7;K1\nC;X8;K0\n"
    "C;X9;K\"uske\"\nC;X10;K40\nC;X11;K75\n"
    "C;X1;Y3;K\"Acan\"\nC;X2;K\"Acan\"\nC;X3;K1\nC;X4;K\"ground,dead,organic\"\nC;X6;K0\nC;X7;K10\nC;X8;K800\n"
    "C;X9;K\"-\"\nC;X10;K33\nC;X11;K0\n"
    "C;X1;Y4;K\"AUcb\"\nC;X2;K\"AUcb\"\nC;X3;K1\nC;X4;K\"dead\"\nC;X5;K900\nC;X6;K900\nC;X7;K1\nC;X8;K0\n"
    "C;X9;K\"hpea\"\nC;X10;K0\nC;X11;K30\nC;X12;K5\n"
    "E\n";

/* The profile lines 1.29.2's UndeadAbilityFunc.txt gives them. */
static char const rdo_profile[] =
    "[Arai]\nOrder=raisedead\nOrderon=raisedeadon\nOrderoff=raisedeadoff\n"
    "[Acan]\nOrder=cannibalize\n"
    "[AUcb]\nOrder=carrionscarabs\nOrderon=carrionscarabson\nOrderoff=carrionscarabsoff\n";

static UnitAbilities_t const rdo_spells = { .abilList = "Arai,Acan,AUcb" };
static UnitData_t const rdo_flesh = { .deathType = 3 };

/* The swapped-in AbilityData and the caster's own UnitWeapons row, whose acquire bounds the corpse search. */
typedef struct { slkTestData_t *rows, *old; UnitWeapons_t weapons; } rdoFix_t;

/* A Necromancer at RDO_X with Raise Dead and Cannibalize, hurt and with the mana for both, and an enemy's flesh
 * corpse RDO_GAP east of it. */
static edict_t *rdo_begin(rdoFix_t *fix, edict_t **corpse) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(rdo_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(rdo_profile));
    caster = alloc_test_unit(RDO('u', 'n', 'e', 'c'), RDO_X, RDO_Y);
    caster->spawn_time = G_Time(); caster->s.player = 0; caster->svflags |= SVF_MONSTER; caster->targtype = TARG_GROUND;
    caster->stand = unit_stand; caster->collision = 16.0f;
    caster->health.max_value = 500.0f; caster->health.value = 100.0f;
    caster->mana.value = caster->mana.max_value = 200.0f;
    caster->data.UnitAbilities = &rdo_spells;
    fix->weapons = caster->data.UnitWeapons ? *caster->data.UnitWeapons : (UnitWeapons_t){ 0 };
    fix->weapons.acquisitionRange = 600.0f; /* unec's UnitWeapons acquire in 1.29.2 */
    caster->data.UnitWeapons = &fix->weapons;
    caster->runtime.acquisition_range = 600.0f;
    unit_stand(caster);
    *corpse = alloc_test_unit(RDO('h', 'f', 'o', 'o'), RDO_X + RDO_GAP, RDO_Y);
    (*corpse)->s.player = 1; (*corpse)->collision = 31.0f; (*corpse)->targtype = TARG_GROUND;
    (*corpse)->data.UnitData = &rdo_flesh;
    (*corpse)->health.value = 0.0f; (*corpse)->health.max_value = 100.0f;
    (*corpse)->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
    return caster;
}

static void rdo_end(rdoFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void rdo_run(void) {
    FOR_LOOP(i, RDO_FRAMES) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* raisedead from a script is refused in every order form, and the corpse stays. */
TEST(wc3_raise_dead_order, a_scripts_raisedead_order_is_refused) {
    rdoFix_t fix;
    edict_t *corpse, *caster = rdo_begin(&fix, &corpse);
    uint32_t const id = G_StringOrderId("raisedead");
    T_ASSERT(id == 852197);
    T_ASSERT(!G_IssueImmediateOrderById(caster, id));
    T_ASSERT(!G_IssueTargetOrderById(caster, id, corpse));
    T_ASSERT(!G_IssuePointOrderById(caster, id, &corpse->s.origin2));
    rdo_run();
    T_ASSERT(corpse->inuse);
    T_FEQ(caster->mana.value, 200.0f, 0.01f);
    rdo_end(&fix);
}

/* So is cannibalize, with a corpse in reach and the caster hurt. */
TEST(wc3_raise_dead_order, a_scripts_cannibalize_order_is_refused) {
    rdoFix_t fix;
    edict_t *corpse, *caster = rdo_begin(&fix, &corpse);
    T_ASSERT(!G_IssueImmediateOrderById(caster, G_StringOrderId("cannibalize")));
    T_ASSERT(!G_IssueTargetOrderById(caster, G_StringOrderId("cannibalize"), corpse));
    rdo_run();
    T_ASSERT(corpse->inuse);
    T_FEQ(caster->health.value, 100.0f, 0.01f);
    rdo_end(&fix);
}

/* So is carrionscarabs, without a target and on the corpse. */
TEST(wc3_raise_dead_order, a_scripts_carrionscarabs_order_is_refused) {
    rdoFix_t fix;
    edict_t *corpse, *caster = rdo_begin(&fix, &corpse);
    uint32_t const id = G_StringOrderId("carrionscarabs");
    T_ASSERT(id);
    T_ASSERT(!G_IssueImmediateOrderById(caster, id));
    T_ASSERT(!G_IssueTargetOrderById(caster, id, corpse));
    rdo_run();
    T_ASSERT(corpse->inuse);
    T_FEQ(caster->mana.value, 200.0f, 0.01f);
    rdo_end(&fix);
}

/* The command card's Raise Dead button still raises the corpse. */
TEST(wc3_raise_dead_order, the_command_card_still_raises) {
    rdoFix_t fix;
    edict_t *corpse, *caster = rdo_begin(&fix, &corpse), *clent = &g_edicts[0];
    clent->client = &game.clients[0]; clent->inuse = true;
    clent->client->connected = true; clent->client->ps.number = 0;
    clent->client->menu.ability_code = RDO_RAISE;
    G_SelectEntity(clent->client, caster);
    S_AbilityCommand(clent, S_AbilityItem(RDO_RAISE).ability);
    rdo_run();
    T_ASSERT(!corpse->inuse);
    T_FEQ(caster->mana.value, 125.0f, 0.01f);
    rdo_end(&fix);
}

/* Whom the player's spell events queued since `from` name, one letter each in their order: c the corpse, u the
 * caster, - nobody. */
static cstring_t rdo_named(uint32_t from, edict_t const *caster, edict_t const *corpse) {
    static EVENTTYPE const types[] = {
        EVENT_PLAYER_UNIT_SPELL_CHANNEL, EVENT_PLAYER_UNIT_SPELL_CAST, EVENT_PLAYER_UNIT_SPELL_EFFECT,
        EVENT_PLAYER_UNIT_SPELL_FINISH, EVENT_PLAYER_UNIT_SPELL_ENDCAST,
    };
    static char told[16];
    uint32_t n = 0;
    for (uint32_t e = from; e < level.events.write && n + 1 < sizeof(told); e++) {
        gameEvent_t const *event = G_QueuedEvent(e);
        FOR_LOOP(i, sizeof(types) / sizeof(types[0])) {
            if (event->type != types[i]) continue;
            T_ASSERT(!event->has_point);
            told[n++] = event->source == corpse ? 'c' : event->source == caster ? 'u' : '-';
        }
    }
    told[n] = '\0';
    return told;
}

/* #3292: a script's "instant" casts Raise Dead in 1.29.2, and CHANNEL, CAST and EFFECT name the corpse, FINISH and
 * ENDCAST nobody (tools/parity/probes/corpse-targets.j). Ours refused the order and named the caster on all five. */
TEST(wc3_raise_dead_order, instant_raises_and_its_events_name_the_corpse) {
    rdoFix_t fix;
    edict_t *corpse, *caster = rdo_begin(&fix, &corpse);
    uint32_t const from = level.events.write;
    fix.weapons.castPoint = 0.5f; /* unec's; a cast that ends inside its order ends the order */
    T_EQ(G_StringOrderId("instant"), 852200);
    T_ASSERT(G_IssueImmediateOrderById(caster, 852200));
    T_EQ(G_GetCurrentOrderId(caster), 852200);
    rdo_run();
    T_ASSERT(!corpse->inuse);
    T_STREQ(rdo_named(from, caster, corpse), "ccc--");
    rdo_end(&fix);
}

/* Cannibalize does the same, and a stopped one's ENDCAST names nobody either. Beside its corpse it begins after the
 * order (spell-target-self.j, case 46); ours cast inside it. */
TEST(wc3_raise_dead_order, cannibalize_begins_after_its_order_and_names_the_corpse) {
    rdoFix_t fix;
    edict_t *corpse, *caster = rdo_begin(&fix, &corpse), *clent = &g_edicts[0];
    uint32_t const from = level.events.write;
    corpse->s.origin2.x = RDO_X + 40.0f; /* in contact */
    gi.LinkEntity(corpse);
    clent->client = &game.clients[0]; clent->inuse = true;
    clent->client->connected = true; clent->client->ps.number = 0;
    clent->client->menu.ability_code = RDO_EAT;
    G_SelectEntity(clent->client, caster);
    S_AbilityCommand(clent, S_AbilityItem(RDO_EAT).ability);
    T_STREQ(rdo_named(from, caster, corpse), "");
    rdo_run();
    T_STREQ(rdo_named(from, caster, corpse), "ccc");
    T_ASSERT(caster->health.value > 100.0f);
    unit_issueimmediateorder(caster, "stop");
    rdo_run();
    T_STREQ(rdo_named(from, caster, corpse), "ccc-");
    rdo_end(&fix);
}

#endif
