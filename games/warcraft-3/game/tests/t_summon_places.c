#ifdef BZ_TESTS
/*
 * t_summon_places.c - where a summoned unit stands and which way it faces (#3110).
 *
 * 1.29.2 puts a summon ahead of its caster, as far as the row's Area says (200 in nearly every stock row), lets the
 * free-spot search move it off what stands there, and turns it as the caster faces; a Wand of Illusion does the same
 * from its target, and its illusion is already standing on that point when the search runs, so it always moves
 * (tools/parity/probes/summon-spots.j; the expected spots below are that probe's). The engine searched a ring round the
 * caster sized by the new unit's selection circle, which began in the south-west, reached hundreds of units away beside
 * trees, and left every summon facing south.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SMP(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SMP_NEAR 0.5f // world units; the float error of cosf and sinf at 200, far below a pathing cell
#define SMP_EAST 0.0f
#define SMP_NORTH ((float)M_PI / 2)
#define SMP_CELLS 64 // pathing cells; each side of setup_test_world's map, 32 units a cell from -1024
#define SMP_MOST 8 // units; the Book of the Dead's eight are the largest summon here

/* Stock-shaped rows with the fixture's units: a Peasant (collision 16) stands in for the summons.
 * A0WE and A0OW are map copies with an Area and, for the Scout, a unit of their own. */
static char const smp_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y17;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"UnitID1\"\nC;X11;K\"Area1\"\nC;X12;K\"DataF1\"\n"
    "C;X1;Y2;K\"AIil\"\nC;X2;K\"AIil\"\nC;X3;K1\nC;X4;K\"ground,air,friend,self\"\nC;X5;K60\nC;X6;K0\nC;X7;K2\nC;X11;K200\n"
    "C;X1;Y3;K\"AOsf\"\nC;X2;K\"AOsf\"\nC;X3;K1\nC;X5;K60\nC;X7;K2\nC;X10;K\"hpea\"\nC;X11;K200\n"
    "C;X1;Y4;K\"ANsg\"\nC;X2;K\"ANsg\"\nC;X3;K1\nC;X5;K60\nC;X6;K1\nC;X10;K\"hpea\"\nC;X11;K200\n"
    "C;X1;Y5;K\"AHwe\"\nC;X2;K\"AHwe\"\nC;X3;K1\nC;X5;K60\nC;X6;K1\nC;X10;K\"hpea\"\nC;X11;K200\n"
    "C;X1;Y6;K\"A0WE\"\nC;X2;K\"AHwe\"\nC;X3;K1\nC;X5;K60\nC;X6;K2\nC;X10;K\"hpea\"\nC;X11;K328\n"
    "C;X1;Y7;K\"AEst\"\nC;X2;K\"AEst\"\nC;X3;K1\nC;X5;K60\nC;X6;K1\nC;X10;K\"hpea\"\nC;X11;K200\n"
    "C;X1;Y8;K\"A0OW\"\nC;X2;K\"AEst\"\nC;X3;K1\nC;X5;K60\nC;X6;K1\nC;X10;K\"opeo\"\nC;X11;K328\n"
    "C;X1;Y9;K\"AHpx\"\nC;X2;K\"AHpx\"\nC;X3;K1\nC;X6;K1\nC;X10;K\"hpea\"\nC;X11;K200\n"
    "C;X1;Y10;K\"AIfs\"\nC;X2;K\"AIfs\"\nC;X3;K1\nC;X5;K60\nC;X6;K2\nC;X7;K2\nC;X8;K\"hpea\"\nC;X9;K\"opeo\"\nC;X11;K200\n"
    "C;X1;Y11;K\"AEsv\"\nC;X2;K\"AEsv\"\nC;X3;K1\nC;X5;K60\nC;X6;K1\nC;X10;K\"hpea\"\nC;X11;K200\n"
    "C;X1;Y12;K\"ANef\"\nC;X2;K\"ANef\"\nC;X3;K1\nC;X5;K60\nC;X6;K\"hpea,opeo,otrb\"\nC;X11;K128\n"
    "C;X1;Y13;K\"ANdp\"\nC;X2;K\"ANdp\"\nC;X3;K1\nC;X5;K1\nC;X6;K\"hpea\"\nC;X7;K1\nC;X8;K1\n"
    "C;X1;Y14;K\"ANlm\"\nC;X2;K\"ANlm\"\nC;X3;K1\nC;X5;K60\nC;X6;K1\nC;X7;K0\nC;X8;K1\nC;X9;K0\nC;X10;K\"hpea\"\nC;X11;K200\nC;X12;K1\n"
    "C;X1;Y15;K\"ANin\"\nC;X2;K\"ANin\"\nC;X3;K1\nC;X5;K2\nC;X6;K0\nC;X7;K60\nC;X8;K0\nC;X10;K\"hpea\"\nC;X11;K250\n"
    "C;X1;Y16;K\"AUin\"\nC;X2;K\"AUin\"\nC;X3;K1\nC;X5;K2\nC;X6;K0\nC;X7;K60\nC;X8;K0.1\nC;X10;K\"hpea\"\nC;X11;K250\n"
    "C;X1;Y17;K\"AEfn\"\nC;X2;K\"AEfn\"\nC;X3;K1\nC;X5;K60\nC;X6;K2\nC;X10;K\"hpea\"\nC;X11;K150\nE\n";

static uint8_t smp_open[SMP_CELLS * SMP_CELLS], smp_wood[SMP_CELLS * SMP_CELLS];

void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);

typedef struct { slkTestData_t *rows, *old; edict_t *caster; } smpWorld_t;

static edict_t *smp_unit(uint32_t id, float x, float y, float facing) {
    edict_t *unit = SP_SpawnAtLocation(id, 0, &MAKE(vec2_t, x, y));
    T_NOT_NULL(unit);
    if (!unit) return NULL;
    unit->s.angle = unit->facing = facing;
    unit->health.value = unit->health.max_value = 300.0f;
    return unit;
}

/* Player 0's Peasant at the world's centre, which is a corner of the pathing cells, as the probe's caster was. */
static smpWorld_t smp_begin(float facing) {
    smpWorld_t w = { parse_slk_string(smp_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    w.caster = smp_unit(SMP('h','p','e','a'), 0, 0, facing);
    return w;
}

static void smp_end(smpWorld_t *w) {
    reset_entities();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* Run CODE's procedure as the cast pipeline does at EFFECT and collect the units it made, in the order it made them. */
static uint32_t smp_cast(edict_t *caster, uint32_t code, spellTarget_t target, edict_t **made) {
    abilityitem_t item = S_AbilityItem(code);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &target);
    uint32_t const before = level.edict_serial;
    uint32_t count = 0;
    T_NOT_NULL(item.ability);
    if (!item.ability) return 0;
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &call));
    FILTER_EDICTS(ent, (ent->svflags & SVF_MONSTER) && ent->serial > before && count < SMP_MOST) {
        uint32_t at = count++;
        for (; at && made[at - 1]->serial > ent->serial; at--) made[at] = made[at - 1];
        made[at] = ent;
    }
    return count;
}

static void smp_stands(edict_t const *unit, float x, float y, float facing) {
    T_FEQ(unit->s.origin2.x, x, SMP_NEAR);
    T_FEQ(unit->s.origin2.y, y, SMP_NEAR);
    T_FEQ(unit->s.origin.x, unit->s.origin2.x, 0.01f);
    T_FEQ(unit->s.origin.y, unit->s.origin2.y, 0.01f);
    T_FEQ(unit->facing, facing, 0.01f);
    T_FEQ(unit->s.angle, facing, 0.01f);
}

/* A wood from 64 ahead of the world's centre to 512 and 384 to each side, as the probe's trees block it. */
static void smp_plant(bool north) {
    FOR_LOOP(y, SMP_CELLS) FOR_LOOP(x, SMP_CELLS) {
        int const ahead = (int)(north ? y : x) - SMP_CELLS / 2, side = (int)(north ? x : y) - SMP_CELLS / 2;
        smp_wood[y * SMP_CELLS + x] = ahead >= 2 && ahead < 16 && side >= -12 && side < 12 ? WC3_PATH_UNWALKABLE : 0;
    }
    CM_SetupTestPathmap(SMP_CELLS, SMP_CELLS, smp_wood);
}

static void smp_wand(uint32_t id, float facing, float x, float y, bool wood) {
    smpWorld_t w = smp_begin(0);
    edict_t *made[SMP_MOST], *target;
    if (wood) smp_plant(facing == SMP_NORTH);
    G_FreeEdict(w.caster);
    target = smp_unit(id, 0, 0, facing);
    w.caster = smp_unit(SMP('h','p','e','a'), -420, 0, 0);
    if (target && w.caster) {
        spellTarget_t const st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
        uint32_t const count = smp_cast(w.caster, SMP('A','I','i','l'), st, made);
        T_EQ(count, 1);
        if (count) smp_stands(made[0], x, y, facing);
    }
    CM_SetupTestPathmap(SMP_CELLS, SMP_CELLS, smp_open);
    smp_end(&w);
}

/* The probe's wand-peasant and wand-face90. */
TEST(wc3_summon_places, the_wands_illusion_stands_beside_the_point_ahead_of_its_target) {
    smp_wand(SMP('h','p','e','a'), SMP_EAST, 176, -48, false);
    smp_wand(SMP('h','p','e','a'), SMP_NORTH, -16, 144, false);
}

/* The reported case: beside trees the illusion stood about 700 away. The probe's wand-wood and wand-wood-face90; the
 * first lies beside the corner of the search's fifth ring, where the spell's other summons stand. */
TEST(wc3_summon_places, the_wands_illusion_stays_beside_a_target_at_a_wood) {
    smp_wand(SMP('h','p','e','a'), SMP_EAST, 48, 144, true);
    smp_wand(SMP('h','p','e','a'), SMP_NORTH, -112, 48, true);
}

/* One summon on the point itself, whatever the spell. */
static void smp_ahead(cstring_t alias, float facing, float x, float y) {
    smpWorld_t w = smp_begin(facing);
    edict_t *made[SMP_MOST];
    uint32_t const count = smp_cast(w.caster, FS_SLKKey(alias), MAKE(spellTarget_t, .type = SPELL_TARGET_NONE), made);
    T_EQ(count, 1);
    if (count) smp_stands(made[0], x, y, facing);
    smp_end(&w);
}

TEST(wc3_summon_places, a_summon_stands_ahead_of_its_caster_and_faces_as_it_does) {
    static cstring_t const spells[] = { "ANsg", "AHwe", "AEst", "AHpx", "AEsv" };
    FOR_LOOP(i, sizeof(spells) / sizeof(*spells)) {
        smp_ahead(spells[i], SMP_EAST, 200, 0);
        smp_ahead(spells[i], SMP_NORTH, 0, 200);
        smp_ahead(spells[i], DEG2RAD(215.0f), -163.8f, -114.7f);
    }
}

/* A map's Scout kept its own name and summoned the stock row's Owl. */
TEST(wc3_summon_places, a_copied_scout_reads_its_own_row) {
    smpWorld_t w = smp_begin(SMP_EAST);
    edict_t *made[SMP_MOST];
    uint32_t const count = smp_cast(w.caster, FS_SLKKey("A0OW"), MAKE(spellTarget_t, .type = SPELL_TARGET_NONE), made);
    T_EQ(count, 1);
    if (count) {
        T_EQ(made[0]->class_id, SMP('o','p','e','o'));
        T_EQ(made[0]->summon_ability, FS_SLKKey("A0OW"));
        smp_stands(made[0], 328, 0, SMP_EAST);
    }
    smp_end(&w);
}

/* Several summons ask for the same point: the search puts the next ones round the first (the probe's wolves and, for
 * the first four units, its Book of the Dead). */
TEST(wc3_summon_places, further_summons_stand_round_the_first) {
    smpWorld_t w = smp_begin(SMP_EAST);
    edict_t *made[SMP_MOST];
    spellTarget_t const none = MAKE(spellTarget_t, .type = SPELL_TARGET_NONE);
    uint32_t count = smp_cast(w.caster, SMP('A','O','s','f'), none, made);
    T_EQ(count, 2);
    if (count == 2) smp_stands(made[0], 200, 0, SMP_EAST), smp_stands(made[1], 176, -48, SMP_EAST);
    smp_end(&w);
    w = smp_begin(SMP_EAST);
    count = smp_cast(w.caster, FS_SLKKey("A0WE"), none, made);
    T_EQ(count, 2);
    if (count == 2) smp_stands(made[0], 328, 0, SMP_EAST), smp_stands(made[1], 304, -48, SMP_EAST);
    smp_end(&w);
    w = smp_begin(SMP_NORTH);
    count = smp_cast(w.caster, SMP('A','I','f','s'), none, made);
    T_EQ(count, 4);
    if (count == 4) {
        smp_stands(made[0], 0, 200, SMP_NORTH), smp_stands(made[1], -16, 144, SMP_NORTH);
        smp_stands(made[2], 48, 144, SMP_NORTH), smp_stands(made[3], 80, 208, SMP_NORTH);
        T_EQ(made[1]->class_id, SMP('h','p','e','a'));
        T_EQ(made[2]->class_id, SMP('o','p','e','o'));
    }
    smp_end(&w);
}

/* Storm, Earth, And Fire: the first of DataA stands Area to the hero's left, the others a third of a turn clockwise
 * each (the probe's split-face90 and split-face215). */
TEST(wc3_summon_places, the_split_stands_round_the_hero_from_its_left) {
    smpWorld_t w = smp_begin(SMP_NORTH);
    edict_t *made[SMP_MOST];
    uint32_t const count = smp_cast(w.caster, SMP('A','N','e','f'), MAKE(spellTarget_t, .type = SPELL_TARGET_NONE), made);
    T_EQ(count, 3);
    if (count == 3) {
        smp_stands(made[0], -128, 0, SMP_NORTH);
        smp_stands(made[1], 64, 110.9f, SMP_NORTH);
        smp_stands(made[2], 64, -110.9f, SMP_NORTH);
    }
    smp_end(&w);
}

/* The Dark Portal's troops step out at its point and face as the caster does (the probe's portal-north). They stood
 * round the caster. */
TEST(wc3_summon_places, a_portal_lets_its_troops_out_at_its_point) {
    smpWorld_t w = smp_begin(SMP_NORTH);
    edict_t *made[SMP_MOST];
    spellTarget_t const at = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 0, 300 });
    uint32_t const count = smp_cast(w.caster, SMP('A','N','d','p'), at, made);
    T_EQ(count, 1);
    if (count) smp_stands(made[0], 0, 300, SMP_NORTH);
    smp_end(&w);
}

static edict_t *smp_tree(float x, float y) {
    edict_t *tree = G_Spawn();
    tree->class_id = tree->s.class_id = SMP('B','0','0','X');
    tree->s.origin = MAKE(vec3_t, x, y, 0), tree->s.origin2 = MAKE(vec2_t, x, y), tree->s.scale = 1.0f;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 200.0f;
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1; // no drops
    return tree;
}

/* Force of Nature fells every tree in its area, however few Treants it makes, and these stand at the point of the cast
 * and the free spots round it, facing south (the probe's treants). One tree fell for each, and it stood in its place. */
TEST(wc3_summon_places, the_treants_stand_at_the_point_and_not_at_their_trees) {
    smpWorld_t w = smp_begin(SMP_NORTH);
    edict_t *made[SMP_MOST], *near[] = { smp_tree(256, 0), smp_tree(384, 0), smp_tree(256, 128) }, *far = smp_tree(384, 128);
    spellTarget_t const at = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 300, 0 });
    uint32_t count;
    count = smp_cast(w.caster, SMP('A','E','f','n'), at, made);
    T_EQ(count, 2);
    if (count == 2) smp_stands(made[0], 300, 0, -SMP_NORTH), smp_stands(made[1], 272, -48, -SMP_NORTH);
    FOR_LOOP(i, 3) T_ASSERT(G_GetDestructable(near[i])->dead);
    T_ASSERT(!G_GetDestructable(far)->dead);
    smp_end(&w);
}

/* An Infernal faces as its caster does, the Dreadlord's already in its SUMMON event (inferno-north, dreadlord-north). */
TEST(wc3_summon_places, an_infernal_faces_as_its_caster) {
    static cstring_t const spells[] = { "ANin", "AUin" };
    FOR_LOOP(i, sizeof(spells) / sizeof(*spells)) {
        smpWorld_t w = smp_begin(SMP_NORTH);
        edict_t *made[SMP_MOST];
        spellTarget_t const at = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 0, 300 });
        uint32_t const count = smp_cast(w.caster, FS_SLKKey(spells[i]), at, made);
        T_EQ(count, 1);
        if (count) smp_stands(made[0], 0, 300, SMP_NORTH);
        smp_end(&w);
    }
}

/* A Lava Spawn's copy stands Area ahead of the one that split, not of the hero (the probe's lava-split). */
TEST(wc3_summon_places, a_split_lava_spawn_stands_ahead_of_its_parent) {
    smpWorld_t w = smp_begin(SMP_EAST);
    edict_t *made[SMP_MOST], *copy = NULL;
    uint32_t const count = smp_cast(w.caster, SMP('A','N','l','m'), MAKE(spellTarget_t, .type = SPELL_TARGET_NONE), made);
    T_EQ(count, 1);
    if (count) {
        smp_stands(made[0], 200, 0, SMP_EAST);
        made[0]->s.angle = made[0]->facing = SMP_NORTH;
        S_LavaSpawnAttackHit(made[0]);
        FOR_LOOP(i, 3) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        FILTER_EDICTS(ent, (ent->svflags & SVF_MONSTER) && ent != made[0] && ent->summon_ability == SMP('A','N','l','m')) copy = ent;
        T_NOT_NULL(copy);
        if (copy) smp_stands(copy, 200, 200, SMP_NORTH);
    }
    smp_end(&w);
}
#endif
