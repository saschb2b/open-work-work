#ifdef BZ_TESTS

/* An autocast buff is not cast on a unit that already carries it: a Sorceress slows each enemy once and moves on to
 * the next unslowed one, a Priest does not stack Inner Fire. The nearest-unit pick of the shared acquisition used to
 * take a unit whose buff would only be refreshed, so a caster spent its mana on the same nearest unit after every
 * cooldown. Each case below puts two legal targets in range, the nearer one already carrying the ability's buff, and
 * lets the idle thinker cast in simulation frames: no test calls the autocast scheduler itself, except Bloodlust's.
 * The targets fight, an enemy attacking the caster and a friend attacking an enemy, as Slow, Curse, Faerie Fire and
 * Inner Fire go to no other unit (t_autocast_slow_target.c). */

#include "test.h"
#include "../skills/s_skills.h"

#define NR(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define NR_MANA 500.0f // mana; every caster's start, of 1000, so a cast shows and nothing regenerates past it
#define NR_LIFE 5000.0f // hit points; nothing dies while a test runs
#define NR_HURT 1000.0f // hit points; a wounded unit's life, far from full so one Heal does not top it up
#define NR_NEAR 100.0f // world units; the nearer target, inside every cast range here (Heal's 250 is the least)
#define NR_FAR 200.0f // world units; the farther target, inside every cast range too
#define NR_HELD 60.0f // seconds; a pre-applied buff's duration, longer than any wait here
#define NR_WAIT 12 // frames; four 300 ms acquisition slots, the "few scheduler intervals" a cast may take
#define NR_LONG 100 // frames; 10 s, past every cooldown here but Web's 12 s and Frenzy's 30 s

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows as 1.29.2's AbilityData.slk has them (target list, cost, cooldown, range, durations, BuffID), and three
 * map-made aliases: A0sl a Slow with its own buff, A0s2 a two-level Slow whose second level has another buff, A0bl a
 * Bloodlust with its own buff. Nothing in the engine names B0sl, B0s1, B0s2 or B0bl. */
static char const nr_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y24;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\nC;X12;K\"BuffID2\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K1\nC;X7;K700\nC;X8;K60\nC;X9;K10\nC;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y3;K\"ACsw\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K8\nC;X7;K600\nC;X8;K20\nC;X9;K10\nC;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y4;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\n"
    "C;X5;K35\nC;X6;K1\nC;X7;K500\nC;X8;K60\nC;X9;K60\nC;X10;K\"Binf\"\nC;X11;K0.1\n"
    "C;X1;Y5;K\"ACif\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\n"
    "C;X5;K75\nC;X6;K5\nC;X7;K500\nC;X8;K60\nC;X9;K60\nC;X10;K\"Binf\"\nC;X11;K0.1\n"
    "C;X1;Y6;K\"Acrs\"\nC;X2;K\"Acrs\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral\"\n"
    "C;X5;K40\nC;X6;K1\nC;X7;K700\nC;X8;K120\nC;X9;K60\nC;X10;K\"Bcrs\"\nC;X11;K0.33\n"
    "C;X1;Y7;K\"ACcs\"\nC;X2;K\"Acrs\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral\"\n"
    "C;X5;K40\nC;X6;K8\nC;X7;K700\nC;X8;K30\nC;X9;K15\nC;X10;K\"Bcrs\"\nC;X11;K0.33\n"
    "C;X1;Y8;K\"Afae\"\nC;X2;K\"Afae\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\n"
    "C;X5;K45\nC;X6;K1\nC;X7;K700\nC;X8;K90\nC;X9;K60\nC;X10;K\"Bfae\"\nC;X11;K2\n"
    "C;X1;Y9;K\"ACff\"\nC;X2;K\"Afae\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\n"
    "C;X5;K45\nC;X6;K8\nC;X7;K700\nC;X8;K30\nC;X9;K15\nC;X10;K\"Bfae\"\nC;X11;K2\n"
    "C;X1;Y10;K\"Aweb\"\nC;X2;K\"Aweb\"\nC;X3;K1\nC;X4;K\"air,enemy,neutral\"\n"
    "C;X5;K0\nC;X6;K12\nC;X7;K400\nC;X8;K12\nC;X9;K7\nC;X10;K\"Bwea,Bweb\"\n"
    "C;X1;Y11;K\"ACf2\"\nC;X2;K\"AUfu\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,neutral\"\n"
    "C;X5;K40\nC;X6;K5\nC;X7;K800\nC;X8;K5\nC;X9;K5\nC;X10;K\"BUfa,Bfro\"\nC;X11;K45\n"
    "C;X1;Y12;K\"ANpa\"\nC;X2;K\"ANpa\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral,nonhero\"\n"
    "C;X5;K50\nC;X6;K5\nC;X7;K700\nC;X8;K30\nC;X9;K0\nC;X10;K\"BNpa,BNpm\"\nC;X11;K5\n"
    "C;X1;Y13;K\"Afzy\"\nC;X2;K\"Afzy\"\nC;X3;K1\nC;X4;K\"air,ground,self\"\n"
    "C;X5;K0\nC;X6;K30\nC;X7;K800\nC;X8;K20\nC;X9;K20\nC;X10;K\"Bfzy\"\nC;X11;K0.4\n"
    "C;X1;Y14;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K5\nC;X6;K1\nC;X7;K250\nC;X8;K0\nC;X9;K0\nC;X10;K\"Bhea\"\nC;X11;K25\n"
    "C;X1;Y15;K\"Ablo\"\nC;X2;K\"Ablo\"\nC;X3;K1\nC;X4;K\"air,ground,friend,organic,self,neutral\"\n"
    "C;X5;K40\nC;X6;K1\nC;X7;K600\nC;X8;K60\nC;X9;K60\nC;X10;K\"Bblo\"\nC;X11;K0.4\n"
    "C;X1;Y16;K\"A0sl\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K30\nC;X6;K1\nC;X7;K700\nC;X8;K60\nC;X9;K10\nC;X10;K\"B0sl\"\nC;X11;K0.6\n"
    "C;X1;Y17;K\"A0s2\"\nC;X2;K\"Aslo\"\nC;X3;K2\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K30\nC;X6;K1\nC;X7;K700\nC;X8;K60\nC;X9;K10\nC;X10;K\"B0s1\"\nC;X11;K0.6\nC;X12;K\"B0s2\"\n"
    "C;X1;Y18;K\"A0bl\"\nC;X2;K\"Ablo\"\nC;X3;K1\nC;X4;K\"air,ground,friend,organic,self,neutral\"\n"
    "C;X5;K40\nC;X6;K1\nC;X7;K600\nC;X8;K60\nC;X9;K60\nC;X10;K\"B0bl\"\nC;X11;K0.4\n"
    "E\n";

typedef enum { NR_ENEMY, NR_FRIEND } nrSide_t; /* which side a case's two targets stand on */

/* One autocast buff class: the caster's ability list, the rawcode it casts, the buff it puts on a target, which side
 * its targets are, whether they fly (Web), and the mana one cast costs. */
typedef struct {
    UnitAbilities_t abils;
    uint32_t code;
    cstring_t buff;
    nrSide_t side;
    bool air;
    float cost;
} nrCase_t;

static nrCase_t const nr_cases[] = {
    { { .abilList = "Aslo" }, NR('A','s','l','o'), "Bslo", NR_ENEMY, false, 50 }, /* Sorceress */
    { { .abilList = "ACsw" }, NR('A','C','s','w'), "Bslo", NR_ENEMY, false, 50 }, /* Kobold Geomancer */
    { { .abilList = "Ainf" }, NR('A','i','n','f'), "Binf", NR_FRIEND, false, 35 }, /* Priest */
    { { .abilList = "ACif" }, NR('A','C','i','f'), "Binf", NR_FRIEND, false, 75 }, /* creep Inner Fire */
    { { .abilList = "Acrs" }, NR('A','c','r','s'), "Bcrs", NR_ENEMY, false, 40 }, /* Banshee */
    { { .abilList = "ACcs" }, NR('A','C','c','s'), "Bcrs", NR_ENEMY, false, 40 }, /* creep Curse */
    { { .abilList = "Afae" }, NR('A','f','a','e'), "Bfae", NR_ENEMY, false, 45 }, /* Druid of the Talon */
    { { .abilList = "ACff" }, NR('A','C','f','f'), "Bfae", NR_ENEMY, false, 45 }, /* Harpy Witch */
    { { .abilList = "Aweb" }, NR('A','w','e','b'), "Bwea", NR_ENEMY, true, 0 }, /* Crypt Fiend */
    { { .abilList = "ACf2" }, NR('A','C','f','2'), "BUfa", NR_FRIEND, false, 40 }, /* creep Frost Armor */
    { { .abilList = "ANpa" }, NR('A','N','p','a'), "BNpa", NR_ENEMY, false, 50 }, /* Naga Siren */
    { { .abilList = "A0sl" }, NR('A','0','s','l'), "B0sl", NR_ENEMY, false, 30 }, /* a map's own Slow */
};

/* The swapped-in table and what it replaced. */
typedef struct { slkTestData_t *abils, *old; } nrWorld_t;

static nrWorld_t nr_begin(void) {
    nrWorld_t w = { parse_slk_string(nr_abilities) };
    reset_entities();
    setup_test_world();
    level.time = 5000; /* ms; past the 3 s a debuff caster waits after it was made (issue #737) */
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.abils);
    return w;
}

static void nr_end(nrWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.abils);
}

/* A live unit without an attack on the ordinary thinker: it stands, and its idle turn is all it has. */
static edict_t *nr_unit(float x, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(NR('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = NR_LIFE;
    unit->mana.value = NR_MANA;
    unit->mana.max_value = 2.0f * NR_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* `unit` attacks `victim` in melee: what makes a unit one that Slow or Inner Fire is for. */
static void nr_fight(edict_t *unit, edict_t *victim) {
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    order_attack(unit, victim);
}

/* The same with a weapon that swings and hits: an attack that reaches its damage point, which Frost Armor is for. */
static void nr_swing(edict_t *unit, edict_t *victim) {
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    order_attack(unit, victim);
}

static void nr_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* The buff as a cast of the same ability would leave it, but lasting NR_HELD; returns its expiry, which a refresh
 * would move. */
static uint32_t nr_buff(edict_t *unit, cstring_t buff) {
    heroabilitystatus_t *status = unit_addtimedstatus(unit, buff, 1, NR_HELD) ? unit_findstatus(unit, FS_SLKKey(buff)) : NULL;
    T_NOT_NULL(status);
    return status ? status->timestamp : 0;
}

static uint32_t nr_expiry(edict_t *unit, cstring_t buff) {
    heroabilitystatus_t const *status = unit_findstatus(unit, FS_SLKKey(buff));
    return status ? status->timestamp : 0;
}

/* A caster with the case's autocast on, and two targets of its side, nearer and farther, both fighting: an enemy
 * attacks the caster, a friend an enemy between the two, and two enemies attack the friends. A friendly ability whose list names `self` may pick the
 * caster, the nearest of all, so the caster carries the buff already. */
static edict_t *nr_scene(nrCase_t const *c, edict_t **near, edict_t **far) {
    uint32_t const side = c->side == NR_FRIEND ? 0 : 1;
    edict_t *caster = nr_unit(0, 0, &c->abils);
    *near = nr_unit(NR_NEAR, side, NULL);
    *far = nr_unit(NR_FAR, side, NULL);
    /* A flyer as Web sees one: its air buff Bwea goes on a unit flying (AI_FLYING), its ground Bweb on others. */
    if (c->air) {
        (*near)->targtype = (*far)->targtype = TARG_AIR;
        (*near)->aiflags |= AI_FLYING;
        (*far)->aiflags |= AI_FLYING;
    }
    if (c->side == NR_FRIEND) nr_buff(caster, c->buff);
    edict_t *victim = c->side == NR_FRIEND ? nr_unit((NR_NEAR + NR_FAR) / 2.0f, 1, NULL) : caster;
    nr_fight(*near, victim);
    nr_fight(*far, victim);
    /* Frost Armor is for a friend an enemy attack reaches (#1631): an enemy attacks each. */
    if (c->side == NR_FRIEND) nr_swing(victim, *near), nr_swing(nr_unit(NR_FAR + 60.0f, 1, NULL), *far);
    T_ASSERT(G_SetUnitAutocast(caster, c->code, true));
    return caster;
}

/* With the nearer target already carrying the buff, the autocast goes on the farther one, once, and leaves the
 * nearer one's buff as it was. */
TEST(wc3_autocast_no_rebuff, passes_over_a_unit_that_carries_the_buff) {
    FOR_LOOP(i, sizeof(nr_cases) / sizeof(nr_cases[0])) {
        nrCase_t const *c = nr_cases + i;
        nrWorld_t w = nr_begin();
        edict_t *near, *far, *caster = nr_scene(c, &near, &far);
        uint32_t const held = nr_buff(near, c->buff);

        nr_run(NR_WAIT);
        if (!G_UnitStatusLevel(far, FS_SLKKey(c->buff)))
            fprintf(stderr, "no_rebuff: %.4s did not reach the unbuffed unit\n", (char const *)&c->code);
        T_ASSERT(G_UnitStatusLevel(far, FS_SLKKey(c->buff)));
        T_EQ(nr_expiry(near, c->buff), held);
        T_FEQ(caster->mana.value, NR_MANA - c->cost, 0.001f);
        nr_end(w);
    }
}

/* With every target already carrying the buff nothing is cast: no mana spent, no buff refreshed. */
TEST(wc3_autocast_no_rebuff, casts_nothing_when_every_target_carries_the_buff) {
    FOR_LOOP(i, sizeof(nr_cases) / sizeof(nr_cases[0])) {
        nrCase_t const *c = nr_cases + i;
        nrWorld_t w = nr_begin();
        edict_t *near, *far, *caster = nr_scene(c, &near, &far);
        uint32_t const held_near = nr_buff(near, c->buff), held_far = nr_buff(far, c->buff);

        nr_run(NR_LONG);
        if (nr_expiry(near, c->buff) != held_near || nr_expiry(far, c->buff) != held_far)
            fprintf(stderr, "no_rebuff: %.4s refreshed a buff\n", (char const *)&c->code);
        T_EQ(nr_expiry(near, c->buff), held_near);
        T_EQ(nr_expiry(far, c->buff), held_far);
        T_FEQ(caster->mana.value, NR_MANA, 0.001f);
        nr_end(w);
    }
}

/* What counts is the ability's own buff: a map's Slow that applies B0sl still goes on a unit slowed by a stock
 * Sorceress, whose Bslo is another status. */
TEST(wc3_autocast_no_rebuff, another_ability_s_buff_does_not_count) {
    static UnitAbilities_t const abils = { .abilList = "A0sl" };
    nrWorld_t w = nr_begin();
    edict_t *caster = nr_unit(0, 0, &abils), *near = nr_unit(NR_NEAR, 1, NULL);
    nr_buff(near, "Bslo");
    nr_fight(near, caster);
    T_ASSERT(G_SetUnitAutocast(caster, NR('A','0','s','l'), true));
    nr_run(NR_WAIT);
    T_ASSERT(G_UnitStatusLevel(near, NR('B','0','s','l')));
    T_FEQ(caster->mana.value, NR_MANA - 30.0f, 0.001f);
    nr_end(w);
}

/* The buff of every level counts: a caster at level 1 of A0s2 (B0s1) passes over a unit carrying level 2's B0s2. */
TEST(wc3_autocast_no_rebuff, the_buff_of_another_level_counts) {
    static UnitAbilities_t const abils = { .abilList = "A0s2" };
    nrWorld_t w = nr_begin();
    edict_t *caster = nr_unit(0, 0, &abils), *near = nr_unit(NR_NEAR, 1, NULL), *far = nr_unit(NR_FAR, 1, NULL);
    uint32_t const held = nr_buff(near, "B0s2");
    nr_fight(near, caster);
    nr_fight(far, caster);
    T_ASSERT(G_SetUnitAutocast(caster, NR('A','0','s','2'), true));
    nr_run(NR_WAIT);
    T_ASSERT(G_UnitStatusLevel(far, NR('B','0','s','1')));
    T_ASSERT(!G_UnitStatusLevel(near, NR('B','0','s','1')));
    T_EQ(nr_expiry(near, "B0s2"), held);
    T_FEQ(caster->mana.value, NR_MANA - 30.0f, 0.001f);
    nr_end(w);
}

/* A Quilbeast's Frenzy reaches only itself (`air,ground,self`): frenzied already, it does not frenzy again. */
TEST(wc3_autocast_no_rebuff, quilbeast_does_not_frenzy_again) {
    static UnitAbilities_t const abils = { .abilList = "Afzy" };
    nrWorld_t w = nr_begin();
    edict_t *quil = nr_unit(0, 0, &abils);
    uint32_t const held = nr_buff(quil, "Bfzy");
    T_ASSERT(G_SetUnitAutocast(quil, NR('A','f','z','y'), true));
    nr_run(NR_WAIT);
    T_EQ(nr_expiry(quil, "Bfzy"), held);
    nr_end(w);
}

/* Autocast Heal goes on the wounded ally and never on one at full life, though that one is nearer. */
TEST(wc3_autocast_no_rebuff, heal_passes_over_a_unit_at_full_life) {
    static UnitAbilities_t const abils = { .abilList = "Ahea" };
    nrWorld_t w = nr_begin();
    edict_t *priest = nr_unit(0, 0, &abils), *full = nr_unit(NR_NEAR, 0, NULL), *hurt = nr_unit(NR_FAR, 0, NULL);
    hurt->health.value = NR_HURT;
    T_ASSERT(G_SetUnitAutocast(priest, NR('A','h','e','a'), true));
    nr_run(NR_WAIT);
    T_ASSERT(hurt->health.value >= NR_HURT + 25.0f);
    T_FEQ(full->health.value, NR_LIFE, 0.001f);
    T_ASSERT(priest->mana.value < NR_MANA);
    nr_end(w);
}

/* Bloodlust picks among friends that are attacking. A map's Bloodlust that applies B0bl passes over an attacker
 * carrying B0bl, which its own pick used to know only as the stock Bblo. */
TEST(wc3_autocast_no_rebuff, bloodlust_passes_over_its_own_buff) {
    static UnitAbilities_t const abils = { .abilList = "A0bl" };
    nrWorld_t w = nr_begin();
    edict_t *shaman = nr_unit(0, 0, &abils), *near = nr_unit(NR_NEAR, 0, NULL), *far = nr_unit(NR_FAR, 0, NULL);
    edict_t *enemy = nr_unit(NR_FAR + 60.0f, 1, NULL);
    abilityitem_t item = S_AbilityItem(NR('A','0','b','l'));
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    uint32_t const held = nr_buff(near, "B0bl");

    FOR_LOOP(i, 2) {
        edict_t *unit = i ? far : near;
        unit->unit_state->attack1.type = ATK_NORMAL;
        unit->unit_state->attack1.range = 100.0f;
        unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
        order_attack(unit, enemy);
    }
    T_ASSERT(G_SetUnitAutocast(shaman, item.code, true));
    T_ASSERT(S_AbilityMessage(shaman, A_AUTOCAST_ACQUIRE, &call));
    T_ASSERT(G_UnitStatusLevel(far, NR('B','0','b','l')));
    T_EQ(nr_expiry(near, "B0bl"), held);
    T_FEQ(shaman->mana.value, NR_MANA - 40.0f, 0.001f);
    nr_end(w);
}

#endif
