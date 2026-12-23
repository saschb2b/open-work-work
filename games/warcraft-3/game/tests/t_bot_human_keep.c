#ifdef BZ_TESTS
/*
 * A Human computer stopped building at minute 10 of a Lost Temple game: 49 of 54 food, no House, no Keep, and gold
 * piling up to 7000. human.ai asks BasicExpansion(c_mines < 2, TOWN_HALL) once its mine runs low, and common.ai's
 * StartExpansion ends with "return SetExpansion(peon, hall)": a false ends OneBuildLoop's pass, so nothing after the
 * expansion (the House the food asks for, the Keep, the army) is ever asked. Once the expansion's creeps were dead,
 * GetExpansionFoe was null and SetExpansion was called every two seconds; it took a site only on a straight walkable
 * line from the Peasant in the main base, 4000 units away behind trees and cliffs, so there was none.
 */
#include "../g_local.h"
#include "t_bot_town.h"

/* StartExpansion's SetExpansion(peon, TOWN_HALL) with the expansion behind trees: the Peasant is sent round them to
 * a site by the mine, and the build pass goes on. */
TEST(wc3_bot_human_keep, set_expansion_sends_the_peasant_to_a_mine_behind_trees) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);

    T_ASSERT(G_BotSetExpansion(f.player, worker, BHK_HALL));
    T_EQ(worker->orders->build_project, BHK_HALL);
    T_NOT_NULL(worker->goalentity);
    if (worker->goalentity) {
        float const dist = Vector2_distance(&worker->goalentity->s.origin2, &mine->s.origin2);
        T_ASSERT(dist >= WC3_GOLD_MINE_MIN_DISTANCE && dist <= BHK_SITE_REACH);
        T_ASSERT(worker->goalentity->s.origin2.x > BHK_WALL_X); /* the mine's side of the trees */
    }
    bhk_restore(f);
}

/* The site is taken on the mine's side: a mine walled in on every side has none, and the request is refused rather
 * than sending the Peasant to a site it cannot reach. The script is told of no Peasant for it either (1.29.2): it asks
 * SetExpansion for the one it is given, and a false there ends its whole list (#3392). */
TEST(wc3_bot_human_keep, set_expansion_refuses_a_mine_walled_in) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);
    static uint8_t walled[BHK_CELLS * BHK_CELLS];
    int32_t const mx = (2560 - BHK_ORIGIN) / BHK_CELL, my = (512 - BHK_ORIGIN) / BHK_CELL, r = 6;

    memset(walled, 0, sizeof(walled));
    for (int32_t y = my - r; y <= my + r; y++) for (int32_t x = mx - r; x <= mx + r; x++)
        if (abs(x - mx) == r || abs(y - my) == r) walled[x + y * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(BHK_CELLS, BHK_CELLS, walled);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {BHK_ORIGIN, BHK_ORIGIN},
        .max = {BHK_ORIGIN + BHK_CELLS * BHK_CELL, BHK_ORIGIN + BHK_CELLS * BHK_CELL}));
    T_ASSERT(!CM_LineIsWalkableForRadius(&mine->s.origin2, &worker->s.origin2, worker->collision));
    T_NULL(G_BotExpansionPeon(f.player));
    T_ASSERT(!G_BotSetExpansion(f.player, worker, BHK_HALL));
    T_EQ(worker->orders->build_project, 0u);
    bhk_restore(f);
}

/* Lost Temple's south-west expansion: trees close to the mine's south and west, open ground north. The mine's
 * footprint (here cells blocked around its centre, a cell nearer on the south) put the pathable point nearest the
 * mine in a strip between the mine and the trees, which runs out east under more trees; a line from there to any site
 * where a Town Hall fits crossed the mine or the trees. Every pass found no site, and the Human stalled at 41 of 54
 * food with 5000 gold at minute 20 again. */
TEST(wc3_bot_human_keep, set_expansion_finds_the_open_side_of_a_mine_backed_by_trees) {
    bhkFix_t f = bhk_install();
    edict_t *mine, *worker = bhk_base(f, &mine);
    static uint8_t pocket[BHK_CELLS * BHK_CELLS];
    int32_t const mx = (2560 - BHK_ORIGIN) / BHK_CELL, my = (512 - BHK_ORIGIN) / BHK_CELL;
    vec2_t nearest;

    memset(pocket, 0, sizeof(pocket));
    for (int32_t y = 0; y < (BHK_WALL_TOP - BHK_ORIGIN) / BHK_CELL; y++)
        FOR_LOOP(x, 2) pocket[(BHK_WALL_X - BHK_ORIGIN) / BHK_CELL + x + y * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    FOR_LOOP(y, BHK_CELLS) FOR_LOOP(x, BHK_CELLS) {
        bool const body = x >= mx - 5 && x <= mx + 4 && y >= my - 4 && y <= my + 4; /* the mine's footprint */
        bool const side = x == mx - 6 && y >= my - 7 && y <= my + 4; /* a tree at its west face */
        bool const east = x >= mx + 5 && x <= mx + 28 && y >= my - 4 && y <= my + 6; /* trees over the strip */
        bool const south = y <= my - 7 && x > BHK_WALL_X / BHK_CELL; /* the trees south of the expansion */
        bool const west = x >= mx - 15 && x < mx - 6 && y < my + 10; /* and west of it */
        if (body || side || east || south || west) pocket[x + y * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    }
    CM_SetupTestPathmap(BHK_CELLS, BHK_CELLS, pocket);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {BHK_ORIGIN, BHK_ORIGIN},
        .max = {BHK_ORIGIN + BHK_CELLS * BHK_CELL, BHK_ORIGIN + BHK_CELLS * BHK_CELL}));
    T_ASSERT(CM_ClosestPathablePointForRadius(&mine->s.origin2, worker->collision, &nearest));
    T_ASSERT(nearest.y < mine->s.origin2.y - 3 * BHK_CELL); /* the pocket behind the mine */
    T_ASSERT(G_BotSetExpansion(f.player, worker, BHK_HALL));
    T_EQ(worker->orders->build_project, BHK_HALL);
    T_NOT_NULL(worker->goalentity);
    if (worker->goalentity) {
        vec2_t const site = worker->goalentity->s.origin2;
        T_ASSERT(Vector2_distance(&site, &mine->s.origin2) <= BHK_SITE_REACH);
        T_ASSERT(site.y > mine->s.origin2.y + 5 * BHK_CELL); /* the open side, north of the mine */
        T_EQ(CM_StaticRegionForRadius(&site, worker->collision), CM_StaticRegionForRadius(&worker->s.origin2, worker->collision));
    }
    bhk_restore(f);
}
#endif
