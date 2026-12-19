#ifdef BZ_TESTS
/*
 * t_follow_building.c - where a unit sent to a building stops (#3009). 1.29.2 (follow-building-stop.j) walks straight at
 * it and ends the order where the collision circles touch, or beside the footprint where that keeps the unit farther
 * off. Ours stopped StructureFollowRange (100) from the footprint, about 40 too far out, and walked sideways.
 */
#include "t_utils.h"

typedef struct {
    float ucol;         // world units; the building's authored collision
    uint32_t cells;     // side of its blocked core, in pathing cells
    float body, x, y;   // the unit's collision and its start, the building at the origin
    float near, far;    // 1.29.2's stop from the building's middle, one movement update (8) to either side, two at a
                        // corner: there it walks on to the middle of its last cell, ours stops in that cell
} followBuildingCase_t;

static followBuildingCase_t const fob_cases[] = {
    { 72, 4, 31, -400, 0, 94, 104 },        // Footman at a Farm: 102
    { 72, 4, 31, 0, -400, 94, 104 },        // 102
    { 144, 8, 31, -400, 0, 166, 176 },      // at a Barracks: 172
    { 144, 8, 31, -430, -430, 203, 227 },   // at its corner: 211
    { 50, 8, 31, -400, 0, 150, 161 },       // at a Goblin Merchant, whose circle lies inside its footprint: 156
    { 176, 12, 31, -430, -430, 301, 325 },  // at a Town Hall's corner: 309
    { 72, 4, 32, -400, 0, 112, 128 },       // Knight at a Farm: 118, the wider square of cells
    { 72, 4, 16, -400, 0, 86, 98 },         // Peasant at a Farm: 94
};

static edict_t *fob_building(followBuildingCase_t const *c, UnitBalance_t *row, pathTex_t *core) {
    edict_t *building = make_combat_unit(FS_SLKKey("hhou"), 500, 0, 0);
    *row = *building->data.UnitBalance, row->collision = c->ucol;
    core->width = core->height = c->cells;
    FOR_LOOP(i, c->cells * c->cells) core->map[i] = (color32_t){ 0, 0, 255, 255 };
    building->data.UnitBalance = row, building->pathtex = core, building->collision = c->cells * 16.0f;
    building->s.player = 0, building->s.flags |= EF_BUILDING;
    building->targtype = TARG_STRUCTURE, building->movetype = MOVETYPE_NONE;
    CM_BakeStaticObstacles();
    return building;
}

TEST(wc3_follow_building, a_move_at_a_building_walks_straight_up_to_it) {
    FOR_LOOP(i, sizeof(fob_cases) / sizeof(*fob_cases)) {
        followBuildingCase_t const *c = &fob_cases[i];
        pathTex_t *core = gi.MemAlloc(sizeof(*core) + c->cells * c->cells * sizeof(color32_t));
        UnitBalance_t row;
        reset_entities();
        setup_test_world();
        edict_t *building = fob_building(c, &row, core), *unit = make_combat_unit(FS_SLKKey("hfoo"), 420, c->x, c->y);
        unit->s.player = 0, unit->movetype = MOVETYPE_STEP, unit->collision = c->body, unit->unitinfo.MoveSpeed = 270;
        unit->think = monster_think, unit->facing = atan2f(-c->y, -c->x);
        gi.LinkEntity(unit);
        T_ASSERT(G_IssueUnitTargetOrder(unit, "move", building, false, 0));
        for (int frame = 0; frame < 60 && unit->orders->follow_target; frame++) {
            level.time += FRAMETIME, level.framenum++;
            G_RunEntities();
            CM_ProcessPathJobs(4096);
        }
        float const stop = Vector2_len(&unit->s.origin2);
        T_NULL(unit->orders->follow_target);
        T_ASSERT(!G_UnitHasActiveOrder(unit));
        T_ASSERT(stop >= c->near && stop <= c->far);
        /* on the straight line from where it stood, not round a corner */
        T_ASSERT(fabsf(unit->s.origin2.x * c->y - unit->s.origin2.y * c->x) / Vector2_len(&MAKE(vec2_t, c->x, c->y)) < 20);
        building->pathtex = NULL, building->data.UnitBalance = G_UnitBalance(building->class_id);
        gi.MemFree(core);
        CM_BakeStaticObstacles();
    }
}
#endif
