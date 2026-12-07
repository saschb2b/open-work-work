#ifdef BZ_TESTS

/* common.ai's Conversions turns a requested Hippogryph Rider count into MergeUnits(desire, ARCHER, HIPPO, HIPPO_RIDER),
 * called again on every pass of FormGroup and BuildDefenders. The native only counted riders, so none was ever made.
 * The fixture has no Night Elf units: a Peasant stands in for the Archer, a Grunt for the Hippogryph and a Footman
 * (the one fixture unit whose balance row gives a spawned unit hit points) for the rider, which also proves the couple
 * ability is found from the units' data and not from stock rawcodes. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "shared/test.h"

#define MU_ARCH MAKEFOURCC('h', 'p', 'e', 'a') // unit; the Archer's stand-in
#define MU_HIPP MAKEFOURCC('o', 'g', 'r', 'u') // unit; the Hippogryph's stand-in
#define MU_RIDE MAKEFOURCC('h', 'f', 'o', 'o') // unit; the Hippogryph Rider's stand-in
#define MU_REHT MAKEFOURCC('R', 'e', 'h', 't') // upgrade; Hippogryph Taming
#define MU_BOT 2 // player slot; the computer player
#define MU_FRAMES 200 // frames; 20 s, several times what a 270-speed unit needs for the 400 units between a pair

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Couple Instant as 1.29.2 authors Aco2 (Archer) and Aco3 (Hippogryph): no cost, 30 s cooldown, a 900 search area and
 * DataB set only on the Hippogryph's row, with the stand-in unit types. Acoa is the targeted shape with its 100 range. */
#define MU_COUPLE_SLK \
    "ID;PWXL;N;EBB;Y4;X11\n" \
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\n" \
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"UnitID1\"\n" \
    "C;Y1;X11;K\"Rng1\"\n" \
    "C;Y2;X1;K\"Aco2\"\nC;Y2;X2;K\"Acoi\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"vuln,invu\"\nC;Y2;X5;K\"0\"\n" \
    "C;Y2;X6;K\"30\"\nC;Y2;X7;K\"900\"\nC;Y2;X8;K\"ogru\"\nC;Y2;X9;K\"0\"\nC;Y2;X10;K\"hfoo\"\nC;Y2;X11;K\"99999\"\n" \
    "C;Y3;X1;K\"Aco3\"\nC;Y3;X2;K\"Acoi\"\nC;Y3;X3;K\"1\"\nC;Y3;X4;K\"vuln,invu\"\nC;Y3;X5;K\"0\"\n" \
    "C;Y3;X6;K\"30\"\nC;Y3;X7;K\"900\"\nC;Y3;X8;K\"hpea\"\nC;Y3;X9;K\"1\"\nC;Y3;X10;K\"hfoo\"\nC;Y3;X11;K\"0\"\n" \
    "C;Y4;X1;K\"Acoa\"\nC;Y4;X2;K\"Acoa\"\nC;Y4;X3;K\"1\"\nC;Y4;X4;K\"_\"\nC;Y4;X5;K\"0\"\n" \
    "C;Y4;X6;K\"0\"\nC;Y4;X8;K\"ogru\"\nC;Y4;X10;K\"hfoo\"\nC;Y4;X11;K\"100\"\nE\n"

/* Hippogryph Taming as the level requirement of both couple buttons, the way UpgradeData gates Aco2 and Aco3. */
#define MU_RESEARCH_SLK \
    "ID;PWXL;N;E\nB;X13;Y3;D0\n" \
    "C;X1;Y1;K\"upgradeid\"\nC;X3;K\"maxlevel\"\nC;X10;K\"effect1\"\nC;X13;K\"code1\"\n" \
    "C;X1;Y2;K\"Reht\"\nC;X3;K1\nC;X10;K\"rlev\"\nC;X13;K\"Aco2\"\n" \
    "C;X1;Y3;K\"Reht\"\nC;X3;K1\nC;X10;K\"rlev\"\nC;X13;K\"Aco3\"\nE\n"

static UnitAbilities_t const mu_arch_abil = { .abilList = "Aco2" }, mu_hipp_abil = { .abilList = "Aco3" };
static UnitAbilities_t const mu_targeted_abil = { .abilList = "Acoa" };
static slkTestData_t *mu_rows, *mu_old;

static void mu_setup(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(level.bots + MU_BOT, 0, sizeof(level.bots[MU_BOT]));
    level.bots[MU_BOT].player = &game.clients[MU_BOT].ps;
    game.clients[MU_BOT].ps.number = MU_BOT;
    mu_rows = parse_slk_string(MU_COUPLE_SLK); mu_old = G_SetSLKRows("AbilityData", mu_rows);
}

static void mu_done(void) {
    G_SetSLKRows("AbilityData", mu_old); free_slk_rows(mu_rows);
}

static edict_t *mu_unit(uint32_t class_id, float x, float y, UnitAbilities_t const *abil) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = MU_BOT;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 300;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->data.UnitAbilities = abil;
    return unit;
}

static bool mu_merge(int32_t qty) {
    return G_BotMergeUnits(&game.clients[MU_BOT].ps, qty, MU_ARCH, MU_HIPP, MU_RIDE);
}

static uint32_t mu_count(uint32_t class_id) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id && ent->s.player == MU_BOT && ent->health.value > 0) n++;
    return n;
}

/* The couple orders under way: one approach per pair, owned by the unit that cast it. */
static uint32_t mu_orders(void) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->think == S_CoupleInstantApproachThink) n++;
    return n;
}

static void mu_run(void) {
    FOR_LOOP(i, MU_FRAMES) {
        if (!mu_orders()) break;
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

TEST(wc3_ai_merge, two_archers_and_two_hippogryphs_become_two_riders) {
    edict_t *arch[2], *hipp[2], *walker[2] = { 0 }, *goal[2] = { 0 };
    uint32_t n = 0;
    mu_setup();
    FOR_LOOP(i, 2) arch[i] = mu_unit(MU_ARCH, 0, 200.0f * i, &mu_arch_abil);
    FOR_LOOP(i, 2) hipp[i] = mu_unit(MU_HIPP, 400, 200.0f * i, &mu_hipp_abil);
    T_ASSERT(!mu_merge(2));
    T_EQ(mu_orders(), 2);
    FILTER_EDICTS(ent, ent->inuse && ent->think == S_CoupleInstantApproachThink && n < 2) {
        walker[n] = ent->owner; goal[n++] = ent->goalentity;
    }
    /* Two different pairs, and the Hippogryph is the one that moves: its row authors DataB, the Archer's does not. */
    T_ASSERT(walker[0] != walker[1] && goal[0] != goal[1]);
    FOR_LOOP(i, 2) T_ASSERT(walker[i] && walker[i]->class_id == MU_HIPP && goal[i] && goal[i]->class_id == MU_ARCH);
    FOR_LOOP(i, 2) T_ASSERT(move_is_active_order_walk(hipp[i]) && arch[i]->inuse);
    /* The script calls again every few seconds: units already merging are not ordered twice. */
    T_ASSERT(!mu_merge(2));
    T_EQ(mu_orders(), 2);
    mu_run();
    T_EQ(mu_orders(), 0);
    T_EQ(mu_count(MU_RIDE), 2);
    T_EQ(mu_count(MU_ARCH), 0);
    T_EQ(mu_count(MU_HIPP), 0);
    T_ASSERT(mu_merge(2));
    mu_done();
}

TEST(wc3_ai_merge, one_hippogryph_makes_one_pair) {
    mu_setup();
    FOR_LOOP(i, 2) mu_unit(MU_ARCH, 0, 200.0f * i, &mu_arch_abil);
    mu_unit(MU_HIPP, 400, 0, &mu_hipp_abil);
    T_ASSERT(!mu_merge(2));
    T_EQ(mu_orders(), 1);
    mu_run();
    T_EQ(mu_count(MU_RIDE), 1);
    T_EQ(mu_count(MU_ARCH), 1);
    T_ASSERT(!mu_merge(2));
    T_EQ(mu_orders(), 0);
    T_ASSERT(mu_merge(1));
    mu_done();
}

/* qty is the rider count the script wants to stand, not the number of pairs to merge on this call. */
TEST(wc3_ai_merge, standing_riders_count_toward_the_request) {
    mu_setup();
    mu_unit(MU_RIDE, -200, 0, NULL);
    FOR_LOOP(i, 2) mu_unit(MU_ARCH, 0, 200.0f * i, &mu_arch_abil);
    FOR_LOOP(i, 2) mu_unit(MU_HIPP, 400, 200.0f * i, &mu_hipp_abil);
    T_ASSERT(mu_merge(1));
    T_EQ(mu_orders(), 0);
    T_ASSERT(!mu_merge(2));
    T_EQ(mu_orders(), 1);
    mu_done();
}

/* Only the Archer carries a couple ability (a map that took Aco3 off its Hippogryph): the Archer casts, and as its
 * Aco2 leaves "Move To Partner" clear, the Hippogryph comes to it. */
TEST(wc3_ai_merge, hippogryph_comes_when_only_the_archer_has_the_ability) {
    edict_t *arch, *hipp;
    mu_setup();
    arch = mu_unit(MU_ARCH, 0, 0, &mu_arch_abil);
    hipp = mu_unit(MU_HIPP, 400, 0, NULL);
    T_ASSERT(!mu_merge(1));
    T_EQ(mu_orders(), 1);
    T_ASSERT(move_is_active_order_walk(hipp) && hipp->goalentity == arch && !move_is_active_order_walk(arch));
    mu_run();
    T_ASSERT(mu_merge(1));
    mu_done();
}

/* The targeted shape (Acoa) has no approach: a partner inside its 100 range merges at once, a farther one does not. */
TEST(wc3_ai_merge, targeted_couple_merges_inside_its_range) {
    edict_t *far_hipp;
    mu_setup();
    mu_unit(MU_ARCH, 0, 0, &mu_targeted_abil);
    far_hipp = mu_unit(MU_HIPP, 400, 0, NULL);
    T_ASSERT(!mu_merge(1));
    T_EQ(mu_count(MU_RIDE), 0);
    mu_unit(MU_HIPP, 60, 0, NULL);
    T_ASSERT(mu_merge(1));    T_EQ(mu_count(MU_RIDE), 1);
    T_ASSERT(far_hipp->inuse);
    mu_done();
}

/* The order is the button's own: without Hippogryph Taming nobody mounts, with it the pair forms. */
TEST(wc3_ai_merge, waits_for_hippogryph_taming) {
    UnitBalance_t const balance = MAKE(UnitBalance_t, .upgrades = "Reht");
    slkTestData_t *rows, *old;
    edict_t *arch, *hipp;
    mu_setup();
    rows = parse_slk_string(MU_RESEARCH_SLK); old = G_SetSLKRows("UpgradeData", rows);
    ((AbilityData_t *)G_AbilityData(MAKEFOURCC('A', 'c', 'o', '2')))->checkDep = true;
    ((AbilityData_t *)G_AbilityData(MAKEFOURCC('A', 'c', 'o', '3')))->checkDep = true;
    arch = mu_unit(MU_ARCH, 0, 0, &mu_arch_abil);
    hipp = mu_unit(MU_HIPP, 400, 0, &mu_hipp_abil);
    arch->data.UnitBalance = hipp->data.UnitBalance = &balance;
    G_SetPlayerTechMaxAllowed(&game.clients[MU_BOT], MU_REHT, 1);
    G_SetPlayerTechResearched(&game.clients[MU_BOT], MU_REHT, 0);
    T_ASSERT(!mu_merge(1));
    T_EQ(mu_orders(), 0);
    G_SetPlayerTechResearched(&game.clients[MU_BOT], MU_REHT, 1);
    T_ASSERT(!mu_merge(1));
    T_EQ(mu_orders(), 1);
    G_SetPlayerTechResearched(&game.clients[MU_BOT], MU_REHT, 0);
    G_SetSLKRows("UpgradeData", old); free_slk_rows(rows);
    mu_done();
}

/* A wave that has left keeps its Archers and Hippogryphs, and so does a unit that is fighting. */
TEST(wc3_ai_merge, leaves_a_departed_wave_and_fighting_units_alone) {
    player_t *player = &game.clients[MU_BOT].ps;
    edict_t *arch, *hipp, *enemy;
    mu_setup();
    arch = mu_unit(MU_ARCH, 0, 0, &mu_arch_abil);
    hipp = mu_unit(MU_HIPP, 400, 0, &mu_hipp_abil);
    G_BotCreateCaptains(player);
    G_BotInitAssault(player);
    G_BotAddAssault(player, 1, MU_ARCH);
    G_BotAddAssault(player, 1, MU_HIPP);
    level.bots[MU_BOT].captains[BOT_CAPTAIN_ATTACK].state = BOT_CAPTAIN_ACTIVE;
    T_ASSERT(!mu_merge(1));
    T_EQ(mu_orders(), 0);
    /* The same two units while the wave is still forming at home may mount. */
    level.bots[MU_BOT].captains[BOT_CAPTAIN_ATTACK].state = BOT_CAPTAIN_FORMING;
    enemy = mu_unit(MU_RIDE, 900, 0, NULL);
    enemy->s.player = 1;
    hipp->combatentity = enemy;
    T_ASSERT(!mu_merge(1));
    T_EQ(mu_orders(), 0);
    hipp->combatentity = NULL;
    T_ASSERT(!mu_merge(1));
    T_EQ(mu_orders(), 1);
    (void)arch;
    mu_done();
}

#endif
