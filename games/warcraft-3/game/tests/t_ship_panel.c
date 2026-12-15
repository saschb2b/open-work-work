#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/hud_local.h"

static uiFrame_t shp_cells[MAX_CARGO];
static unsigned shp_count, shp_bars;

static void shp_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->onclick && !strncmp(frame->onclick, "cargounload ", 12) && shp_count < MAX_CARGO)
        shp_cells[shp_count++] = *frame;
    if (frame->flags.type == FT_SIMPLESTATUSBAR && (frame->flagsvalue & UIFLAG_HEALTH_GRADIENT))
        ++shp_bars;
}

static int shp_image(cstring_t path) { (void)path; return 1; }
static void shp_send(edict_t *player) { (void)player; }

TEST(wc3_ship_panel, owner_sees_all_carried_units_inside_the_panel) {
    static UnitAbilities_t const skills = { .abilList = "Sch5,Slo3,Sdro" };
    SimpleInfoPanel_t simple = hud.simple;
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    setup_test_world();
    stbIniCache_t skin = game.config.map_skin;
    game.config.map_skin = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.map_skin, "[CustomSkin]\nCargoBackdrop=Slot.blp\n"));
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;Y2;X1;K\"Sch5\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K10\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Categories]\nMechanicalClass=Mechanisch\n[ogru]\nArt=BTNGrunt.blp\n"));
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) send = gi.unicast;
    __typeof__(game_test_media.ImageIndex) image = game_test_media.ImageIndex;
    gi.Write = shp_write;
    gi.unicast = shp_send;
    game_test_media.ImageIndex = shp_image;
    FOR_LOOP(i, sizeof(simple) / sizeof(*frames)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    hud.simple.SimpleClassValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelUnitDetail);
    edict_t *player = G_GetPlayerEntityByNumber(0);
    edict_t *ship = alloc_test_unit(FS_SLKKey("obot"), 0, 0);
    ship->s.player = player->client->ps.number;
    ship->data.UnitBalance = &(UnitBalance_t){ .type = "Mechanical" };
    ship->data.UnitAbilities = &skills;
    UI_WriteSingleInfo(ship, player->client);
    T_STREQ(hud.simple.SimpleClassValue->Text, "Mechanisch");
    cargo_t *hold = G_AddCargo(ship);
    FOR_LOOP(i, MAX_CARGO) {
        edict_t *unit = alloc_test_unit(FS_SLKKey("ogru"), 0, 0);
        unit->s.player = ship->s.player;
        unit->health.value = unit->health.max_value = 700;
        hold->units[hold->count++] = unit;
    }
    G_SelectEntity(player->client, ship);
    shp_count = shp_bars = 0;
    Get_Portrait_f(player);
    T_EQ(shp_count, MAX_CARGO);
    T_EQ(shp_bars, MAX_CARGO);
    T_ASSERT(hud.simple.SimpleClassValue->hidden);
    T_EQ(shp_cells[5].points.x[FPP_MIN].offset, shp_cells[0].points.x[FPP_MIN].offset);
    T_ASSERT(shp_cells[5].points.y[FPP_MIN].offset < shp_cells[0].points.y[FPP_MIN].offset);
    shp_count = shp_bars = 0;
    G_RefreshInfoPanel(player);
    T_EQ(shp_count, 0);
    hold->units[0]->health.value = 350;
    G_RefreshInfoPanel(player);
    T_EQ(shp_bars, MAX_CARGO);
    shp_count = shp_bars = 0;
    UI_WriteSingleInfo(ship, G_GetPlayerEntityByNumber(1)->client);
    T_EQ(shp_count, 0);
    T_EQ(shp_bars, 0);
    hud.simple = simple;
    game_test_media.ImageIndex = image;
    gi.Write = write;
    gi.unicast = send;
    G_TestPopAbilityConfig();
    Stb_IniCacheFree(&game.config.map_skin);
    game.config.map_skin = skin;
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
}
#endif
