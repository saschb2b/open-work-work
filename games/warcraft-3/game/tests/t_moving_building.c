#ifdef BZ_TESTS
/*
 * t_moving_building.c - a unit type marked as a building (ubdg=1) that has a speed (#3245). 1.29.2 gives it Move like any
 * other unit and it walks as its movement type does (tools/parity/probes/moving-building*.j). Ours nailed every building
 * to its place, so LegoWars' Lesser Graveyard could not be moved.
 */
#include "t_utils.h"
#include "../skills/attack_lost.h"
#include "../units/site_clear.h"
#include "../units/upgrade_progress.h"
#include "../world/unit_tint.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);
void unit_build(edict_t *self, uint32_t class_id); /* skills/s_train.c */

#define MVB_SOLID "PathTextures\\4x4SimpleSolid.tga"
#define MVB_WALK MAKEFOURCC('h', 'M', 'B', '0')  // a Footman marked as a building: speed 270, foot, no footprint
#define MVB_STILL MAKEFOURCC('h', 'M', 'B', '1') // the same without speed
#define MVB_NONE MAKEFOURCC('h', 'M', 'B', '2')  // with speed and no movement type
#define MVB_FLY MAKEFOURCC('h', 'M', 'B', '3')   // a flyer
#define MVB_FOOT MAKEFOURCC('h', 'M', 'B', '4')  // on foot, with a footprint of 4x4 cells
#define MVB_TOWER MAKEFOURCC('h', 'M', 'B', '5') // no movement type, with a footprint: a Guard Tower with a speed
#define MVB_FARM MAKEFOURCC('h', 'M', 'B', '6')  // what every stock building is: a footprint, no speed, no movement type
#define MVB_UNIT MAKEFOURCC('h', 'M', 'B', '7')  // a Footman that is no building, to compare with
#define MVB_SOAR MAKEFOURCC('h', 'M', 'B', '8')  // a flyer with a footprint
#define MVB_TYPES 9                              // types above
#define MVB_EDITS 7                              // edits of each

typedef struct {
    uint32_t id;
    int32_t speed;
    cstring_t movetp, pathtex;
} mvbType_t;

static mvbType_t const mvb_types[MVB_TYPES] = {
    { MVB_WALK, 270, "foot", "_" },
    { MVB_STILL, 0, "foot", "_" },
    { MVB_NONE, 270, "", "_" },
    { MVB_FLY, 270, "fly", "_" },
    { MVB_FOOT, 270, "foot", MVB_SOLID },
    { MVB_TOWER, 270, "", MVB_SOLID },
    { MVB_FARM, 0, "_", MVB_SOLID },
    { MVB_UNIT, 270, "foot", "_" },
    { MVB_SOAR, 270, "fly", MVB_SOLID },
};

/* The map's unit edits of one test, and the asset reader they replaced. */
static struct {
    unitModification_t edits[MVB_TYPES][MVB_EDITS];
    unitData_t rows[MVB_TYPES];
    mapInfo_t map;
    __typeof__(gi.AccessAsset) access;
} mvb;

/* The footprint comes as a 24-bit TGA, blocked all over; every other file from the fixture archive. */
static bool mvb_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode != GAME_ASSET_READ || !io || !path || strcasecmp(path, MVB_SOLID)) return mvb.access(path, mode, io);
    uint32_t const size = 18 + 4 * 4 * 3;
    uint8_t *tga = calloc(1, size);
    tga[2] = 2, tga[12] = tga[14] = 4, tga[16] = 24;
    memset(tga + 18, 255, size - 18);
    return *io = (gameAssetIO_t){ .bytes = tga, .size = size }, true;
}

static void mvb_begin(void) {
    static int32_t yes = 1, zero = 0;
    static float turn = 0.6f, body = 31;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, MVB_TYPES) {
        mvbType_t const *t = mvb_types + i;
        unitModification_t const edits[MVB_EDITS] = {
            { .modID = MAKEFOURCC('u', 'b', 'd', 'g'), .type = mod_int, .data = t->id == MVB_UNIT ? &zero : &yes },
            { .modID = MAKEFOURCC('u', 'm', 'v', 's'), .type = mod_int, .data = t->speed ? (void *)&t->speed : &zero },
            { .modID = MAKEFOURCC('u', 'm', 'v', 't'), .type = mod_string, .data = (void *)t->movetp },
            { .modID = MAKEFOURCC('u', 'p', 'a', 't'), .type = mod_string, .data = (void *)t->pathtex },
            { .modID = MAKEFOURCC('u', 'm', 'v', 'r'), .type = mod_real, .data = &turn },
            { .modID = MAKEFOURCC('u', 'c', 'o', 'l'), .type = mod_real, .data = &body },
            { .modID = MAKEFOURCC('u', 'a', 'c', 'q'), .type = mod_real, .data = &zero },
        };
        memcpy(mvb.edits[i], edits, sizeof(edits));
        mvb.rows[i] = (unitData_t){ .originalUnitID = FS_SLKKey("hfoo"), .newUnitID = t->id,
                                    .numbeOfModifications = MVB_EDITS, .modifications = mvb.edits[i] };
    }
    mvb.map = (mapInfo_t){ .num_userCreatedUnits = MVB_TYPES, .userCreatedUnits = mvb.rows };
    G_SetMapUnitOverrides(&mvb.map);
    mvb.access = gi.AccessAsset;
    gi.AccessAsset = mvb_access;
}

static void mvb_end(void) {
    gi.AccessAsset = mvb.access;
    reset_entities();
    G_SetMapUnitOverrides(NULL);
}

static edict_t *mvb_make(uint32_t id, float x, float y) { return SP_SpawnAtLocation(id, 0, &MAKE(vec2_t, x, y)); }

static void mvb_frames(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool mvb_order(edict_t *ent, cstring_t order, float x, float y) {
    return G_IssuePointOrderById(ent, G_OrderId(order), &MAKE(vec2_t, x, y));
}

/* Whether a walker can stand there: the static footprints alone. */
static bool mvb_free(float x, float y) { return CM_PointIsPathableForRadius(&MAKE(vec2_t, x, y), 0); }

/* How far a Footman leaves its straight way along the row y, 200 to both sides of x. */
static float mvb_detour(float x, float y) {
    float off = 0;
    edict_t *walker = mvb_make(FS_SLKKey("hfoo"), x - 200, y);
    walker->collision = 31, walker->unitinfo.MoveSpeed = 270, walker->unitinfo.TurnSpeed = 0.6f;
    G_SetUnitFlag(walker, UNIT_FLAG_NO_PATHING, false);
    gi.LinkEntity(walker);
    T_ASSERT(mvb_order(walker, "move", x + 200, y));
    FOR_LOOP(i, 40) {
        mvb_frames(1);
        off = MAX(off, fabsf(walker->s.origin2.y - y));
    }
    T_ASSERT(walker->s.origin2.x > x + 100);
    G_FreeEdict(walker);
    return off;
}

static void mvb_jass(cstring_t call) {
    char src[512];
    snprintf(src, sizeof(src),
             "function main takes nothing returns nothing\n"
             "  local group g = CreateGroup()\n"
             "  local unit u\n"
             "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
             "  set u = FirstOfGroup(g)\n"
             "  call DestroyGroup(g)\n"
             "  %s\n"
             "endfunction\n", call);
    T_ASSERT(run_test_jass(src));
}

TEST(wc3_moving_building, walks_as_its_movement_type_does) {
    uint32_t const types[] = { MVB_WALK, MVB_NONE, MVB_FLY };
    FOR_LOOP(i, 3) {
        mvb_begin();
        edict_t *unit = mvb_make(types[i], 0, 0);
        T_ASSERT(G_UnitIsStructure(unit));
        T_ASSERT(S_UnitCanTranslate(unit));
        T_ASSERT(mvb_order(unit, "move", 300, 0));
        T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
        mvb_frames(20);
        T_FEQ(unit->s.origin2.x, 300, 16); /* a walker stops short of its point by up to a step */
        T_FEQ(unit->s.origin2.y, 0, 8);
        T_ASSERT(mvb_order(unit, "move", 300, 300));
        mvb_frames(20);
        T_FEQ(unit->s.origin2.y, 300, 16);
        T_FEQ(unit->facing, M_PI / 2, 0.2f);
        /* It stays a building, for the scripts too. */
        T_ASSERT(G_UnitIsStructure(unit));
        mvb_jass("call BJassAssert(IsUnitType(u, UNIT_TYPE_STRUCTURE) and GetUnitAbilityLevel(u, 'Amov') == 1 and "
                 "GetUnitMoveSpeed(u) == 270, \"a building with Move\")");
        mvb_end();
    }
}

TEST(wc3_moving_building, takes_every_order_of_a_walker) {
    mvb_begin();
    edict_t *unit = mvb_make(MVB_WALK, 0, 0);
    T_ASSERT(mvb_order(unit, "patrol", 300, 0));
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("patrol"));
    T_ASSERT(mvb_order(unit, "attack", 300, 0));
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("attack"));
    T_ASSERT(unit_issueimmediateorder(unit, "holdposition"));
    T_ASSERT(unit->orders->holding_position);
    T_ASSERT(mvb_order(unit, "move", 300, 0));
    mvb_frames(5);
    T_ASSERT(unit_issueimmediateorder(unit, "stop"));
    vec2_t const at = unit->s.origin2;
    T_ASSERT(at.x > 50 && at.x < 250);
    mvb_frames(5);
    T_ASSERT(!memcmp(&at, &unit->s.origin2, sizeof(at)));
    mvb_end();
}

static bool mvb_button(edict_t *ent, cstring_t command) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(ent, buttons, 12);
    FOR_LOOP(i, count)
        if (!strcmp(buttons[i].command, command)) return true;
    return false;
}

/* The card of a Footman, whatever buttons the data has art for. */
TEST(wc3_moving_building, card_shows_the_walk_commands) {
    cstring_t const walk[] = { STR_CmdMove, STR_CmdStop, STR_CmdHoldPos, STR_CmdPatrol };
    mvb_begin();
    edict_t *unit = mvb_make(MVB_WALK, 0, 0), *still = mvb_make(MVB_STILL, 300, 0);
    edict_t *foot = mvb_make(MVB_UNIT, 0, 300);
    T_ASSERT(!G_UnitIsStructure(foot));
    foot->stand(foot); /* a unit has no card during its birth */
    FOR_LOOP(i, 4) T_EQ(mvb_button(unit, walk[i]), mvb_button(foot, walk[i]));
    T_ASSERT(mvb_button(unit, STR_CmdMove) && mvb_button(unit, STR_CmdStop));
    T_ASSERT(!mvb_button(still, STR_CmdMove) && !mvb_button(still, STR_CmdHoldPos) && !mvb_button(still, STR_CmdPatrol));
    mvb_end();
}

/* No speed, no Move: every stock building, and a Footman marked as one whose speed is 0. */
TEST(wc3_moving_building, without_speed_stays) {
    uint32_t const types[] = { MVB_STILL, MVB_FARM };
    FOR_LOOP(i, 2) {
        mvb_begin();
        edict_t *unit = mvb_make(types[i], 0, 0);
        T_ASSERT(!S_UnitCanTranslate(unit));
        T_ASSERT(!mvb_order(unit, "move", 300, 0));
        T_ASSERT(!mvb_order(unit, "patrol", 300, 0));
        T_ASSERT(!mvb_order(unit, "attack", 300, 0));
        T_ASSERT(!unit_issueimmediateorder(unit, "holdposition"));
        mvb_frames(10);
        T_FEQ(unit->s.origin2.x, 0, 0.01f);
        mvb_end();
    }
}

/* Without a footprint a building on foot stands in the way as a unit does, also one without speed (80 off the line in
 * 1.29.2). One with no movement type, and a flyer, let a Footman straight through. */
TEST(wc3_moving_building, blocks_walkers_as_a_unit) {
    mvb_begin();
    mvb_make(MVB_WALK, 0, 0);
    T_ASSERT(mvb_detour(0, 0) > 20);
    mvb_make(MVB_STILL, 0, 400);
    T_ASSERT(mvb_detour(0, 400) > 20);
    mvb_make(MVB_NONE, 0, -400);
    T_ASSERT(mvb_detour(0, -400) < 1);
    mvb_make(MVB_FLY, 400, 0);
    T_ASSERT(mvb_detour(400, 0) < 1);
    mvb_end();
}

/* On foot it cannot step out of its own footprint: 1.29.2's takes the order, turns and stays. Its Move and Attack-Move
 * are over after 0.2 to 0.4 s, its Patrol is not (moving-building-held.j). */
TEST(wc3_moving_building, on_foot_stays_in_its_footprint) {
    cstring_t const orders[] = { "move", "attack", "patrol" };
    FOR_LOOP(i, 3) {
        mvb_begin();
        edict_t *unit = mvb_make(MVB_FOOT, 0, 0);
        unit->facing = unit->s.angle = 0;
        T_ASSERT(!mvb_free(0, 0));
        T_ASSERT(mvb_order(unit, orders[i], 0, 300));
        mvb_frames(1);
        T_EQ(G_GetCurrentOrderId(unit), G_OrderId(orders[i]));
        mvb_frames(19);
        T_EQ(G_GetCurrentOrderId(unit), i == 2 ? G_OrderId("patrol") : 0);
        T_FEQ(unit->s.origin2.x, 0, 0.01f);
        T_FEQ(unit->s.origin2.y, 0, 0.01f);
        T_FEQ(unit->facing, M_PI / 2, 0.3f);
        T_ASSERT(!mvb_free(0, 0));
        mvb_end();
    }
}

/* A tower with a speed and no movement type walks out of its footprint, and so does a flyer. It stays where the building
 * was made, until a script puts the building somewhere or it is gone. */
TEST(wc3_moving_building, footprint_stays_where_it_was_made) {
    FOR_LOOP(run, 6) {
        uint32_t const how = run % 3;
        mvb_begin();
        edict_t *tower = mvb_make(run < 3 ? MVB_TOWER : MVB_SOAR, 0, 0);
        T_ASSERT(!mvb_free(0, 0) && !mvb_free(48, 48) && mvb_free(80, 0));
        T_ASSERT(mvb_order(tower, "move", 320, 0));
        mvb_frames(20);
        T_FEQ(tower->s.origin2.x, 320, 8);
        CM_BakeStaticObstacles(); /* any other building's change */
        T_ASSERT(!mvb_free(0, 0) && !mvb_free(48, 48) && mvb_free(320, 0));
        if (!how) mvb_jass("call SetUnitPosition(u, 0, 320)");
        else if (how == 1) mvb_jass("call RemoveUnit(u)");
        else mvb_jass("call KillUnit(u)");
        mvb_frames(2);
        T_ASSERT(mvb_free(0, 0) && mvb_free(320, 0));
        T_EQ(mvb_free(0, 320), how != 0);
        mvb_end();
    }
}

/* The edict that keeps what a walking building left behind. */
static edict_t *mvb_left(edict_t const *unit) {
    FILTER_EDICTS(ent, ent->inuse && ent->owner == unit && !(ent->svflags & SVF_MONSTER)) return ent;
    return NULL;
}

/* Its ground texture and its building shadow lie there too, as 1.29.2's do (input-moving-building.j, tower-walk). */
TEST(wc3_moving_building, ground_texture_stays_where_it_was_made) {
    mvb_begin();
    edict_t *tower = mvb_make(MVB_TOWER, 0, 0);
    tower->s.splat = 7 | 100 << 16, tower->s.shadow = 9, tower->s.model = 5;
    T_NULL(mvb_left(tower));
    T_ASSERT(mvb_order(tower, "move", 320, 0));
    mvb_frames(10);
    edict_t *left = mvb_left(tower);
    T_NOT_NULL(left);
    if (left) {
        entityState_t state = left->s;
        T_EQ(left->s.splat, 7 | 100 << 16);
        T_EQ(left->s.shadow, 9);
        T_FEQ(left->s.origin2.x, 0, 0.01f);
        globals.CustomizeEntity(0, left, &state);
        T_EQ(state.splat, 7 | 100 << 16);
        T_ASSERT(!(state.renderfx & RF_UBERSPLAT_COMES)); /* it was there before */
        T_ASSERT(!G_UnitIsStructure(left));
        /* A snapshot holds only what has a model: the building's, which nobody sees there. */
        color32_t tint = COLOR32_WHITE;
        T_EQ(left->s.model, 5);
        T_ASSERT(G_UnitTint(NULL, left, &tint));
        T_EQ(tint.a, 0);
    }
    T_EQ(tower->s.splat, 0);
    T_EQ(tower->s.shadow, 0);
    mvb_jass("call SetUnitPosition(u, 0, 320)");
    T_EQ(tower->s.splat, 7 | 100 << 16);
    T_EQ(tower->s.shadow, 9);
    T_NULL(mvb_left(tower));
    mvb_end();
}

/* A save keeps the footprints: the one a tower left behind, and a stock building's, whose texture no load read again. */
TEST(wc3_moving_building, footprints_round_trip) {
    cstring_t const path = Test_TempPath("wc3-moving-building.sav");
    mvb_begin();
    edict_t *tower = mvb_make(MVB_TOWER, 0, 0);
    mvb_make(MVB_FARM, 0, -384);
    T_ASSERT(mvb_order(tower, "move", 320, 0));
    mvb_frames(20);
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    T_ASSERT(!mvb_free(0, -384));
    T_ASSERT(!mvb_free(0, 0) && mvb_free(320, 0));
    /* and the loaded tower still owns the one it left */
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MVB_TOWER && (ent->svflags & SVF_MONSTER)) unit_die(ent, NULL);
    mvb_frames(2);
    T_ASSERT(mvb_free(0, 0));
    remove(path);
    mvb_end();
}

/* Work holds it: 1.29.2 refuses Move while a Barracks with a speed trains and while the building is being built. */
TEST(wc3_moving_building, refuses_to_walk_while_it_works) {
    mvb_begin();
    edict_t *unit = mvb_make(MVB_WALK, 0, 0);
    G_AddConstruction(unit);
    T_ASSERT(!mvb_order(unit, "move", 300, 0));
    T_ASSERT(!mvb_order(unit, "patrol", 300, 0));
    G_FreeConstruction(unit);
    T_ASSERT(mvb_order(unit, "move", 300, 0));
    mvb_frames(4);
    unit_build(unit, FS_SLKKey("hpea")); /* ends the walk */
    vec2_t const at = unit->s.origin2;
    T_ASSERT(at.x > 50 && at.x < 250);
    T_ASSERT(!mvb_order(unit, "move", 300, 0));
    mvb_frames(5);
    T_ASSERT(!memcmp(&at, &unit->s.origin2, sizeof(at)));
    mvb_end();
}

/* Its neighbour's upgrade pushed a Barracks with a speed off its own footprint: 1.29.2's stays (moving-building-work.j).
 * A unit that stands there is still put aside. */
TEST(wc3_moving_building, a_neighbours_upgrade_leaves_it_there) {
    mvb_begin();
    edict_t *farm = mvb_make(MVB_FARM, 0, 0), *near = mvb_make(MVB_FOOT, 128, 0), *unit = mvb_make(MVB_UNIT, -80, 0);
    near->collision = 100;
    research_t *study = G_AddResearch(farm);
    study->upgrade = MVB_TOWER, study->duration = 1, study->started = level.time;
    T_ASSERT(G_CompleteBuildingUpgrade(farm));
    T_EQ(farm->class_id, MVB_TOWER);
    T_FEQ(near->s.origin2.x, 128, 0.01f);
    T_FEQ(near->s.origin2.y, 0, 0.01f);
    T_ASSERT(unit->s.origin2.x != -80 || unit->s.origin2.y != 0);
    mvb_end();
}

/* A follow of it goes on as a unit's does. At a building that stays it ends on arrival. */
TEST(wc3_moving_building, is_followed_as_a_unit) {
    mvb_begin();
    edict_t *unit = mvb_make(MVB_WALK, 0, 0), *mate = mvb_make(MVB_UNIT, -250, 0);
    T_ASSERT(unit_issuetargetorder(mate, "smart", unit));
    mvb_frames(20);
    T_ASSERT(mate->orders->follow_target == unit);
    T_ASSERT(mate->s.origin2.x < -60);
    T_ASSERT(mvb_order(unit, "move", 700, 0));
    mvb_frames(60);
    T_FEQ(unit->s.origin2.x, 700, 16);
    T_ASSERT(mate->orders->follow_target == unit);
    T_ASSERT(mate->s.origin2.x > 200);
    mvb_end();
}

/* 1.29.2's Footman hit a Guard Tower that had walked off from the edge of the cells it left, 380 from the tower
 * (moving-building-others.j, melee). */
TEST(wc3_moving_building, is_hit_at_the_footprint_it_left) {
    mvb_begin();
    edict_t *tower = mvb_make(MVB_TOWER, 0, 0), *foe = SP_SpawnAtLocation(MVB_UNIT, 1, &MAKE(vec2_t, -90, 0));
    float const beside = S_AttackReachGap(foe, tower);
    T_ASSERT(mvb_order(tower, "move", 320, 0));
    mvb_frames(20);
    T_FEQ(S_AttackReachGap(foe, tower), beside, 1);
    mvb_jass("call SetUnitPosition(u, 384, 0)");
    T_ASSERT(S_AttackReachGap(foe, tower) > beside + 200);
    mvb_end();
}

/* CreateUnit puts one on foot beside a unit or another of them, as it does units. */
TEST(wc3_moving_building, is_made_beside_others) {
    mvb_begin();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call CreateUnit(Player(0), 'hMB0', 0, 0, 0)\n"
                           "  call CreateUnit(Player(0), 'hMB0', 0, 0, 0)\n"
                           "  call CreateUnit(Player(0), 'hMB2', 0, 400, 0)\n"
                           "  call CreateUnit(Player(0), 'hMB2', 0, 400, 0)\n"
                           "endfunction\n"));
    edict_t *walk[2] = { NULL }, *none[2] = { NULL };
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MVB_WALK) walk[walk[0] != NULL] = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MVB_NONE) none[none[0] != NULL] = ent;
    T_ASSERT(walk[1] && none[1]);
    if (walk[1]) T_ASSERT(Vector2_distance(&walk[0]->s.origin2, &walk[1]->s.origin2) > 40);
    if (none[1]) T_FEQ(Vector2_distance(&none[0]->s.origin2, &none[1]->s.origin2), 0, 0.01f);
    mvb_end();
}

/* A building once seen is drawn in the fog. One that walks on there stays where it was last seen: its place would give
 * its way away (t_last_seen.c). */
TEST(wc3_moving_building, walks_unseen_in_the_fog) {
    mvb_begin();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    edict_t *unit = mvb_make(MVB_WALK, 0, 0);
    unit->s.player = 1, unit->s.model = 1;
    box2_t const around = { .min = { -256, -256 }, .max = { 512, 256 } };
    G_FowSetStateRect(&(fogWrite_t){ 0, WC3_FOG_STATE_VISIBLE, false }, &around);
    G_FowUpdate();
    G_FowSetStateRect(&(fogWrite_t){ 0, WC3_FOG_STATE_FOGGED, false }, &around);
    T_ASSERT(globals.CanSeeEntity(0, unit));
    G_FowUpdate();
    T_ASSERT(mvb_order(unit, "move", 300, 0));
    mvb_frames(3);
    T_ASSERT(unit->s.origin2.x > 30);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, unit));
    uint32_t pictures = 0;
    FILTER_EDICTS(ent, ent->inuse && G_IsLeftPicture(ent)) {
        entityState_t state;
        T_ASSERT(globals.CanSeeEntity(0, ent) && globals.RecallEntity(0, ent, &state));
        T_FEQ(state.origin.x, 0, 0.01f);
        pictures++;
    }
    T_EQ(pictures, 1u);
    G_FowShutdown();
    mvb_end();
}

/* A type that becomes one by an upgrade walks then: LegoWars' Siege Tower is an upgraded Guard Tower. */
TEST(wc3_moving_building, walks_after_an_upgrade) {
    mvb_begin();
    edict_t *unit = mvb_make(MVB_FARM, 0, 0);
    T_ASSERT(!mvb_order(unit, "move", 300, 0));
    T_ASSERT(G_TransformUnitType(unit, MVB_TOWER));
    T_ASSERT(mvb_order(unit, "move", 320, 0));
    mvb_frames(20);
    T_FEQ(unit->s.origin2.x, 320, 8);
    /* and back: the new form stands on its own footprint, the old one is gone */
    T_ASSERT(G_TransformUnitType(unit, MVB_FARM));
    mvb_frames(2);
    T_ASSERT(!mvb_order(unit, "move", 0, 0));
    T_ASSERT(mvb_free(0, 0) && !mvb_free(unit->s.origin2.x, unit->s.origin2.y));
    mvb_end();
}

/* Closes or opens the 7x7 cells round the origin, more than a builder's reach and step. */
static void mvb_ground(uint8_t mask, bool closed) {
    FOR_LOOP(i, mask ? 49 : 0) {
        vec2_t const cell = { ((int32_t)i % 7 - 3) * 32.0f, ((int32_t)i / 7 - 3) * 32.0f };
        T_ASSERT(G_SetTerrainPathable(&cell, mask, closed));
    }
}

/* #3252: the place for a type without a footprint is not asked about at all (tools/parity/probes/no-footprint-build.j):
 * the order is taken on closed ground, and the builder begins there if it gets there, as on ground closed to building
 * alone. Ours wanted the cell under the point free. */
TEST(wc3_moving_building, without_a_footprint_is_built_anywhere) {
    static uint8_t const closed[] = { 0, WC3_PATH_UNBUILDABLE, WC3_PATH_UNWALKABLE, WC3_PATH_UNWALKABLE | WC3_PATH_UNBUILDABLE };
    static UnitProfile_t const profile = { .builds = "hMB1,hMB6" };
    vec2_t const at = { 0, 0 };
    FOR_LOOP(i, sizeof(closed)) {
        mvb_begin();
        edict_t *builder = mvb_make(FS_SLKKey("hpea"), -200, 0);
        builder->data.UnitProfile = &profile;
        G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
        G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
        G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
        mvb_ground(closed[i], true);
        T_EQ(G_EvaluateBuildPlacement(builder, MVB_STILL, &at, NULL), PLACE_OK);
        T_ASSERT((G_EvaluateBuildPlacement(builder, MVB_FARM, &at, NULL) == PLACE_OK) == !closed[i]);
        T_ASSERT(G_IssueBuildOrder(builder, MVB_STILL, &at));
        T_EQ(G_GetCurrentOrderId(builder), MVB_STILL);
        mvb_frames(30);
        uint32_t sites = 0;
        FILTER_EDICTS(site, site->class_id == MVB_STILL && site != builder->orders->build_preview) {
            T_FEQ(Vector2_distance(&site->s.origin2, &at), 0, 0.01f);
            sites++;
        }
        T_EQ(sites, (closed[i] & WC3_PATH_UNWALKABLE) ? 0u : 1u);
        mvb_ground(closed[i], false);
        mvb_end();
    }
}

/* It gives way to its owner's building site as a unit does (1.29.2 took a Farm order over it); one without speed holds
 * the site. */
TEST(wc3_moving_building, gives_way_to_a_site) {
    mvb_begin();
    edict_t *builder = mvb_make(FS_SLKKey("hfoo"), -400, 0);
    edict_t *unit = mvb_make(MVB_WALK, 0, 0), *still = mvb_make(MVB_STILL, 400, 0);
    T_ASSERT(G_BuildUnitCanDisplace(builder, unit));
    T_ASSERT(!G_BuildUnitCanDisplace(builder, still));
    mvb_end();
}
#endif
