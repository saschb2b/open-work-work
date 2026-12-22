#ifdef BZ_TESTS
/*
 * A Night Elf melee start entangles its mine wherever the start's ground lies. Blizzard.j's MeleeStartingUnitsNightElf
 * projects the Tree of Life 650 units from the nearest mine toward the start location, keeps it inside a box of
 * 3.5 cells around the mine, creates it there with CreateUnitAtLoc and orders "entangleinstant" on the mine. The Tree
 * of Life's UnitData row authors `foot` for its uprooted walk, so CreateUnit gave the rooted tree the free-spot search
 * of walking units: at Lost Temple's north start (start -576,6272, mine -1024,6912) it moved from (-651,6464) to
 * (-400,6224), out of Aent's range, the order failed and the player kept a plain Gold Mine. The fixture is that
 * start's geometry with the mine at the origin's north-west and the tree's spot on unwalkable ground.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void unit_stand(edict_t *self);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

#define MES_PLAYER 2 // the Night Elf's slot, as at Lost Temple's north start
#define MES_CELLS 80 // pathing cells per side, 32 units each: a 2560-unit map centered on the origin
#define MES_ORIGIN -1280.0f // world units; the map's minimum corner
#define MES_MINE_X -256.0f // world units; the mine, start minus (448,-640) as at Lost Temple's north start
#define MES_MINE_Y 384.0f // world units
#define MES_BLOCK 12 // cells; the unwalkable square around the tree's spot reaches this far in x and y

/* 1.29.2's rows cut to what placement and entangling read: the tree walks (`foot`) yet is a building, mines are `_`. */
static char const mes_data[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"movetp\"\nC;Y1;X3;K\"collision\"\nC;Y1;X4;K\"cargoSize\"\n"
    "C;Y2;X1;K\"etol\"\nC;Y2;X2;K\"foot\"\nC;Y2;X3;K128\n"
    "C;Y3;X1;K\"ngol\"\nC;Y3;X2;K\"_\"\nC;Y3;X3;K0\n"
    "C;Y4;X1;K\"egol\"\nC;Y4;X2;K\"_\"\nC;Y4;X3;K0\n"
    "C;Y5;X1;K\"ewsp\"\nC;Y5;X2;K\"hover\"\nC;Y5;X3;K16\nC;Y5;X4;K1\n"
    "E\n";
static char const mes_balance[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"isbldg\"\nC;Y1;X3;K\"collision\"\nC;Y1;X4;K\"realHP\"\n"
    "C;Y2;X1;K\"etol\"\nC;Y2;X2;K1\nC;Y2;X3;K128\nC;Y2;X4;K1300\n"
    "C;Y3;X1;K\"ngol\"\nC;Y3;X2;K1\nC;Y3;X3;K0\nC;Y3;X4;K2000\n"
    "C;Y4;X1;K\"egol\"\nC;Y4;X2;K1\nC;Y4;X3;K0\nC;Y4;X4;K800\n"
    "E\n";
static char const mes_unit_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitAbilID\"\nC;Y1;X2;K\"abilList\"\n"
    "C;Y2;X1;K\"etol\"\nC;Y2;X2;K\"Aent,Aro1\"\n"
    "C;Y3;X1;K\"ngol\"\nC;Y3;X2;K\"Agld\"\n"
    "C;Y4;X1;K\"egol\"\nC;Y4;X2;K\"Aenc,Aegm\"\n"
    "E\n";
/* A model from the fixture archive, so CreateUnit spawns a unit rather than an empty edict. */
static char const mes_ui[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"etol\"\nC;Y2;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;Y3;X1;K\"ngol\"\nC;Y3;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;Y4;X1;K\"egol\"\nC;Y4;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "E\n";
/* Aent's Rng1 is 500 and its UnitID1 egol, as 1.29.2 authors them; Aenc and Aegm as in t_bot_harvest_races.c. */
static char const mes_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"UnitID1\"\nC;Y1;X8;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\n"
    "C;Y3;X1;K\"Aent\"\nC;Y3;X2;K\"Aent\"\nC;Y3;X3;K500\nC;Y3;X7;K\"egol\"\n"
    "C;Y4;X1;K\"Aro1\"\nC;Y4;X2;K\"Aro1\"\nC;Y4;X6;K1\nC;Y4;X8;K1\n"
    "C;Y5;X1;K\"Aenc\"\nC;Y5;X2;K\"Aenc\"\nC;Y5;X3;K64\nC;Y5;X4;K5\n"
    "C;Y6;X1;K\"Aegm\"\nC;Y6;X2;K\"Aegm\"\nC;Y6;X4;K10\nC;Y6;X5;K1\n"
    "C;Y7;X1;K\"Awha\"\nC;Y7;X2;K\"Awha\"\nC;Y7;X3;K900\nC;Y7;X4;K5\nC;Y7;X6;K8\n"
    "E\n";

/* MeleeStartingUnitsNightElf's placement and order, step for step, with the start location south-east of the mine. */
static char const mes_script[] =
    "function Clamp takes real v, real lo, real hi returns real\n"
    "  if v < lo then\n    return lo\n  elseif v > hi then\n    return hi\n  endif\n  return v\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local location start = Location(192.0, -256.0)\n"
    "  local group g = CreateGroup()\n"
    "  local unit mine\n"
    "  local real mx\n"
    "  local real my\n"
    "  local real dir\n"
    "  local real r = 3.5 * 128.0\n"
    "  local unit tree\n"
    "  call GroupEnumUnitsInRangeOfLoc(g, start, 2000.0, null)\n"
    "  set mine = FirstOfGroup(g)\n"
    "  set mx = GetLocationX(GetUnitLoc(mine))\n"
    "  set my = GetLocationY(GetUnitLoc(mine))\n"
    "  set dir = Atan2(GetLocationY(start) - my, GetLocationX(start) - mx)\n"
    "  set tree = CreateUnitAtLoc(Player(2), 'etol', Location(Clamp(mx + 650.0 * Cos(dir), mx - r, mx + r), "
    "Clamp(my + 650.0 * Sin(dir), my - r, my + r)), 270.0)\n"
    "  call IssueTargetOrder(tree, \"entangleinstant\", mine)\n"
    "endfunction\n";

static uint8_t mes_pathmap[MES_CELLS * MES_CELLS];
static UnitAbilities_t const mes_wisp_abilities = { .abilList = "Awha" };

typedef struct { slkTestData_t *rows[5], *old[5]; pathTex_t *tex; edict_t *mine; } mesFixture_t;

static cstring_t const mes_tables[5] = { "UnitData", "UnitBalance", "UnitUI", "UnitAbilities", "AbilityData" };

static int mes_cell(float v) { return (int)floorf((v - MES_ORIGIN) / 32.0f); }

static edict_t *mes_find(uint32_t class_id) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id) return ent;
    return NULL;
}

/* The neutral mine with its 16x16-cell footprint, the tables, and unwalkable ground around the tree's spot. */
static void mes_begin(mesFixture_t *fix, vec2_t const *spot) {
    cstring_t const src[5] = { mes_data, mes_balance, mes_ui, mes_unit_abilities, mes_abilities };
    int const cx = mes_cell(spot->x), cy = mes_cell(spot->y);
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 5) fix->rows[i] = parse_slk_string(src[i]), fix->old[i] = G_SetSLKRows(mes_tables[i], fix->rows[i]);
    memset(mes_pathmap, 0, sizeof(mes_pathmap));
    for (int y = cy - MES_BLOCK; y <= cy + MES_BLOCK; y++)
        for (int x = cx - MES_BLOCK; x <= cx + MES_BLOCK; x++) mes_pathmap[y * MES_CELLS + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(MES_CELLS, MES_CELLS, mes_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { MES_ORIGIN, MES_ORIGIN }, .max = { -MES_ORIGIN, -MES_ORIGIN }));
    /* The map's neutral Gold Mine, made the way a map's CreateAllUnits makes it. */
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetResourceAmount(CreateUnit(Player(27), 'ngol', -256.0, 384.0, 270.0), 12500)\n"
        "endfunction\n"));
    fix->mine = mes_find(MAKEFOURCC('n','g','o','l'));
    fix->tex = gi.MemAlloc(sizeof(pathTex_t) + 16 * 16 * sizeof(color32_t));
    memset(fix->tex, 0, sizeof(pathTex_t) + 16 * 16 * sizeof(color32_t));
    fix->tex->width = fix->tex->height = 16;
    FOR_LOOP(i, 16 * 16) fix->tex->map[i].b = 0xff;
    if (fix->mine) fix->mine->pathtex = fix->tex; /* 16x16Goldmine.tga's size; the fixture archive has no texture */
}

static void mes_end(mesFixture_t *fix) {
    if (fix->mine) fix->mine->pathtex = NULL;
    gi.MemFree(fix->tex);
    reset_entities();
    FOR_LOOP(i, 5) G_SetSLKRows(mes_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

TEST(wc3_melee_entangle_start, tree_of_life_stands_where_blizzard_j_puts_it_and_entangles) {
    /* The script's spot: 650 toward the start is (+372.7,-532.5) from the mine, clamped to -448 in y. */
    float const dir = atan2f(-640.0f, 448.0f);
    vec2_t const spot = { MES_MINE_X + 650.0f * cosf(dir), MES_MINE_Y - 448.0f };
    mesFixture_t fix;
    edict_t *tree, *overlay, *wisp;
    mes_begin(&fix, &spot);

    T_ASSERT(run_test_jass(mes_script));
    tree = mes_find(MAKEFOURCC('e','t','o','l'));
    T_NOT_NULL(tree);
    if (!tree) { mes_end(&fix); return; }
    /* A rooted Ancient is a structure and keeps its scripted point; it was moved about 550 units south before. */
    T_ASSERT(G_UnitIsStructure(tree));
    T_FEQ(tree->s.origin2.x, spot.x, 0.01f);
    T_FEQ(tree->s.origin2.y, spot.y, 0.01f);
    overlay = mes_find(MAKEFOURCC('e','g','o','l'));
    T_NOT_NULL(overlay);
    if (!overlay) { mes_end(&fix); return; }
    T_EQ(overlay->s.player, MES_PLAYER);
    T_EQ(G_GetMineOverlay(overlay)->parent, fix.mine);
    T_NULL(G_GetConstruction(overlay));
    /* entangleinstant shows the finished mine at once: Birth (60 s of the plain mine growing roots) played before. */
    T_ASSERT(!overlay->currentmove || strcmp(overlay->currentmove->animation, "birth"));

    /* A Wisp of the start boards the Entangled Gold Mine. */
    wisp = alloc_test_unit(MAKEFOURCC('e','w','s','p'), spot.x, spot.y + 160.0f);
    wisp->s.player = MES_PLAYER; wisp->stand = unit_stand; wisp->collision = 16.0f;
    wisp->health.value = wisp->health.max_value = 120; wisp->unitinfo.MoveSpeed = 100.0f; wisp->targtype = TARG_GROUND;
    wisp->data.UnitAbilities = &mes_wisp_abilities;
    T_ASSERT(S_HarvestGather(wisp, overlay));
    for (int tick = 0; tick < 400 && wisp->currentmove && !S_CargoTransportForUnit(wisp); tick++)
        wisp->currentmove->think(wisp);
    T_EQ(S_CargoTransportForUnit(wisp), overlay);
    mes_end(&fix);
}

/* An uprooted Ancient walks: CreateUnit's free-spot search still moves a walking unit off unwalkable ground. */
TEST(wc3_melee_entangle_start, uprooted_ancient_is_still_moved_off_blocked_ground) {
    vec2_t const spot = { 116.0f, -64.0f };
    vec2_t out;
    mesFixture_t fix;
    edict_t *tree;
    mes_begin(&fix, &spot);
    tree = alloc_test_unit(MAKEFOURCC('e','t','o','l'), 0.0f, 0.0f);
    /* What ancient_root_commit does on Uproot: the walking Ancient is no structure. */
    tree->collision = 128.0f;
    tree->s.flags &= ~EF_BUILDING;
    tree->aiflags &= ~AI_IMMOBILE;
    tree->runtime.flags &= ~UNIT_BALANCE_BUILDING;
    tree->movetype = MOVETYPE_STEP;
    T_ASSERT(!G_UnitIsStructure(tree));
    T_ASSERT(G_FindUnitUnstuckPosition(tree, &spot, &out));
    T_ASSERT(fabsf(out.x - spot.x) > 32.0f * MES_BLOCK || fabsf(out.y - spot.y) > 32.0f * MES_BLOCK);
    mes_end(&fix);
}
#endif
