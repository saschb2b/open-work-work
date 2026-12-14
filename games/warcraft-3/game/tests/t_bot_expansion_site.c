#ifdef BZ_TESTS
/*
 * Where a Town Hall may stand by a Gold Mine and where a computer's expansion puts it (#1605). 1.29.2 took trigger build
 * orders of a Town Hall 768 from a Gold Mine's centre on an axis and 770.7 off it ((576,512)), and refused them at 749.1
 * ((704,256)), 746.4 ((640,384)) and 724.1 ((512,512)); OWW took any site 512 away. With the stock human.ai expanding
 * at once on Plunder Isle, 1.29.2's hall stood at (-576,-512) off mine (1920,2752) and (512,576) off mine
 * (-1856,-2944), where trees blocked every site 768 straight off the mine and (768,64)-like ones: the nearest 64-grid
 * site, of two as near the one of lower x. OWW scanned 32-unit rings from 544 out and took the first site.
 */
#include "../g_local.h"
#include "t_bot_town.h"

#define BES_FAR 770.7f // world units; |(576,512)| and |(768,64)|, the nearest sites 1.29.2 took off an axis
#define BES_EPS 0.01f // world units; sites are exact multiples of 64

/* The tree line of bhk_install and a tree (two cells square) on each axis 768 from the mine at MX,MY, which blocks the
 * sites 768 and (768,64)-like off it as Plunder Isle's trees did, but not (576,512)-like ones. */
static void bes_axis_trees(float mx, float my) {
    static uint8_t trees[BHK_CELLS * BHK_CELLS];
    vec2_t const axes[] = { { 768, 0 }, { -768, 0 }, { 0, 768 }, { 0, -768 } };
    memset(trees, 0, sizeof(trees));
    for (int32_t y = 0; y < (BHK_WALL_TOP - BHK_ORIGIN) / BHK_CELL; y++)
        FOR_LOOP(x, 2) trees[(BHK_WALL_X - BHK_ORIGIN) / BHK_CELL + x + y * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    FOR_LOOP(i, 4) FOR_LOOP(dx, 2) FOR_LOOP(dy, 2) {
        int32_t const cx = (int32_t)(mx + axes[i].x - BHK_ORIGIN) / BHK_CELL - 1 + (int32_t)dx;
        int32_t const cy = (int32_t)(my + axes[i].y - BHK_ORIGIN) / BHK_CELL - 1 + (int32_t)dy;
        if (cx >= 0 && cy >= 0 && cx < BHK_CELLS && cy < BHK_CELLS) trees[cx + cy * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    }
    CM_SetupTestPathmap(BHK_CELLS, BHK_CELLS, trees);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {BHK_ORIGIN, BHK_ORIGIN},
        .max = {BHK_ORIGIN + BHK_CELLS * BHK_CELL, BHK_ORIGIN + BHK_CELLS * BHK_CELL}));
}

/* A Town Hall 749.1 from a mine is too close, as 1.29.2 refused it; 768 on an axis and 770.7 off it, it stands. */
TEST(wc3_bot_expansion_site, town_hall_keeps_1_29_2s_distance_from_a_gold_mine) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);
    vec2_t const m = mine->s.origin2;
    vec2_t const near = { m.x - 704.0f, m.y - 256.0f }, axis = { m.x, m.y - 768.0f }, far = { m.x - 576.0f, m.y - 512.0f };

    T_FEQ(Vector2_distance(&far, &m), BES_FAR, 0.1f);
    T_EQ(G_EvaluateBuildPlacement(worker, BHK_HALL, &near, NULL), PLACE_TOO_CLOSE_TO_GOLD_MINE);
    T_EQ(G_EvaluateBuildPlacement(worker, BHK_HALL, &axis, NULL), PLACE_OK);
    T_EQ(G_EvaluateBuildPlacement(worker, BHK_HALL, &far, NULL), PLACE_OK);
    bhk_restore(f);
}

/* SetExpansion on open ground goes 768 straight off the mine: of (0,768), (0,-768) and (768,0) the lower x, then the
 * lower y; (-768,0) is in the tree line. */
TEST(wc3_bot_expansion_site, set_expansion_goes_768_straight_off_the_mine) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);

    T_ASSERT(G_BotSetExpansion(f.player, worker, BHK_HALL));
    T_EQ(worker->orders->build_project, BHK_HALL);
    T_NOT_NULL(worker->goalentity);
    if (worker->goalentity) {
        T_FEQ(worker->goalentity->s.origin2.x, mine->s.origin2.x, BES_EPS);
        T_FEQ(worker->goalentity->s.origin2.y, mine->s.origin2.y - 768.0f, BES_EPS);
    }
    bhk_restore(f);
}

/* With trees on the axes, as by Plunder Isle's expansions, the Peasant goes to (-576,-512) off the mine: of the eight
 * (576,512)-like sites 770.7 away the lower x, then the lower y. */
TEST(wc3_bot_expansion_site, set_expansion_takes_the_nearest_site_of_lower_x) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);

    bes_axis_trees(mine->s.origin2.x, mine->s.origin2.y);
    T_ASSERT(G_BotSetExpansion(f.player, worker, BHK_HALL));
    T_EQ(worker->orders->build_project, BHK_HALL);
    T_NOT_NULL(worker->goalentity);
    if (worker->goalentity) {
        T_FEQ(worker->goalentity->s.origin2.x, mine->s.origin2.x - 576.0f, BES_EPS);
        T_FEQ(worker->goalentity->s.origin2.y, mine->s.origin2.y - 512.0f, BES_EPS);
    }
    bhk_restore(f);
}

#endif
