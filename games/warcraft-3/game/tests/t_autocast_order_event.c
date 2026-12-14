#ifdef BZ_TESTS

/* An autocast cast issues its spell's target order first, as a player's click does (#1610). 1.29.2, measured with
 * build/retail ac1.j (player 0's Sorceress, Priests, Banshee and Lich with their autocast on beside Footmen fought
 * by enemies of 20000 life, and a creep Kobold Geomancer a Footman attacks): every cast published
 * EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER with the spell's order at its target as it began, then SPELL_CHANNEL once the
 * caster faced it (0 to 0.18 s later): slow 852075, curse 852190, heal 852063, innerfire 852066, frostarmor 852225,
 * and the creep's slow at the same instant as its channel. The engine published the spell's events alone. Each case
 * lets the ordinary thinkers cast in simulation frames and reads the event queue. */

#include "test.h"
#include "../skills/s_skills.h"

#define AOEV(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AOEV_MANA 500.0f // mana; every caster's start, of 1000, so a cast shows
#define AOEV_LIFE 5000.0f // hit points; nothing dies while a test runs
#define AOEV_HURT 1000.0f // hit points; a wounded friend's life, for Heal
#define AOEV_NEAR 150.0f // world units; the target, inside every cast range here (Heal's 250 is the least)
#define AOEV_LONG 100 // frames; 10 s, past the 3 s autocast scan and every cast point here

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows as 1.29.2's AbilityData.slk has them (target list, cost, cooldown, range, durations, BuffID). */
static char const aoev_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y8;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K1\nC;X7;K700\nC;X8;K60\nC;X9;K10\nC;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y3;K\"ACsw\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K8\nC;X7;K600\nC;X8;K20\nC;X9;K10\nC;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y4;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\n"
    "C;X5;K35\nC;X6;K1\nC;X7;K500\nC;X8;K60\nC;X9;K60\nC;X10;K\"Binf\"\nC;X11;K0.1\n"
    "C;X1;Y5;K\"Acrs\"\nC;X2;K\"Acrs\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral\"\n"
    "C;X5;K40\nC;X6;K1\nC;X7;K700\nC;X8;K120\nC;X9;K60\nC;X10;K\"Bcrs\"\nC;X11;K0.33\n"
    "C;X1;Y6;K\"ACf2\"\nC;X2;K\"AUfu\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,neutral\"\n"
    "C;X5;K40\nC;X6;K5\nC;X7;K800\nC;X8;K5\nC;X9;K5\nC;X10;K\"BUfa,Bfro\"\nC;X11;K45\n"
    "C;X1;Y7;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K5\nC;X6;K1\nC;X7;K250\nC;X8;K0\nC;X9;K0\nC;X10;K\"Bhea\"\nC;X11;K25\n"
    "C;X1;Y8;K\"ACcs\"\nC;X2;K\"Acrs\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral\"\n"
    "C;X5;K40\nC;X6;K8\nC;X7;K700\nC;X8;K30\nC;X9;K15\nC;X10;K\"Bcrs\"\nC;X11;K0.33\n"
    "E\n";

/* The profile lines 1.29.2's HumanAbilityFunc.txt, UndeadAbilityFunc.txt and NeutralAbilityFunc.txt give them. */
static char const aoev_profile[] =
    "[Aslo]\nOrder=slow\nOrderon=slowon\nOrderoff=slowoff\n"
    "[ACsw]\nOrder=slow\nOrderon=slowon\nOrderoff=slowoff\n"
    "[Acrs]\nOrder=curse\nOrderon=curseon\nOrderoff=curseoff\n"
    "[ACcs]\nOrder=curse\nOrderon=curseon\nOrderoff=curseoff\n"
    "[Ahea]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n"
    "[Ainf]\nOrder=innerfire\nOrderon=innerfireon\nOrderoff=innerfireoff\n"
    "[ACf2]\nOrder=frostarmor\nOrderon=frostarmoron\nOrderoff=frostarmoroff\n";

typedef enum { AOEV_FOE, AOEV_FIGHTER, AOEV_WOUNDED, AOEV_ATTACKED } aoevTarget_t; /* who an autocast is for */

/* One autocast: the caster's ability list, the rawcode, the order its cast issues, its target, and whether the
 * caster is a creep. */
typedef struct {
    UnitAbilities_t abils;
    uint32_t code;
    cstring_t order;
    aoevTarget_t target;
    bool creep;
} aoevCase_t;

static aoevCase_t const aoev_cases[] = {
    { { .abilList = "Aslo" }, AOEV('A','s','l','o'), "slow", AOEV_FOE, false },          /* Sorceress */
    { { .abilList = "Acrs" }, AOEV('A','c','r','s'), "curse", AOEV_FOE, false },         /* Banshee */
    { { .abilList = "Ahea" }, AOEV('A','h','e','a'), "heal", AOEV_WOUNDED, false },      /* Priest, idle */
    { { .abilList = "Ainf" }, AOEV('A','i','n','f'), "innerfire", AOEV_FIGHTER, false }, /* Priest */
    { { .abilList = "ACf2" }, AOEV('A','C','f','2'), "frostarmor", AOEV_ATTACKED, false }, /* Frost Armor */
    { { .abilList = "ACsw" }, AOEV('A','C','s','w'), "slow", AOEV_FOE, true },           /* Kobold Geomancer */
    { { .abilList = "ACcs" }, AOEV('A','C','c','s'), "curse", AOEV_FOE, true },          /* Satyr Shadowdancer */
};

/* The swapped-in table and what it replaced. */
typedef struct { slkTestData_t *abils, *old; } aoevWorld_t;

static aoevWorld_t aoev_begin(void) {
    aoevWorld_t w = { parse_slk_string(aoev_abilities) };
    reset_entities();
    setup_test_world();
    level.time = 5000; /* ms; past the 3 s a debuff caster waits after it was made (issue #737) */
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.abils);
    T_ASSERT(G_TestPushAbilityConfig(aoev_profile));
    return w;
}

static void aoev_end(aoevWorld_t w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.abils);
}

/* A live unit without an attack on the ordinary thinker: it stands, and its idle turn is all it has. */
static edict_t *aoev_unit(float x, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(AOEV('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AOEV_LIFE;
    unit->mana.value = AOEV_MANA;
    unit->mana.max_value = 2.0f * AOEV_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* `unit` attacks `victim` in melee: what makes a unit one that Slow, Curse or Inner Fire is for. */
static void aoev_fight(edict_t *unit, edict_t *victim) {
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    order_attack(unit, victim);
}

/* The same with a weapon that swings and hits: an attack that reaches its damage point, which Frost Armor is for. */
static void aoev_swing(edict_t *unit, edict_t *victim) {
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    order_attack(unit, victim);
}

/* The case's caster with its autocast on and the one unit it is for; returns the caster. */
static edict_t *aoev_scene(aoevCase_t const *c, edict_t **target) {
    uint32_t const side = c->target == AOEV_FOE ? 1 : c->creep ? PLAYER_NEUTRAL_AGGRESSIVE : 0;
    edict_t *caster = aoev_unit(0, c->creep ? PLAYER_NEUTRAL_AGGRESSIVE : 0, &c->abils);
    *target = aoev_unit(AOEV_NEAR, side, NULL);
    if (c->target == AOEV_FOE) aoev_fight(*target, caster);
    if (c->target == AOEV_FIGHTER) aoev_fight(*target, aoev_unit(AOEV_NEAR + 80.0f, 1, NULL));
    if (c->target == AOEV_ATTACKED) aoev_swing(aoev_unit(AOEV_NEAR + 60.0f, 1, NULL), *target); /* #1631 */
    if (c->target == AOEV_WOUNDED) (*target)->health.value = AOEV_HURT;
    T_ASSERT(G_SetUnitAutocast(caster, c->code, true));
    return caster;
}

/* The queue index of the first event of `type` `unit` fired from `from` on, or UINT32_MAX for none. */
static uint32_t aoev_event(edict_t const *unit, EVENTTYPE type, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == type) return i;
    return UINT32_MAX;
}

/* Each autocast cast issues its spell's target order at the unit it casts on, before its channel. */
TEST(wc3_autocast_order_event, autocast_issues_its_target_order_before_the_channel) {
    FOR_LOOP(i, sizeof(aoev_cases) / sizeof(aoev_cases[0])) {
        aoevCase_t const *c = aoev_cases + i;
        aoevWorld_t w = aoev_begin();
        edict_t *target, *caster = aoev_scene(c, &target);
        uint32_t const from = level.events.write;
        uint32_t order, channel;

        FOR_LOOP(f, AOEV_LONG) {
            if (aoev_event(caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from) != UINT32_MAX) break;
            level.time += FRAMETIME;
            level.framenum++;
            G_RunEntities();
            CM_ProcessPathJobs(65536);
        }
        order = aoev_event(caster, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from);
        channel = aoev_event(caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from);
        if (order == UINT32_MAX || channel == UINT32_MAX || order > channel)
            fprintf(stderr, "autocast_order_event: %.4s order %u channel %u\n", (char const *)&c->code, order, channel);
        T_ASSERT(channel != UINT32_MAX);
        T_ASSERT(order != UINT32_MAX && order < channel);
        if (order != UINT32_MAX) {
            T_EQ(G_QueuedEvent(order)->source, G_QueuedEvent(channel)->source);
            T_EQ(G_QueuedEvent(channel)->source, target);
            T_EQ(G_QueuedEvent(order)->value, (int32_t)G_OrderId(c->order));
        }
        aoev_end(w);
    }
}

/* How many events of `type` `unit` fired from `from` on. */
static uint32_t aoev_count(edict_t const *unit, EVENTTYPE type, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++)
        n += G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == type;
    return n;
}

static void aoev_run(uint32_t frames) {
    FOR_LOOP(f, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities(), CM_ProcessPathJobs(65536);
}

/* An idle Priest with 1.29.2's castpt and castbsw (UnitWeapons.slk), its Heal's autocast on, beside a paused Footman
 * short of life; `priest` gets the Priest. Returns the event ordinal the scene starts from. */
static uint32_t aoev_healer(edict_t **priest) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1, .castPoint = 0.5f, .castBackSwing = 0.67f };
    edict_t *side = aoev_unit(AOEV_NEAR, 0, NULL);
    *priest = aoev_unit(0, 0, NULL);
    (*priest)->data.UnitWeapons = &weapons;
    (*priest)->unit_state->overrides.added[0] = AOEV('A','h','e','a'); /* saved, unlike a test's UnitAbilities */
    ARRAY_COUNT((*priest)->unit_state->overrides.added) = 1;
    G_PauseUnit(side, true);
    side->health.value = AOEV_HURT;
    T_ASSERT(G_SetUnitAutocast(*priest, AOEV('A','h','e','a'), true));
    return level.events.write;
}

/* Each of `priest`'s heals since `from` came under an order of its own. */
static void aoev_heals_issued(edict_t const *priest, uint32_t from, uint32_t least) {
    T_ASSERT(aoev_count(priest, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from) >= least);
    T_EQ(aoev_count(priest, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from),
         aoev_count(priest, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from));
}

/* ac1.j: an idle Priest healed its Footman every 1.53 s, each heal under a `heal` order of its own issued 0.01-0.03 s
 * after the last one's order ended (at its 1 s cooldown); an ordered Heal holds one order instead
 * (t_heal_order_repeats.c). */
TEST(wc3_autocast_order_event, each_autocast_heal_issues_its_own_order) {
    aoevWorld_t w = aoev_begin();
    edict_t *priest;
    uint32_t const from = aoev_healer(&priest);
    aoev_run(AOEV_LONG);
    aoev_heals_issued(priest, from, 3);
    aoev_end(w);
}

/* A cast that issued its own order still knows it after a save in its hold (channel_t.issued): its order ends at
 * the cooldown and the next heal issues `heal` anew, instead of repeating as an ordered Heal. */
TEST(wc3_save, autocast_cast_issued_round_trip) {
    cstring_t path = Test_TempPath("autocast-issued.bin");
    aoevWorld_t w = aoev_begin();
    edict_t *priest;
    uint32_t const index = (aoev_healer(&priest), priest->s.number);
    uint32_t from;
    FOR_LOOP(f, AOEV_LONG) {
        if (G_GetCurrentOrderId(priest) == G_OrderId("heal") && priest->mana.value < AOEV_MANA) break;
        aoev_run(1);
    }
    T_ASSERT(priest->mana.value < AOEV_MANA); /* healed, holding to the cooldown */
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    from = level.events.write;
    aoev_run(40);
    aoev_heals_issued(g_edicts + index, from, 2);
    aoev_end(w);
}

/* ac2.j: an attack-moving Priest's autocast Heal issued `heal`, and `attack` at the attack-move's point again as the
 * heal's order ended; the attack-move went on. */
TEST(wc3_autocast_order_event, attack_move_is_issued_again_after_the_autocast) {
    static UnitAbilities_t const priest_abils = { .abilList = "Ahea" };
    aoevWorld_t w = aoev_begin();
    edict_t *priest = aoev_unit(0, 0, &priest_abils), *side = aoev_unit(AOEV_NEAR, 0, NULL);
    vec2_t const point = { 900, 0 };
    uint32_t const from = level.events.write;
    uint32_t heal = UINT32_MAX, again = UINT32_MAX;

    priest->unitinfo.MoveSpeed = 270.0f;
    G_PauseUnit(side, true);
    side->health.value = AOEV_HURT;
    T_ASSERT(G_SetUnitAutocast(priest, AOEV('A','h','e','a'), true));
    T_ASSERT(unit_issueorder(priest, "attack", &point));
    FOR_LOOP(f, AOEV_LONG) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        if (heal == UINT32_MAX) heal = aoev_event(priest, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from);
        if (heal != UINT32_MAX && (again = aoev_event(priest, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, heal)) != UINT32_MAX)
            break;
    }
    T_ASSERT(heal != UINT32_MAX && again != UINT32_MAX);
    if (again != UINT32_MAX) {
        T_EQ(G_QueuedEvent(heal)->value, (int32_t)G_OrderId("heal"));
        T_EQ(G_QueuedEvent(again)->value, (int32_t)G_OrderId("attack"));
        T_FEQ(G_QueuedEvent(again)->point.x, point.x, 0.5f);
        T_EQ(G_GetCurrentOrderId(priest), G_OrderId("attack"));
    }
    aoev_end(w);
}

#endif
