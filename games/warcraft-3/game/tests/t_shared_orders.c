#ifdef BZ_TESTS
/*
 * t_shared_orders.c - two spells of one unit that answer the same order (#3128).
 *
 * The order went to the first of them in the unit's list and was refused when that one could not take it. 1.29.2
 * (tools/parity/probes/shared-orders.j, shared-orders-list.j) asks them one after the other, the ability the unit got
 * last first: the ones a script added, what a Hero learned, then the type's list from its end. An order without a target
 * is cast by every one that can, the oldest first, each with its own events, mana and cooldown.
 *
 * The AbilityData rows are 1.29.2's, without the columns these tests do not read.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define SHO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SHO_SLOW SHO('A','s','l','o')
#define SHO_CREEP_SLOW SHO('A','C','s','w')
#define SHO_SHELL SHO('A','a','m','s')        /* at anybody */
#define SHO_FRIEND_SHELL SHO('A','a','m','2') /* at friends */
#define SHO_STOMP SHO('A','w','r','s')
#define SHO_GIANT_STOMP SHO('A','w','r','g')
#define SHO_SILENCE SHO('A','N','s','i')
#define SHO_CREEP_SILENCE SHO('A','C','s','i')
#define SHO_SHIELD SHO('A','H','d','s')
#define SHO_CREEP_SHIELD SHO('A','C','d','s')
#define SHO_AVATAR SHO('A','H','a','v')
#define SHO_GARITHOS_AVATAR SHO('A','N','a','v')

static char const sho_rows[] =
    "ID;PWXL;N;E\nB;X12;Y13;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"Cool1\"\nC;X8;K\"Cost1\"\nC;X9;K\"Area1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\nC;X12;K\"DataC1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X5;K700\nC;X6;K60\nC;X7;K9\nC;X8;K50\n"
    "C;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y3;K\"ACsw\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X5;K600\nC;X6;K20\nC;X7;K8\nC;X8;K30\n"
    "C;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y4;K\"Aams\"\nC;X2;K\"Aams\"\nC;X3;K1\nC;X4;K\"air,ground,vuln,invu\"\nC;X5;K500\nC;X6;K90\nC;X7;K0\nC;X8;K50\n"
    "C;X10;K\"Bams\"\nC;X12;K0\n"
    "C;X1;Y5;K\"Aam2\"\nC;X2;K\"Aams\"\nC;X3;K1\nC;X4;K\"air,ground,vuln,invu,friend,self\"\nC;X5;K500\nC;X6;K90\nC;X7;K0\n"
    "C;X8;K75\nC;X10;K\"Bams\"\nC;X12;K300\n"
    "C;X1;Y6;K\"Awrs\"\nC;X2;K\"AOws\"\nC;X3;K1\nC;X4;K\"ground\"\nC;X5;K\"-\"\nC;X6;K3\nC;X7;K6\nC;X8;K90\nC;X9;K250\n"
    "C;X10;K\"BPSE\"\nC;X11;K25\nC;X12;K300\n"
    "C;X1;Y7;K\"Awrg\"\nC;X2;K\"AOws\"\nC;X3;K1\nC;X4;K\"ground\"\nC;X5;K\"-\"\nC;X6;K3\nC;X7;K6\nC;X8;K90\nC;X9;K250\n"
    "C;X10;K\"BPSE\"\nC;X11;K25\nC;X12;K300\n"
    "C;X1;Y8;K\"ANsi\"\nC;X2;K\"ANsi\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X5;K900\nC;X6;K16\nC;X7;K15\nC;X8;K75\n"
    "C;X9;K200\nC;X10;K\"BNsi\"\nC;X11;K8\n"
    "C;X1;Y9;K\"ACsi\"\nC;X2;K\"ANsi\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X5;K700\nC;X6;K40\nC;X7;K20\nC;X8;K75\n"
    "C;X9;K300\nC;X10;K\"BNsi\"\nC;X11;K8\n"
    "C;X1;Y10;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K\"invu,vuln\"\nC;X6;K15\nC;X7;K35\nC;X8;K25\nC;X10;K\"BHds\"\n"
    "C;X1;Y11;K\"ACds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K\"invu,vuln\"\nC;X6;K45\nC;X7;K55\nC;X8;K10\nC;X10;K\"BHds\"\n"
    "C;X1;Y12;K\"AHav\"\nC;X2;K\"AHav\"\nC;X3;K1\nC;X6;K60\nC;X7;K180\nC;X8;K150\nC;X10;K\"BHav\"\nC;X11;K5\nC;X12;K20\n"
    "C;X1;Y13;K\"ANav\"\nC;X2;K\"AHav\"\nC;X3;K1\nC;X6;K60\nC;X7;K180\nC;X8;K100\nC;X10;K\"BHav\"\nC;X11;K5\nC;X12;K20\n"
    "E\n";

static char const sho_profile[] =
    "[Aslo]\nOrder=slow\nOrderon=slowon\nOrderoff=slowoff\n[ACsw]\nOrder=slow\nOrderon=slowon\nOrderoff=slowoff\n"
    "[Aams]\nOrder=antimagicshell\n[Aam2]\nOrder=antimagicshell\n"
    "[Awrs]\nOrder=stomp\n[Awrg]\nOrder=stomp\n[ANsi]\nOrder=silence\n[ACsi]\nOrder=silence\n"
    "[AHds]\nOrder=divineshield\n[ACds]\nOrder=divineshield\n[AHav]\nOrder=avatar\n[ANav]\nOrder=avatar\n";

typedef struct {
    slkTestData_t *rows, *old;
    UnitAbilities_t list;
    UnitData_t data;
    edict_t *caster, *foe;
    uint32_t from; // the first event of the order under test
} shoWorld_t;

/* A caster of player 0 whose type lists `abilities`, and a hostile creep 200 from it. A cast takes 0.5 s to its effect
 * and 0.7 s more to its end. */
static shoWorld_t *sho_begin(cstring_t abilities) {
    static shoWorld_t w;
    static UnitWeapons_t const weapons = { .attacksEnabled = 0 };
    w = (shoWorld_t){ .rows = parse_slk_string(sho_rows), .list = { .abilList = abilities } };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(sho_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    w.caster = alloc_test_unit(SHO('h','m','p','r'), 0, 0);
    w.foe = alloc_test_unit(SHO('n','f','r','l'), 200, 0);
    FOR_LOOP(i, 2) {
        edict_t *unit = i ? w.foe : w.caster;
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
        unit->health.value = unit->health.max_value = 5000;
        unit->spawn_time = G_Time(), unit->stand = unit_stand, unit->collision = 16.0f, unit->data.UnitWeapons = &weapons;
        unit_stand(unit);
    }
    w.data = *w.caster->data.UnitData, w.data.castPoint = 0.5f, w.data.castBackSwing = 0.7f;
    w.foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    w.caster->mana.value = w.caster->mana.max_value = 500;
    w.caster->data.UnitAbilities = &w.list, w.caster->data.UnitData = &w.data;
    w.from = level.events.write;
    return &w;
}

static void sho_end(shoWorld_t *w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

static void sho_run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += FRAMETIME) level.time += FRAMETIME, level.framenum++, G_RunEntities(); }

/* The spell events since w->from as text: o for the order, then H, C, E, F, N (channel, cast, effect, finish, endcast),
 * each with the last letter of its spell. Clears the mark for the next stretch. */
static cstring_t sho_log(shoWorld_t *w) {
    static struct { EVENTTYPE type; char key; } const keys[] = {
        { EVENT_PLAYER_UNIT_ISSUED_ORDER, 'o' }, { EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, 'o' },
        { EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, 'o' }, { EVENT_PLAYER_UNIT_SPELL_CHANNEL, 'H' },
        { EVENT_PLAYER_UNIT_SPELL_CAST, 'C' }, { EVENT_PLAYER_UNIT_SPELL_EFFECT, 'E' },
        { EVENT_PLAYER_UNIT_SPELL_FINISH, 'F' }, { EVENT_PLAYER_UNIT_SPELL_ENDCAST, 'N' },
    };
    static char text[128];
    size_t n = 0;
    for (uint32_t i = w->from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        FOR_LOOP(k, sizeof(keys) / sizeof(*keys)) if (evt->type == keys[k].type && evt->edict == w->caster && n + 4 < sizeof(text)) {
            if (n) text[n++] = ' ';
            text[n++] = keys[k].key;
            if (keys[k].key != 'o') text[n++] = (char)((uint32_t)evt->value >> 24);
        }
    }
    text[n] = 0, w->from = level.events.write;
    return text;
}

/* The issue's unit: a Banshee's own shell takes friends, the one a script gave it anybody. */
TEST(wc3_shared_orders, the_second_takes_the_target_the_first_refuses) {
    shoWorld_t *w = sho_begin("Aam2");
    T_ASSERT(!unit_issuetargetorder(w->caster, "antimagicshell", w->foe));
    T_STREQ(sho_log(w), "");
    G_ActorAddSkill(w->caster, SHO_SHELL);
    T_ASSERT(unit_issuetargetorder(w->caster, "antimagicshell", w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Hs Cs Es Fs Ns");
    T_FEQ(w->caster->mana.value, 450.0f, 5.0f);
    sho_end(w);
}

TEST(wc3_shared_orders, the_older_takes_the_target_the_newest_refuses) {
    shoWorld_t *w = sho_begin("Aams");
    G_ActorAddSkill(w->caster, SHO_FRIEND_SHELL);
    T_ASSERT(unit_issuetargetorder(w->caster, "antimagicshell", w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Hs Cs Es Fs Ns");
    /* Both take a friend: the newest, for its 75 mana. */
    T_ASSERT(unit_issuetargetorder(w->caster, "antimagicshell", w->caster));
    sho_run(1500);
    T_STREQ(sho_log(w), "o H2 C2 E2 F2 N2");
    sho_end(w);
}

/* own list ACsw,Aslo: Aslo, and ACsw while that one cools down. */
TEST(wc3_shared_orders, a_types_list_is_asked_from_its_end) {
    shoWorld_t *w = sho_begin("ACsw,Aslo");
    T_ASSERT(unit_issuetargetorder(w->caster, "slow", w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Ho Co Eo Fo No");
    T_ASSERT(unit_issuetargetorder(w->caster, "slow", w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Hw Cw Ew Fw Nw");
    T_ASSERT(!unit_issuetargetorder(w->caster, "slow", w->foe)); /* both cooling down */
    T_STREQ(sho_log(w), "");
    sho_end(w);
}

TEST(wc3_shared_orders, an_added_ability_comes_before_the_types_own) {
    shoWorld_t *w = sho_begin("Aslo");
    G_ActorAddSkill(w->caster, SHO_CREEP_SLOW);
    T_ASSERT(G_IssueTargetOrderById(w->caster, G_OrderId("slow"), w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Hw Cw Ew Fw Nw");
    sho_end(w);
}

TEST(wc3_shared_orders, the_last_added_comes_first) {
    shoWorld_t *w = sho_begin("");
    G_ActorAddSkill(w->caster, SHO_CREEP_SLOW), G_ActorAddSkill(w->caster, SHO_SLOW);
    T_ASSERT(unit_issuetargetorder(w->caster, "slow", w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Ho Co Eo Fo No");
    sho_end(w);
}

/* learned AHbn, added ACbn: the added one. */
TEST(wc3_shared_orders, an_added_ability_comes_before_a_learned_one) {
    shoWorld_t *w = sho_begin("");
    G_InitUnitState(w->caster);
    w->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = SHO_SLOW, .level = 1);
    G_ActorAddSkill(w->caster, SHO_CREEP_SLOW);
    T_ASSERT(unit_issuetargetorder(w->caster, "slow", w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Hw Cw Ew Fw Nw");
    sho_end(w);
}

/* mana 60: the cheaper of the two, wherever it stands. */
TEST(wc3_shared_orders, the_one_it_can_pay_is_cast) {
    shoWorld_t *w = sho_begin("ACsw,Aslo");
    w->caster->mana.value = 40;
    T_ASSERT(unit_issuetargetorder(w->caster, "slow", w->foe));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Hw Cw Ew Fw Nw");
    sho_end(w);
}

TEST(wc3_shared_orders, a_point_order_goes_on_to_the_next_too) {
    shoWorld_t *w = sho_begin("");
    vec2_t const spot = { 200, 0 };
    G_ActorAddSkill(w->caster, SHO_SILENCE), G_ActorAddSkill(w->caster, SHO_CREEP_SILENCE);
    T_ASSERT(unit_issueorder(w->caster, "silence", &spot));
    sho_run(1500);
    T_ASSERT(!S_SpellCooldownReady(w->caster, SHO_CREEP_SILENCE));
    T_ASSERT(S_SpellCooldownReady(w->caster, SHO_SILENCE));
    T_STREQ(sho_log(w), "o Hi Ci Ei Fi Ni");
    T_ASSERT(unit_issueorder(w->caster, "silence", &spot));
    sho_run(1500);
    T_ASSERT(!S_SpellCooldownReady(w->caster, SHO_SILENCE));
    sho_end(w);
}

/* One "stomp", two War Stomps: "order Hs Cs Hg Cg", 0.5 s later "Es Eg", and at the end "Fs Ns Fg Ng". */
TEST(wc3_shared_orders, an_order_without_a_target_is_cast_by_both) {
    shoWorld_t *w = sho_begin("");
    G_ActorAddSkill(w->caster, SHO_STOMP), G_ActorAddSkill(w->caster, SHO_GIANT_STOMP);
    T_ASSERT(unit_issueimmediateorder(w->caster, "stomp"));
    T_STREQ(sho_log(w), "o Hs Cs Hg Cg");
    T_EQ(G_GetCurrentOrderId(w->caster), G_OrderId("stomp"));
    sho_run(700);
    T_STREQ(sho_log(w), "Es Eg");
    T_FEQ(w->foe->health.value, 4950.0f, 5.0f);
    T_FEQ(w->caster->mana.value, 320.0f, 5.0f);
    T_ASSERT(S_SpellIsCasting(w->caster));
    sho_run(800);
    T_STREQ(sho_log(w), "Fs Ns Fg Ng");
    T_ASSERT(!S_SpellIsCasting(w->caster));
    T_EQ(G_GetCurrentOrderId(w->caster), 0);
    T_ASSERT(!unit_issueimmediateorder(w->caster, "stomp")); /* both cooling down */
    T_STREQ(sho_log(w), "");
    sho_end(w);
}

/* A Divine Shield is over within its order. Of two, the order cast the older one as well; 1.29.2 casts the newest that
 * is ready alone, and the other on the next order (same-order-pairs.j, #3344). */
TEST(wc3_shared_orders, a_spell_over_within_its_order_is_cast_alone) {
    FOR_LOOP(turned, 2) {
        uint32_t const older = turned ? SHO_CREEP_SHIELD : SHO_SHIELD, newer = turned ? SHO_SHIELD : SHO_CREEP_SHIELD;
        shoWorld_t *w = sho_begin("");
        G_ActorAddSkill(w->caster, older), G_ActorAddSkill(w->caster, newer);
        T_ASSERT(unit_issueimmediateorder(w->caster, "divineshield"));
        T_STREQ(sho_log(w), "o Hs Cs Es Fs Ns");
        T_ASSERT(!S_SpellCooldownReady(w->caster, newer));
        T_ASSERT(S_SpellCooldownReady(w->caster, older));
        T_ASSERT(unit_issueimmediateorder(w->caster, "divineshield"));
        T_STREQ(sho_log(w), "o Hs Cs Es Fs Ns"); /* and no word of the one that cools down */
        T_ASSERT(!S_SpellCooldownReady(w->caster, older));
        T_ASSERT(!unit_issueimmediateorder(w->caster, "divineshield"));
        T_FEQ(w->caster->mana.value, 465.0f, 0.1f);
        sho_end(w);
    }
}

/* An Avatar fires no FINISH and leaves the order to the next. */
TEST(wc3_shared_orders, two_avatars_are_both_cast) {
    shoWorld_t *w = sho_begin("");
    G_ActorAddSkill(w->caster, SHO_AVATAR), G_ActorAddSkill(w->caster, SHO_GARITHOS_AVATAR);
    T_ASSERT(unit_issueimmediateorder(w->caster, "avatar"));
    T_STREQ(sho_log(w), "o Hv Cv Ev Nv Hv Cv Ev Nv");
    T_FEQ(w->caster->mana.value, 250.0f, 0.1f);
    sho_end(w);
}

/* mana 100, the two cost 180: the oldest pays, the other ends with FINISH and ENDCAST where its effect was due. */
TEST(wc3_shared_orders, mana_for_one_is_the_oldest_ones) {
    shoWorld_t *w = sho_begin("");
    G_ActorAddSkill(w->caster, SHO_GIANT_STOMP), G_ActorAddSkill(w->caster, SHO_STOMP);
    w->caster->mana.value = 100;
    T_ASSERT(unit_issueimmediateorder(w->caster, "stomp"));
    T_STREQ(sho_log(w), "o Hg Cg Hs Cs");
    sho_run(700);
    T_STREQ(sho_log(w), "Eg Fs Ns");
    T_FEQ(w->foe->health.value, 4975.0f, 5.0f);
    T_ASSERT(S_SpellIsCasting(w->caster)); /* the first goes on to its end */
    sho_run(800);
    T_STREQ(sho_log(w), "Fg Ng");
    T_ASSERT(S_SpellCooldownReady(w->caster, SHO_STOMP));
    sho_end(w);
}

/* Awrs cooling, then Awrg added: "order Hs Fs Ns Hg Cg". */
TEST(wc3_shared_orders, one_that_cools_down_only_announces_itself) {
    shoWorld_t *w = sho_begin("");
    G_ActorAddSkill(w->caster, SHO_STOMP);
    T_ASSERT(unit_issueimmediateorder(w->caster, "stomp"));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Hs Cs Es Fs Ns");
    G_ActorAddSkill(w->caster, SHO_GIANT_STOMP);
    T_ASSERT(unit_issueimmediateorder(w->caster, "stomp"));
    T_STREQ(sho_log(w), "o Hs Fs Ns Hg Cg");
    sho_run(1500);
    T_STREQ(sho_log(w), "Eg Fg Ng");
    sho_end(w);
}

TEST(wc3_shared_orders, a_stop_cuts_both_casts) {
    shoWorld_t *w = sho_begin("");
    G_ActorAddSkill(w->caster, SHO_STOMP), G_ActorAddSkill(w->caster, SHO_GIANT_STOMP);
    T_ASSERT(unit_issueimmediateorder(w->caster, "stomp"));
    sho_run(200), sho_log(w);
    T_ASSERT(unit_issueimmediateorder(w->caster, "stop"));
    sho_run(1500);
    T_STREQ(sho_log(w), "o Ns Ng");
    T_FEQ(w->foe->health.value, 5000.0f, 1.0f);
    T_FEQ(w->caster->mana.value, 500.0f, 1.0f);
    T_ASSERT(!S_SpellIsCasting(w->caster));
    sho_end(w);
}
#endif
