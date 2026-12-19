#ifdef BZ_TESTS
/*
 * t_pocket_chase.c - orders at a building beside a closed pocket of ground (#3139). The chase's field is rooted at the
 * free cell nearest the building's middle. Beside a Farm on (4)LostTemple rocks shut that cell in, the field reached
 * nobody outside, and a Footman ordered to attack the Farm stood half way. 1.29.2's walks up and swings
 * (tools/parity/probes/chase-pocket.j).
 */
#include "t_utils.h"

#define PCH_CELLS 64 // pathing cells a side of the test world, which spans -1024 to 1024

/* The ground round (4)LostTemple's Farm, north at the top: F its four by four cells with the origin in the middle,
 * # rocks. Four by two free cells south of it are shut in, and the rocks beside it block the line to its middle. */
static cstring_t const pch_rows[] = {
    "....FFFF....",
    "....FFFF....",
    "####FFFF####",
    "####FFFF####",
    "####....####",
    "####....####",
    "############",
    "############",
};

static void pch_ground(bool rocks) {
    static uint8_t cells[PCH_CELLS * PCH_CELLS];
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(row, sizeof(pch_rows) / sizeof(*pch_rows))
        FOR_LOOP(x, 12)
            if (pch_rows[row][x] == 'F' || (rocks && pch_rows[row][x] == '#'))
                cells[(33 - row) * PCH_CELLS + 26 + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(PCH_CELLS, PCH_CELLS, cells);
}

typedef struct {
    edict_t *farm, *unit;
    UnitBalance_t row;
    pathTex_t *core;
} pocketScene_t;

static void pch_open(pocketScene_t *s, bool rocks, float x, float y) {
    reset_entities();
    setup_test_world();
    pch_ground(rocks);
    s->farm = make_combat_unit(FS_SLKKey("hhou"), 500, 0, 0);
    s->core = gi.MemAlloc(sizeof(*s->core) + 16 * sizeof(color32_t));
    s->core->width = s->core->height = 4;
    FOR_LOOP(i, 16) s->core->map[i] = (color32_t){ 0, 0, 255, 255 };
    s->row = *s->farm->data.UnitBalance, s->row.collision = 72;
    s->farm->data.UnitBalance = &s->row, s->farm->pathtex = s->core, s->farm->collision = 64;
    s->farm->s.flags |= EF_BUILDING, s->farm->targtype = TARG_STRUCTURE, s->farm->movetype = MOVETYPE_NONE;
    s->unit = make_combat_unit(FS_SLKKey("hfoo"), 420, x, y);
    s->unit->movetype = MOVETYPE_STEP, s->unit->collision = 31, s->unit->unitinfo.MoveSpeed = 270;
    s->unit->think = monster_think, s->unit->facing = atan2f(-y, -x);
    s->unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90,
        .cooldown = 1.35f, .damagePoint = 0.5f, .damageBase = 12, .targetsAllowed = WC3_TARGET_FLAG_STRUCTURE);
    s->unit->s.player = 0, s->farm->s.player = 1;
    gi.LinkEntity(s->unit);
}

static void pch_close(pocketScene_t *s) {
    s->farm->pathtex = NULL, s->farm->data.UnitBalance = G_UnitBalance(s->farm->class_id);
    gi.MemFree(s->core);
}

static void pch_tick(void) {
    level.time += FRAMETIME, level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(4096);
}

static void pch_attacks(bool rocks, float x, float y) {
    pocketScene_t s;
    pch_open(&s, rocks, x, y);
    float const life = s.farm->health.value;
    T_ASSERT(G_IssueUnitTargetOrder(s.unit, "attack", s.farm, false, 0));
    for (int i = 0; i < 60 && s.farm->health.value == life; i++) pch_tick();
    T_ASSERT(s.farm->health.value < life);
    T_ASSERT(s.unit->s.origin2.x * x > 0); /* on the side it came from */
    T_ASSERT(s.unit->goalentity == s.farm);
    pch_close(&s);
}

/* A move ends beside the Farm, on the side it came from; ours went round the rocks to the far side. */
static void pch_moves(bool rocks, float x, float y) {
    pocketScene_t s;
    pch_open(&s, rocks, x, y);
    T_ASSERT(G_IssueUnitTargetOrder(s.unit, "move", s.farm, false, 0));
    for (int i = 0; i < 60 && s.unit->orders->follow_target; i++) {
        pch_tick();
        T_ASSERT(s.unit->s.origin2.x * x > 0);
    }
    T_NULL(s.unit->orders->follow_target);
    T_ASSERT(Vector2_len(&s.unit->s.origin2) < 140); /* 1.29.2: 132 */
    pch_close(&s);
}

TEST(wc3_pocket_chase, a_move_at_a_farm_beside_a_pocket_arrives_from_the_east) { pch_moves(true, 560, 40); }
TEST(wc3_pocket_chase, a_move_at_a_farm_beside_a_pocket_arrives_from_the_west) { pch_moves(true, -560, 40); }
TEST(wc3_pocket_chase, an_attack_at_a_farm_in_the_open_arrives) { pch_attacks(false, 560, 40); }
TEST(wc3_pocket_chase, an_attack_at_a_farm_beside_a_pocket_arrives_from_the_east) { pch_attacks(true, 560, 40); }
TEST(wc3_pocket_chase, an_attack_at_a_farm_beside_a_pocket_arrives_from_the_west) { pch_attacks(true, -560, 40); }
#endif
