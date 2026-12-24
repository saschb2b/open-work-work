#ifdef BZ_TESTS
/*
 * A Haunted or Entangled Gold Mine has gold of its own (#3338, #3214). In 1.29.2 it starts as a copy of the covered
 * mine's, everything counts on it alone, and the covered mine comes back with it (mine-own-gold.j, mine-hand-back.j). The
 * covered mine held the gold for both here, and CreateBlightedGoldmine took over a Gold Mine that stood at the point.
 */
#include "t_utils.h"

#define MOG_CELLS 64 // pathmap cells per side, 32 world units each, the origin in the middle
#define MOG_SIDE 8 // texels per side of a mine's no-walk middle (PathTextures\16x16Goldmine.tga)

static char const mog_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\nC;X7;K\"Rng1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\n"
    "C;X1;Y3;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K5\nC;X6;K200\n"
    "C;X1;Y4;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K10\nC;X4;K1\n"
    "C;X1;Y5;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K5\n"
    "C;X1;Y6;K\"Aaha\"\nC;X2;K\"Aaha\"\nC;X7;K64\n"
    "E\n";

static UnitAbilities_t const mog_gold = { .abilList = "Agld" }, mog_haunted = { .abilList = "Abgm" };
static UnitAbilities_t const mog_entangled = { .abilList = "Aegm,Aenc" }, mog_harvest = { .abilList = "Aaha" };

typedef struct { slkTestData_t *rows, *old; } mogFix_t; // the ability rows in use and those to put back

static void mog_begin(mogFix_t *fix) {
    fix->rows = parse_slk_string(mog_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    reset_entities();
    setup_test_world();
    level.time = 0;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
}

static void mog_end(mogFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

static edict_t *mog_unit(uint32_t class_id, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, 0, 0);
    unit->data.UnitAbilities = abilities, unit->s.player = player;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    unit->health.value = unit->health.max_value = 1000;
    return unit;
}

/* Kind 0 a Haunted, 1 an Entangled Mine of Player 0 over a Gold Mine with 5000 gold. */
static edict_t *mog_mine(uint32_t kind, edict_t **covered) {
    *covered = mog_unit(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, &mog_gold);
    (*covered)->resources = 5000;
    edict_t *mine = kind ? mog_unit(MAKEFOURCC('e','g','o','l'), 0, &mog_entangled)
                         : mog_unit(MAKEFOURCC('u','g','o','l'), 0, &mog_haunted);
    if (!kind) mine->think = blight_mine_think;
    T_ASSERT(S_MineOverlayBind(mine, *covered));
    return mine;
}

static pathTex_t *mog_footprint(void) {
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + MOG_SIDE * MOG_SIDE * sizeof(color32_t));
    tex->width = tex->height = MOG_SIDE;
    memset(tex->map, 255, MOG_SIDE * MOG_SIDE * sizeof(color32_t));
    return tex;
}

static edict_t *mog_acolyte(edict_t *mine) {
    edict_t *acolyte = mog_unit(MAKEFOURCC('u','a','c','o'), 0, &mog_harvest);
    acolyte->collision = 16, acolyte->unitinfo.MoveSpeed = 220;
    unit_stand(acolyte);
    if (S_AcolyteHarvestOrder(acolyte, mine)) acolyte->currentmove->think(acolyte);
    return acolyte;
}

static bool mog_covered(edict_t const *mine) {
    return (mine->s.renderfx & RF_HIDDEN) && G_UnitHasFlag(mine, UNIT_FLAG_PAUSED);
}

/* Each keeps its own number, and the mine goes on after the covered one was killed or removed. */
TEST(wc3_mine_own_gold, the_covered_mine_and_its_end_do_not_change_the_other) {
    mogFix_t fix;
    FOR_LOOP(removed, 2) {
        edict_t *covered, *mine;
        mog_begin(&fix);
        mine = mog_mine(0, &covered);
        T_EQ(mine->resources, 5000);
        covered->resources = 700;
        T_ASSERT(S_AcolyteHarvestIsActive(mog_acolyte(mine)));
        level.time = 5000;
        blight_mine_think(mine);
        T_EQ(mine->resources, 4990);
        T_EQ(covered->resources, 700);
        if (removed) G_FreeEdict(covered);
        else unit_die(covered, NULL);
        level.time = 10000;
        blight_mine_think(mine);
        T_ASSERT(!M_IsDead(mine));
        T_EQ(mine->resources, 4980);
        T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 20);
        unit_die(mine, NULL); /* nothing left to give back to */
        T_ASSERT(M_IsDead(mine));
        mog_end(&fix);
    }
}

/* The covered mine is back with the other's gold in the frame that one dies or is removed. An empty one takes it along,
 * unseen and with the number it had. */
TEST(wc3_mine_own_gold, the_end_hands_the_gold_back) {
    mogFix_t fix;
    FOR_LOOP(kind, 2) FOR_LOOP(removed, 2) FOR_LOOP(empty, 2) {
        edict_t *covered, *mine;
        mog_begin(&fix);
        mine = mog_mine(kind, &covered);
        mine->resources = empty ? 0 : 1234;
        if (removed) G_FreeEdict(mine);
        else unit_die(mine, NULL);
        T_EQ(M_IsDead(covered), empty);
        T_EQ(!!(covered->s.renderfx & RF_HIDDEN), empty);
        T_ASSERT(!G_UnitHasFlag(covered, UNIT_FLAG_PAUSED));
        T_EQ(covered->resources, empty ? 5000 : 1234);
        mog_end(&fix);
    }
}

/* The mine that is back closes the ground again, also after RemoveUnit, which hides the other one first (#3299). */
TEST(wc3_mine_own_gold, the_mine_that_is_back_closes_the_ground) {
    static uint8_t open[MOG_CELLS * MOG_CELLS];
    vec2_t const middle = { 16.0f, 16.0f };
    mogFix_t fix;
    FOR_LOOP(removed, 2) {
        edict_t *covered, *mine;
        uint8_t flags = 0;
        mog_begin(&fix);
        CM_SetupTestPathmap(MOG_CELLS, MOG_CELLS, open);
        mine = mog_mine(1, &covered);
        mine->pathtex = mog_footprint(), covered->pathtex = mog_footprint();
        mine->s.flags |= EF_BUILDING, covered->s.flags |= EF_BUILDING;
        CM_BakeStaticObstacles();
        T_ASSERT(CM_GetPathingFlagsAt(&middle, &flags) && (flags & CM_PATHING_UNWALKABLE));
        if (removed) G_DeferScriptUnitRemoval(mine), G_RunDeferredFrees();
        else unit_die(mine, NULL);
        T_ASSERT(!(covered->s.renderfx & RF_HIDDEN));
        flags = 0;
        T_ASSERT(CM_GetPathingFlagsAt(&middle, &flags) && (flags & CM_PATHING_UNWALKABLE));
        mog_end(&fix);
    }
}

/* CreateBlightedGoldmine brings a Gold Mine of its own and leaves the one that stands at the point alone. */
TEST(wc3_mine_own_gold, a_scripted_haunted_mine_brings_the_mine_under_it) {
    mogFix_t fix;
    vec2_t const point = { 256, 256 };
    mog_begin(&fix);
    edict_t *standing = mog_unit(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, &mog_gold);
    standing->s.origin2 = point, standing->resources = 3200;
    edict_t *mine = S_CreateBlightedGoldmine(0, &point, 90);
    edict_t *covered = mine && G_GetMineOverlay(mine) ? G_GetMineOverlay(mine)->parent : NULL;
    T_ASSERT(covered && covered != standing);
    if (covered) {
        T_EQ(mine->resources, 12500);
        T_EQ(covered->resources, 12500);
        T_ASSERT(mog_covered(covered));
        T_FEQ(mine->s.angle, DEG2RAD(90.0f), 0.001f);
        T_FEQ(Vector2_distance(&mine->s.origin2, &covered->s.origin2), 0, 0.01f);
    }
    T_EQ(standing->resources, 3200);
    T_ASSERT(!mog_covered(standing));
    mog_end(&fix);
}

/* Loaded in the middle of its 50 life a second, a mine goes on losing them at the same beat. */
TEST(wc3_mine_own_gold, a_save_keeps_a_mine_that_falls_apart) {
    cstring_t const path = Test_TempPath("mine-own-gold.bin");
    mogFix_t fix;
    edict_t *covered;
    mog_begin(&fix);
    edict_t *mine = mog_mine(0, &covered);
    mine->resources = 5;
    T_ASSERT(S_AcolyteHarvestIsActive(mog_acolyte(mine)));
    level.time = 5000;
    blight_mine_think(mine);
    T_FEQ(mine->health.value, 950, 0.01f);
    T_ASSERT(WriteGame(path) && ReadGame(path));
    remove(path);
    mine->data.UnitAbilities = &mog_haunted, covered->data.UnitAbilities = &mog_gold;
    T_EQ(mine->resources, 0);
    T_EQ(covered->resources, 5000);
    level.time = 5900;
    blight_mine_think(mine);
    T_FEQ(mine->health.value, 950, 0.01f);
    level.time = 6000;
    blight_mine_think(mine);
    T_FEQ(mine->health.value, 900, 0.01f);
    mog_end(&fix);
}

/* One that CreateUnit puts on open ground covers nothing and has no gold. Given some, it is worked like any other. */
TEST(wc3_mine_own_gold, a_haunted_mine_on_open_ground_works_once_it_has_gold) {
    mogFix_t fix;
    mog_begin(&fix);
    edict_t *mine = mog_unit(MAKEFOURCC('u','g','o','l'), 0, &mog_haunted);
    T_ASSERT(!S_AcolyteHarvestIsActive(mog_acolyte(mine)));
    mine->resources = 1000;
    T_ASSERT(S_AcolyteHarvestIsActive(mog_acolyte(mine)));
    level.time = 5000;
    blight_mine_think(mine);
    T_EQ(mine->resources, 990);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 10);
    mog_end(&fix);
}
#endif
