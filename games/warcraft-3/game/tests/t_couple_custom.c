#ifdef BZ_TESTS

/* Mount Hippogryph is keyed on the ability's base class (AbilityData `code`), not on the stock rawcodes: a map's own
 * copy of Couple Instant (`Acoi`), of the targeted couple (`Acoa`) or of Dismount (`Adec`) works from the command card
 * with the unit types its own row authors. "Move To Partner" (DataB, WESTRING_AEVAL_COA2) on the casting row says
 * which unit walks: 1.29.2 sets it on the Hippogryph's Aco3 and leaves it 0 on the Archer's Aco2, so the Hippogryph
 * goes to the Archer whichever of the two is ordered. The fixture has no Night Elf units: a Peasant stands in for the
 * Archer, a Grunt for the Hippogryph and a Footman (the one fixture unit whose balance row gives a spawned unit hit
 * points) for the rider. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "shared/test.h"

#define CC_ARCH MAKEFOURCC('h', 'p', 'e', 'a') // unit; the Archer's stand-in
#define CC_HIPP MAKEFOURCC('o', 'g', 'r', 'u') // unit; the Hippogryph's stand-in
#define CC_RIDE MAKEFOURCC('h', 'f', 'o', 'o') // unit; the rider's stand-in
#define CC_XCI1 MAKEFOURCC('X', 'c', 'i', '1') // rawcode; a map's own Couple Instant (code Acoi)
#define CC_XCA1 MAKEFOURCC('X', 'c', 'a', '1') // rawcode; a map's own targeted couple (code Acoa)
#define CC_XDC1 MAKEFOURCC('X', 'd', 'c', '1') // rawcode; a map's own Dismount (code Adec)
#define CC_ACO2 MAKEFOURCC('A', 'c', 'o', '2') // rawcode; stock Couple Instant on the Archer, DataB 0
#define CC_ACO3 MAKEFOURCC('A', 'c', 'o', '3') // rawcode; stock Couple Instant on the Hippogryph, DataB 1
#define CC_BOT 2 // player slot; the computer player of the AI test
#define CC_FRAMES 200 // frames; 20 s, several times what a 270-speed unit needs for the 400 units between a pair

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Aco2/Aco3 as 1.29.2 authors them (Area 900, Cool 30, vuln,invu, DataB 0 on the Archer's row, 1 on the
 * Hippogryph's) with the stand-in unit types, and three custom rows on the other base classes. */
#define CC_SLK \
    "ID;PWXL;N;EBB;Y6;X11\n" \
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\n" \
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"UnitID1\"\n" \
    "C;Y1;X11;K\"Rng1\"\n" \
    "C;Y2;X1;K\"Aco2\"\nC;Y2;X2;K\"Acoi\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"vuln,invu\"\nC;Y2;X5;K\"0\"\n" \
    "C;Y2;X6;K\"30\"\nC;Y2;X7;K\"900\"\nC;Y2;X8;K\"ogru\"\nC;Y2;X9;K\"0\"\nC;Y2;X10;K\"hfoo\"\nC;Y2;X11;K\"99999\"\n" \
    "C;Y3;X1;K\"Aco3\"\nC;Y3;X2;K\"Acoi\"\nC;Y3;X3;K\"1\"\nC;Y3;X4;K\"vuln,invu\"\nC;Y3;X5;K\"0\"\n" \
    "C;Y3;X6;K\"30\"\nC;Y3;X7;K\"900\"\nC;Y3;X8;K\"hpea\"\nC;Y3;X9;K\"1\"\nC;Y3;X10;K\"hfoo\"\nC;Y3;X11;K\"0\"\n" \
    "C;Y4;X1;K\"Xci1\"\nC;Y4;X2;K\"Acoi\"\nC;Y4;X3;K\"1\"\nC;Y4;X4;K\"vuln,invu\"\nC;Y4;X5;K\"0\"\n" \
    "C;Y4;X6;K\"30\"\nC;Y4;X7;K\"900\"\nC;Y4;X8;K\"ogru\"\nC;Y4;X9;K\"1\"\nC;Y4;X10;K\"hfoo\"\nC;Y4;X11;K\"0\"\n" \
    "C;Y5;X1;K\"Xca1\"\nC;Y5;X2;K\"Acoa\"\nC;Y5;X3;K\"1\"\nC;Y5;X4;K\"_\"\nC;Y5;X5;K\"0\"\n" \
    "C;Y5;X6;K\"0\"\nC;Y5;X8;K\"ogru\"\nC;Y5;X10;K\"hfoo\"\nC;Y5;X11;K\"100\"\n" \
    "C;Y6;X1;K\"Xdc1\"\nC;Y6;X2;K\"Adec\"\nC;Y6;X3;K\"1\"\nC;Y6;X4;K\"_\"\nC;Y6;X5;K\"0\"\n" \
    "C;Y6;X6;K\"30\"\nC;Y6;X8;K\"hpea\"\nC;Y6;X9;K\"ogru\"\nE\n"

static UnitAbilities_t const cc_xci1 = { .abilList = "Xci1" }, cc_xca1 = { .abilList = "Xca1" };
static UnitAbilities_t const cc_xdc1 = { .abilList = "Xdc1" };
static UnitAbilities_t const cc_aco2 = { .abilList = "Aco2" }, cc_aco3 = { .abilList = "Aco3" };
static slkTestData_t *cc_rows, *cc_old;

static void cc_setup(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(level.bots + CC_BOT, 0, sizeof(level.bots[CC_BOT]));
    level.bots[CC_BOT].player = &game.clients[CC_BOT].ps;
    game.clients[CC_BOT].ps.number = CC_BOT;
    cc_rows = parse_slk_string(CC_SLK); cc_old = G_SetSLKRows("AbilityData", cc_rows);
}

static void cc_done(void) {
    G_SetSLKRows("AbilityData", cc_old); free_slk_rows(cc_rows);
}

static edict_t *cc_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abil) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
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

static uint32_t cc_count(uint32_t class_id) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id && ent->health.value > 0) n++;
    return n;
}

static bool cc_walks(edict_t const *unit) {
    return S_CoupleActive(unit) && unit->currentmove->travel;
}

/* The pairs on their way: each has one unit that walks. */
static uint32_t cc_orders(void) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && cc_walks(ent)) n++;
    return n;
}

static void cc_run(void) {
    FOR_LOOP(i, CC_FRAMES) {
        if (!cc_orders()) break;
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* The player's command-card press of `code` on `unit`, through the same spell_cmd a client's click reaches. */
static void cc_press(edict_t *unit, uint32_t code) {
    edict_t *controller = &g_edicts[0];
    controller->client = &game.clients[0];
    controller->inuse = true;
    controller->client->connected = true;
    controller->client->ps.number = 0;
    controller->client->menu.ability_code = code;
    G_SelectEntity(controller->client, unit);
    spell_cmd(controller);
}

TEST(wc3_couple_custom, base_class_resolves_custom_copies) {
    cc_setup();
    T_EQ(S_AbilityItem(CC_XCI1).ability->proc, CAbilityCoupleInstant);
    T_NOT_NULL(S_SpellAbilityForCode(CC_XCI1));
    T_NOT_NULL(S_SpellAbilityForCode(CC_XCA1));
    T_NOT_NULL(S_SpellAbilityForCode(CC_XDC1));
    cc_done();
}

/* A custom Couple Instant with its own unit types and "Move To Partner" set: the caster walks and the two become the
 * row's resulting unit. */
TEST(wc3_couple_custom, custom_instant_copy_merges_for_a_player) {
    edict_t *arch, *hipp;
    cc_setup();
    arch = cc_unit(CC_ARCH, 0, 0, 0, &cc_xci1);
    hipp = cc_unit(CC_HIPP, 400, 0, 0, NULL);
    cc_press(arch, CC_XCI1);
    T_EQ(cc_orders(), 1);
    T_ASSERT(arch->goalentity == hipp && cc_walks(arch));
    cc_run();
    T_ASSERT(M_IsDead(arch) && M_IsDead(hipp));
    T_EQ(cc_count(CC_RIDE), 1);
    cc_done();
}

/* Aco2 leaves "Move To Partner" at 0: the Archer orders the mount and its Hippogryph comes to it. The rider appears where
 * the Hippogryph stands then, as in 1.29.2 (#3079); it did where the unit with the order stood. */
TEST(wc3_couple_custom, stock_archer_row_sends_the_hippogryph) {
    edict_t *arch, *hipp;
    cc_setup();
    arch = cc_unit(CC_ARCH, 0, 0, 0, &cc_aco2);
    hipp = cc_unit(CC_HIPP, 400, 0, 0, &cc_aco3);
    cc_press(arch, CC_ACO2);
    T_EQ(cc_orders(), 1);
    T_ASSERT(hipp->goalentity == arch && cc_walks(hipp));
    T_ASSERT(!cc_walks(arch));
    cc_run();
    T_ASSERT(M_IsDead(arch) && M_IsDead(hipp));
    T_EQ(cc_count(CC_RIDE), 1);
    FILTER_EDICTS(ride, ride->inuse && ride->class_id == CC_RIDE)
        T_FEQ(Vector2_distance(&ride->s.origin2, &hipp->s.origin2), 0.0f, 1.0f);
    T_FEQ(Vector2_distance(&arch->s.origin2, &hipp->s.origin2), 54.0f, 15.0f); /* 1.29.2's merged 64 to 88 apart */
    cc_done();
}

/* Aco3 sets "Move To Partner": the Hippogryph ordered to pick up its Archer walks itself, as before. */
TEST(wc3_couple_custom, stock_hippogryph_row_walks_itself) {
    edict_t *arch, *hipp;
    cc_setup();
    arch = cc_unit(CC_ARCH, 0, 0, 0, &cc_aco2);
    hipp = cc_unit(CC_HIPP, 400, 0, 0, &cc_aco3);
    cc_press(hipp, CC_ACO3);
    T_EQ(cc_orders(), 1);
    T_ASSERT(hipp->goalentity == arch && cc_walks(hipp));
    T_ASSERT(!S_CoupleActive(arch));
    cc_run();
    T_EQ(cc_count(CC_RIDE), 1);
    cc_done();
}

/* A custom copy of the targeted couple (code Acoa) takes the nearest partner its row names, within its Rng. */
TEST(wc3_couple_custom, custom_targeted_copy_merges_with_nearest_partner) {
    edict_t *arch, *near, *far;
    cc_setup();
    arch = cc_unit(CC_ARCH, 0, 0, 0, &cc_xca1);
    far = cc_unit(CC_HIPP, 90, 0, 0, NULL);
    near = cc_unit(CC_HIPP, 60, 0, 0, NULL);
    cc_press(arch, CC_XCA1);
    T_ASSERT(M_IsDead(arch) && M_IsDead(near) && !M_IsDead(far));
    T_EQ(cc_count(CC_RIDE), 1);
    cc_done();
}

/* A custom copy of Dismount (code Adec) splits the rider into the two unit types its own row names. */
TEST(wc3_couple_custom, custom_dismount_copy_splits_the_rider) {
    edict_t *ride;
    cc_setup();
    ride = cc_unit(CC_RIDE, 0, 0, 0, &cc_xdc1);
    cc_press(ride, CC_XDC1);
    T_ASSERT(M_IsDead(ride));
    T_EQ(cc_count(CC_RIDE), 0);
    FILTER_EDICTS(ent, ent->inuse && (ent->class_id == CC_ARCH || ent->class_id == CC_HIPP)) T_EQ(ent->s.player, 0);
    T_EQ((int)S_SpellDataId(CC_XDC1, 1, 1), (int)CC_ARCH);
    T_EQ((int)S_SpellDataId(CC_XDC1, 1, 2), (int)CC_HIPP);
    cc_done();
}

/* The AI's MergeUnits finds a custom copy from the units' data and mounts with it. */
TEST(wc3_couple_custom, computer_merges_with_a_custom_copy) {
    edict_t *arch, *hipp;
    cc_setup();
    arch = cc_unit(CC_ARCH, 0, 0, CC_BOT, &cc_xci1);
    hipp = cc_unit(CC_HIPP, 400, 0, CC_BOT, NULL);
    T_ASSERT(!G_BotMergeUnits(&game.clients[CC_BOT].ps, 1, CC_ARCH, CC_HIPP, CC_RIDE));
    T_EQ(cc_orders(), 1);
    cc_run();
    T_ASSERT(M_IsDead(arch) && M_IsDead(hipp));
    T_ASSERT(G_BotMergeUnits(&game.clients[CC_BOT].ps, 1, CC_ARCH, CC_HIPP, CC_RIDE));
    cc_done();
}

#endif
