#ifdef BZ_TESTS

/* Abolish Magic dispels positive buffs from enemies and negative buffs from allies (its Ubertip), so it has to know
 * each buff's side. AbilityBuffData.slk has no such column; a status had a side only if the code that applied it set
 * one, and Abolish Magic left every other buff on. The statuses here are applied with no side, as most producers
 * apply them, and the side comes from the rule in g_buff_side.c. */

#include "test.h"
#include "../skills/s_skills.h"

#define BS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define BS_AADM BS('A', 'a', 'd', 'm')
#define BS_ADIS BS('A', 'd', 'i', 's')
#define BS_APRG BS('A', 'p', 'r', 'g')
#define BS_BSLO BS('B', 's', 'l', 'o')
#define BS_BCRS BS('B', 'c', 'r', 's')
#define BS_BCRI BS('B', 'c', 'r', 'i')
#define BS_BINF BS('B', 'i', 'n', 'f')
#define BS_BBLO BS('B', 'b', 'l', 'o')
#define BS_BUFA BS('B', 'U', 'f', 'a')
#define BS_BFRO BS('B', 'f', 'r', 'o')
#define BS_BMFL BS('B', 'm', 'f', 'l')
#define BS_BMFA BS('B', 'm', 'f', 'a')
#define BS_BHAB BS('B', 'H', 'a', 'b')
#define BS_BSTU BS('B', 's', 't', 'u')
#define BS_BPRG BS('B', 'p', 'r', 'g')
#define BS_LIFE 500.0f // hit points; nothing here deals damage, every summon damage cell is 0
#define BS_TIME 60.0f // seconds; every timed buff outlasts the test

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The target lists and BuffIDs of 1.29.2's AbilityData.slk for the buffs tested; the dispels have no mana cost,
 * cooldown, slow or summon damage, so only what they remove shows. ACfa (the creeps' Frost Armor) names Bfro after
 * BUfa: the slow its armor puts on attackers. Amfl's list names the units Mana Flare strikes, its first buff sits
 * on the caster. */
static char const bs_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y16;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Aadm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\nC;X5;K500\nC;X6;K0\n"
    "C;X1;Y3;K\"Adis\"\nC;X2;K\"Adis\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln\"\nC;X5;K500\nC;X6;K400\n"
    "C;X1;Y4;K\"Aprg\"\nC;X2;K\"Aprg\"\nC;X3;K1\nC;X4;K\"air,ground,ward,vuln,invu,tree\"\nC;X5;K600\nC;X6;K0\n"
    "C;X7;K1\nC;X8;K5\nC;X9;K5\nC;X10;K\"Bprg\"\n"
    "C;X1;Y5;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X10;K\"Bslo\"\n"
    "C;X1;Y6;K\"Acrs\"\nC;X2;K\"Acrs\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral\"\nC;X10;K\"Bcrs\"\n"
    "C;X1;Y7;K\"Acri\"\nC;X2;K\"Acri\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral\"\nC;X10;K\"Bcri\"\n"
    "C;X1;Y8;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\nC;X10;K\"Binf\"\n"
    "C;X1;Y9;K\"Ablo\"\nC;X2;K\"Ablo\"\nC;X3;K1\nC;X4;K\"air,ground,friend,organic,self,neutral\"\nC;X10;K\"Bblo\"\n"
    "C;X1;Y10;K\"AUfa\"\nC;X2;K\"AUfa\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,neutral\"\nC;X10;K\"BUfa\"\n"
    "C;X1;Y11;K\"ACfa\"\nC;X2;K\"AUfa\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,neutral\"\nC;X10;K\"BUfa,Bfro\"\n"
    "C;X1;Y12;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K1\nC;X4;K\"ground,enemy,air,neutral,organic\"\nC;X10;K\"Bfro\"\n"
    "C;X1;Y13;K\"Amfl\"\nC;X2;K\"Amfl\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X10;K\"Bmfl,Bmfa\"\n"
    "C;X1;Y14;K\"AHab\"\nC;X2;K\"AHab\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,vuln,invu\"\nC;X10;K\"BHab\"\n"
    "C;X1;Y15;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"air,ground,debris,enemy,neutral,organic\"\n"
    "C;X10;K\"BPSE\"\n"
    "C;X1;Y16;K\"Afra\"\nC;X2;K\"Afra\"\nC;X3;K1\nC;X4;K\"air,ground\"\nC;X10;K\"Bfro\"\n"
    "E\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *ally, *enemy; } bsWorld_t;

/* A live ground unit of a player, standing apart from the others so an area reaches whom the test says. */
static edict_t *bs_unit(float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(BS('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = BS_LIFE;
    unit->mana.value = unit->mana.max_value = BS_LIFE;
    return unit;
}

static bsWorld_t bs_begin(void) {
    bsWorld_t w = { .rows = parse_slk_string(bs_abilities) };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    w.caster = bs_unit(0, 0);
    w.ally = bs_unit(-200, 0);
    w.enemy = bs_unit(200, 1);
    w.caster->unit_state->ranks[0] = MAKE(heroability_t, .code = BS_AADM, .level = 1);
    w.caster->unit_state->ranks[1] = MAKE(heroability_t, .code = BS_ADIS, .level = 1);
    w.caster->unit_state->ranks[2] = MAKE(heroability_t, .code = BS_APRG, .level = 1);
    return w;
}

static void bs_end(bsWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A timed buff applied as most producers apply one: no side, no magical or physical kind. */
static void bs_buff(edict_t *unit, cstring_t buff) {
    T_ASSERT(unit_addtimedstatus(unit, buff, 1, BS_TIME));
    /* Side and kind only: the status also owns its TargetArt where the buff names one (WC3_STATUS_BUFF_TARGET_ART). */
    T_EQ(unit_findstatus(unit, FS_SLKKey(buff))->buff_flags & (WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_NEGATIVE |
         WC3_STATUS_BUFF_MAGICAL | WC3_STATUS_BUFF_PHYSICAL), 0);
}

/* Every buff of the tests on one unit: three negative, three positive, an aura (a status with no end) and a stun. */
static void bs_load(edict_t *unit) {
    static cstring_t const buffs[] = { "Bslo", "Bcrs", "Bcri", "Binf", "Bblo", "BUfa" };
    FOR_LOOP(i, sizeof(buffs) / sizeof(buffs[0])) bs_buff(unit, buffs[i]);
    T_ASSERT(unit_addstatus(unit, "BHab", 1));
    S_SpellApplyStun(unit, NULL, 0, BS_TIME);
    T_ASSERT(S_UnitHasStatus(unit, BS_BSTU));
}

/* On an ally Abolish Magic takes the enemy's Slow, Curse and Cripple and leaves Inner Fire, Bloodlust and Frost
 * Armor; the aura has no end and the stun is not a magic buff, so both stay. */
TEST(wc3_buff_side, abolish_magic_takes_the_negative_buffs_off_an_ally) {
    bsWorld_t w = bs_begin();
    bs_load(w.ally);
    T_ASSERT(S_CastUnitTargetSpell(w.caster, BS_AADM, w.ally));
    T_ASSERT(!S_UnitHasStatus(w.ally, BS_BSLO));
    T_ASSERT(!S_UnitHasStatus(w.ally, BS_BCRS));
    T_ASSERT(!S_UnitHasStatus(w.ally, BS_BCRI));
    T_ASSERT(S_UnitHasStatus(w.ally, BS_BINF));
    T_ASSERT(S_UnitHasStatus(w.ally, BS_BBLO));
    T_ASSERT(S_UnitHasStatus(w.ally, BS_BUFA));
    T_ASSERT(S_UnitHasStatus(w.ally, BS_BHAB));
    T_ASSERT(S_UnitHasStatus(w.ally, BS_BSTU));
    bs_end(w);
}

/* On an enemy it takes Bloodlust, Inner Fire and Frost Armor and leaves the Slow, the aura and the stun. */
TEST(wc3_buff_side, abolish_magic_takes_the_positive_buffs_off_an_enemy) {
    bsWorld_t w = bs_begin();
    bs_load(w.enemy);
    T_ASSERT(S_CastUnitTargetSpell(w.caster, BS_AADM, w.enemy));
    T_ASSERT(!S_UnitHasStatus(w.enemy, BS_BINF));
    T_ASSERT(!S_UnitHasStatus(w.enemy, BS_BBLO));
    T_ASSERT(!S_UnitHasStatus(w.enemy, BS_BUFA));
    T_ASSERT(S_UnitHasStatus(w.enemy, BS_BSLO));
    T_ASSERT(S_UnitHasStatus(w.enemy, BS_BCRS));
    T_ASSERT(S_UnitHasStatus(w.enemy, BS_BCRI));
    T_ASSERT(S_UnitHasStatus(w.enemy, BS_BHAB));
    T_ASSERT(S_UnitHasStatus(w.enemy, BS_BSTU));
    bs_end(w);
}

/* Mana Flare's caster buff is the first one its row names, but the list names the units it strikes: the rule's own
 * table makes it positive, so Abolish Magic takes it off an enemy Sorceress and leaves it on an ally. */
TEST(wc3_buff_side, abolish_magic_reads_mana_flare_as_a_caster_buff) {
    bsWorld_t w = bs_begin();
    bs_buff(w.ally, "Bmfl");
    bs_buff(w.enemy, "Bmfl");
    T_ASSERT(S_CastUnitTargetSpell(w.caster, BS_AADM, w.ally));
    T_ASSERT(S_CastUnitTargetSpell(w.caster, BS_AADM, w.enemy));
    T_ASSERT(S_UnitHasStatus(w.ally, BS_BMFL));
    T_ASSERT(!S_UnitHasStatus(w.enemy, BS_BMFL));
    bs_end(w);
}

/* The rule itself: a row's target list gives its first buff a side; Bfro is first only in rows naming `enemy` (Frost
 * Nova) or no side (Frost Attack), so ACfa's `BUfa,Bfro` does not make it positive; Purge's and Storm Bolt's rows
 * name no side or a buff the engine never applies; the engine's stun Bstu is in no row. New data drops the cache. */
TEST(wc3_buff_side, the_side_comes_from_the_rows_that_apply_the_buff) {
    static char const both[] =
        "ID;PWXL;N;E\nB;X4;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"BuffID1\"\n"
        "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K\"Bslo\"\n"
        "C;X1;Y3;K\"Xslo\"\nC;X2;K\"Aslo\"\nC;X3;K\"air,ground,friend\"\nC;X4;K\"Bslo\"\nE\n";
    bsWorld_t w = bs_begin();
    slkTestData_t *rows, *old;
    T_EQ(G_BuffSide(BS_BSLO), WC3_STATUS_BUFF_NEGATIVE);
    T_EQ(G_BuffSide(BS_BCRS), WC3_STATUS_BUFF_NEGATIVE);
    T_EQ(G_BuffSide(BS_BCRI), WC3_STATUS_BUFF_NEGATIVE);
    T_EQ(G_BuffSide(BS_BINF), WC3_STATUS_BUFF_POSITIVE);
    T_EQ(G_BuffSide(BS_BBLO), WC3_STATUS_BUFF_POSITIVE);
    T_EQ(G_BuffSide(BS_BUFA), WC3_STATUS_BUFF_POSITIVE);
    T_EQ(G_BuffSide(BS_BFRO), WC3_STATUS_BUFF_NEGATIVE);
    T_EQ(G_BuffSide(BS_BMFL), WC3_STATUS_BUFF_POSITIVE);
    T_EQ(G_BuffSide(BS_BMFA), 0);
    T_EQ(G_BuffSide(BS_BPRG), 0);
    T_EQ(G_BuffSide(BS_BSTU), 0);
    T_EQ(G_BuffSide(BS_BSLO), WC3_STATUS_BUFF_NEGATIVE);
    rows = parse_slk_string(both);
    old = G_SetSLKRows("AbilityData", rows);
    T_EQ(G_BuffSide(BS_BSLO), 0);
    T_EQ(G_BuffSide(BS_BINF), 0);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    T_EQ(G_BuffSide(BS_BSLO), WC3_STATUS_BUFF_NEGATIVE);
    bs_end(w);
}

/* Dispel Magic and Purge "remove all buffs" (their Ubertips): both sides go from an ally and from an enemy, the aura
 * stays. Their behaviour is the same before and after the side rule; this pins that the rule does not narrow them. */
TEST(wc3_buff_side, dispel_magic_and_purge_remove_both_sides) {
    bsWorld_t w = bs_begin();
    vec2_t point = w.ally->s.origin2;
    bs_buff(w.ally, "Bslo");
    bs_buff(w.ally, "Binf");
    T_ASSERT(unit_addstatus(w.ally, "BHab", 1));
    T_ASSERT(S_CastPointTargetSpell(w.caster, BS_ADIS, &point));
    T_ASSERT(!S_UnitHasStatus(w.ally, BS_BSLO));
    T_ASSERT(!S_UnitHasStatus(w.ally, BS_BINF));
    T_ASSERT(S_UnitHasStatus(w.ally, BS_BHAB));
    bs_buff(w.enemy, "Bslo");
    bs_buff(w.enemy, "Binf");
    T_ASSERT(S_CastUnitTargetSpell(w.caster, BS_APRG, w.enemy));
    T_ASSERT(!S_UnitHasStatus(w.enemy, BS_BSLO));
    T_ASSERT(!S_UnitHasStatus(w.enemy, BS_BINF));
    T_ASSERT(S_UnitHasStatus(w.enemy, BS_BPRG));
    bs_end(w);
}

#endif
