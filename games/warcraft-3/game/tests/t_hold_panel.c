#ifdef BZ_TESTS
/* The panel of a selected holder with units aboard, as photographed in 1.29.2 with
 * tools/parity/probes/input-hold-panel.j (docs/games/warcraft-3/hold-panel.md, #3298): where the seats stand, which
 * icons and life bars they show, the line under the name and who sees it at all. */
#include "t_utils.h"
#include "../skills/s_cargo_query.h"

#define HDP_FRAMES 48 // frames; ten seats, each with a socket, an icon and a life bar, and the panel's own frames
#define HDP_PIXEL(V) ((V) / UI_FRAMEPOINT_SCALE * 1280.0f) // one UI unit is 1280 pixels at 1024x768, both ways

static struct { uiFrame_t frame; char onclick[32], tip[128]; } hdp[HDP_FRAMES];
static uint32_t hdp_count;
static char hdp_images[16][96]; /* registered art; a frame's tex.index is the place, from 1 */

static int hdp_image(cstring_t name) {
    FOR_LOOP(i, 16) {
        if (!*hdp_images[i]) strlcpy(hdp_images[i], name ? name : "", sizeof(hdp_images[i]));
        if (!strcmp(hdp_images[i], name ? name : "")) return (int)i + 1;
    }
    return 0;
}

static void hdp_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || hdp_count >= HDP_FRAMES) return;
    hdp[hdp_count].frame = *frame;
    snprintf(hdp[hdp_count].onclick, sizeof(hdp[0].onclick), "%s", frame->onclick ? frame->onclick : "");
    snprintf(hdp[hdp_count].tip, sizeof(hdp[0].tip), "%s", frame->tooltip ? frame->tooltip : "");
    hdp_count++;
}

static void hdp_unicast(edict_t *ent) { (void)ent; }

/* Every dimmed icon exists; anything else is the fixture archive's to answer. */
static bool (*hdp_old_access)(cstring_t, gameAssetMode_t, gameAssetIO_t *);
static bool hdp_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    return (mode == GAME_ASSET_PROBE && path && strstr(path, "DISBTN")) || hdp_old_access(path, mode, io);
}

/* The place in hdp of the nth frame drawn with `art`, -1 when there are fewer. */
static int hdp_find(cstring_t art, uint32_t nth) {
    FOR_LOOP(i, hdp_count)
        if (hdp[i].frame.tex.index && strstr(hdp_images[hdp[i].frame.tex.index - 1], art) && !nth--) return (int)i;
    return -1;
}

static uint32_t hdp_number(cstring_t art) {
    uint32_t n = 0;
    while (hdp_find(art, n) >= 0) n++;
    return n;
}

/* The middle of a frame in pixels at 1024x768. */
static float hdp_x(int at) {
    return at < 0 ? -1.0f : HDP_PIXEL(hdp[at].frame.points.x[FPP_MIN].offset) + hdp[at].frame.size.width * 640.0f;
}
static float hdp_y(int at) {
    return at < 0 ? -1.0f : hdp[at].frame.size.height * 640.0f - HDP_PIXEL(hdp[at].frame.points.y[FPP_MIN].offset);
}

typedef struct {
    slkTestData_t *rows, *old_rows;
    stbIniCache_t skin, theme;
    SimpleInfoPanel_t simple;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int (*image)(cstring_t);
    edict_t *player, *holder;
    UnitAbilities_t skills;
    UnitData_t size[MAX_CARGO];
} hdpFixture_t;

static UnitProfile_t const hdp_grunt = { .art = "Icons\\BTNGrunt.blp", .uberTip = "Fixture fighter." };
static UnitProfile_t const hdp_wagon = { .art = "Icons\\BTNWagon.blp", .uberTip = "Fixture siege." };

/* A holder of player 0 whose hold is of the type `code` and has `seats`. */
static void hdp_begin(hdpFixture_t *f, cstring_t code, uint32_t seats) {
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    char slk[512];

    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    snprintf(slk, sizeof(slk), "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
             "C;Y2;X1;K\"Shld\"\nC;X2;K\"%s\"\nC;X3;K1\nC;X4;K%u\n"
             "C;Y3;X1;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K1\nC;X4;K10\nE\n", code, (unsigned)seats);
    f->rows = parse_slk_string(slk), f->old_rows = G_SetSLKRows("AbilityData", f->rows);
    f->skin = game.config.map_skin, f->theme = game.config.theme;
    game.config.map_skin = game.config.theme = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.map_skin, "[CustomSkin]\nCargoBackdrop=Slot.blp\n"));
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.theme, "[Default]\nCommandButtonDisabledArtPath=Dimmed\\\n"));
    T_ASSERT(G_TestPushAbilityConfig("[Categories]\nMechanicalClass=Mechanisch\n[ogru]\nArt=Icons\\BTNGrunt.blp\n"));
    f->simple = hud.simple;
    FOR_LOOP(i, sizeof(hud.simple) / sizeof(*frames)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    hud.simple.SimpleClassValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelUnitDetail);
    hud.simple.SimpleHoldNameValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelCargoDetail);
    hud.simple.SimpleHoldDescriptionValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelCargoDetail);
    f->write = gi.Write, f->unicast = gi.unicast, f->image = game_test_media.ImageIndex;
    hdp_old_access = gi.AccessAsset;
    gi.Write = hdp_write, gi.unicast = hdp_unicast, game_test_media.ImageIndex = hdp_image, gi.AccessAsset = hdp_access;
    memset(hdp_images, 0, sizeof(hdp_images));

    f->player = G_GetPlayerEntityByNumber(0);
    f->skills.abilList = "Shld";
    f->holder = alloc_test_unit(FS_SLKKey("obot"), 0, 0);
    f->holder->s.player = 0;
    f->holder->data.UnitAbilities = &f->skills;
}

static void hdp_end(hdpFixture_t *f) {
    gi.Write = f->write, gi.unicast = f->unicast, game_test_media.ImageIndex = f->image;
    gi.AccessAsset = hdp_old_access;
    hud.simple = f->simple;
    G_TestPopAbilityConfig();
    Stb_IniCacheFree(&game.config.map_skin);
    Stb_IniCacheFree(&game.config.theme);
    game.config.map_skin = f->skin, game.config.theme = f->theme;
    reset_entities();
    G_SetSLKRows("AbilityData", f->old_rows);
    free_slk_rows(f->rows);
}

/* A unit aboard that takes `size` seats, with 350 of its 700 life. */
static edict_t *hdp_board(hdpFixture_t *f, uint32_t size) {
    cargo_t *hold = G_AddCargo(f->holder);
    edict_t *unit = alloc_test_unit(FS_SLKKey("ogru"), 0, 0);
    if (unit->data.UnitData) f->size[hold->count] = *unit->data.UnitData;
    f->size[hold->count].cargoSize = (int32_t)size;
    unit->data.UnitData = &f->size[hold->count];
    unit->data.UnitProfile = size > 1 ? &hdp_wagon : &hdp_grunt;
    unit->s.player = f->holder->s.player;
    unit->health.value = 350, unit->health.max_value = 700;
    hold->units[hold->count++] = unit;
    return unit;
}

static void hdp_draw(hdpFixture_t *f, uint32_t viewer) {
    gameClient_t *client = G_GetPlayerEntityByNumber(viewer)->client;
    hdp_count = 0;
    UI_SetCurrentClient(client);
    UI_WriteStart(LAYER_INFOPANEL);
    UI_WriteSingleInfo(f->holder, client);
    UI_SetCurrentClient(NULL);
}

/* The middle of 1.29.2's first socket at 1024x768. They are 49 pixels apart, 58 between two rows, all round one. The old row of icons a third
 * smaller ran from the left behind the inventory. */
TEST(wc3_hold_panel, the_seats_stand_round_the_middle_of_the_panel) {
    static struct { uint32_t seats, cols, rows; float x, y; } const want[] = {
        { 1, 1, 1, 516, 704 },
        { 2, 2, 1, 492, 704 },
        { 3, 3, 1, 468, 704 },
        { 4, 2, 2, 492, 675 },
        { 5, 5, 1, 419, 704 },
        { 6, 3, 2, 468, 675 },
        { 7, 3, 2, 468, 675 }, /* the seventh and the ninth seat have no socket */
        { 8, 4, 2, 443, 675 },
        { 9, 4, 2, 443, 675 },
        { 10, 5, 2, 419, 675 },
    };
    FOR_LOOP(i, sizeof(want) / sizeof(want[0])) {
        hdpFixture_t f;
        hdp_begin(&f, "Acar", want[i].seats);
        FOR_LOOP(n, want[i].seats) hdp_board(&f, 1);
        hdp_draw(&f, 0);
        T_EQ(hdp_number("Slot.blp"), want[i].cols * want[i].rows);
        T_EQ(hdp_number("BTNGrunt.blp"), want[i].cols * want[i].rows);
        FOR_LOOP(slot, want[i].cols * want[i].rows) {
            int const at = hdp_find("Slot.blp", slot);
            T_FEQ(hdp_x(at), want[i].x + (float)(slot % want[i].cols) * 49.0f, 1.5f);
            T_FEQ(hdp_y(at), want[i].y + (float)(slot / want[i].cols) * 58.0f, 1.5f);
        }
        hdp_end(&f);
    }
}

/* A Siege Engine takes four seats: its icon with its life in the first, the dark icon alone in the other three. */
TEST(wc3_hold_panel, a_large_unit_fills_its_seats_with_dark_icons) {
    hdpFixture_t f;
    hdp_begin(&f, "Acar", 8);
    hdp_board(&f, 1), hdp_board(&f, 4), hdp_board(&f, 1);
    hdp_draw(&f, 0);
    T_EQ(hdp_number("Slot.blp"), 8);
    T_EQ(hdp_number("Icons\\BTNGrunt.blp"), 2);
    T_EQ(hdp_number("Icons\\BTNWagon.blp"), 1);
    T_EQ(hdp_number("Dimmed\\DISBTNWagon.blp"), 3);
    T_EQ(hdp_number("SimpleHpBarConsoleSmall"), 3);
    T_STREQ(hdp[hdp_find("BTNGrunt.blp", 0)].onclick, "cargounload 0");
    T_STREQ(hdp[hdp_find("Icons\\BTNWagon.blp", 0)].onclick, "cargounload 1");
    T_STREQ(hdp[hdp_find("BTNGrunt.blp", 1)].onclick, "cargounload 2");
    FOR_LOOP(i, 3) {
        int const dark = hdp_find("DISBTNWagon.blp", i);
        T_ASSERT(dark >= 0);
        if (dark < 0) continue;
        T_STREQ(hdp[dark].onclick, ""); /* the last of them, clicked, let nobody out */
        T_STREQ(hdp[dark].tip, hdp[hdp_find("Icons\\BTNWagon.blp", 0)].tip);
    }
    T_FEQ(hdp_x(hdp_find("BTNGrunt.blp", 1)) - hdp_x(hdp_find("BTNGrunt.blp", 0)), 49.0f, 1.5f); /* the sixth seat */
    T_FEQ(hdp_y(hdp_find("BTNGrunt.blp", 1)) - hdp_y(hdp_find("BTNGrunt.blp", 0)), 58.0f, 1.5f);
    hdp_end(&f);
}

/* The tooltip is the unit's name with its description, as on the button that trains it; it was the name alone. */
TEST(wc3_hold_panel, a_passenger_has_its_description) {
    hdpFixture_t f;
    hdp_begin(&f, "Abun", 4);
    edict_t *unit = hdp_board(&f, 1);
    hdp_draw(&f, 0);
    int const at = hdp_find("BTNGrunt.blp", 0);
    T_ASSERT(at >= 0);
    T_ASSERT(at >= 0 && strstr(hdp[at].tip, "Fixture fighter."));
    T_ASSERT(at >= 0 && !strncmp(hdp[at].tip, G_UnitDisplayName(unit), strlen(G_UnitDisplayName(unit))));
    hdp_end(&f);
}

/* Only the name stands over two rows. Over a single one is the line under it: the gold left in an Entangled Gold Mine,
 * another holder's class. Ours showed neither, and the ship's class over its empty hold only. */
TEST(wc3_hold_panel, one_row_leaves_room_for_a_line_under_the_name) {
    hdpFixture_t f;
    frameDef_t const *line, *name;
    FOR_LOOP(i, 2) {
        hdp_begin(&f, "Aenc", i ? 5 : 8);
        f.skills.abilList = "Shld,Aegm";
        f.holder->resources = 4990;
        hdp_board(&f, 1);
        hdp_draw(&f, 0);
        line = hud.simple.SimpleHoldDescriptionValue, name = hud.simple.SimpleHoldNameValue;
        T_STREQ(name->Text ? name->Text : "", G_UnitDisplayName(f.holder));
        T_EQ(line->hidden, !i);
        if (i) T_ASSERT(line->Text && strstr(line->Text, "4990"));
        hdp_end(&f);
    }
    FOR_LOOP(i, 2) {
        hdp_begin(&f, "Acar", i ? 5 : 10);
        f.holder->data.UnitBalance = &(UnitBalance_t){ .type = "Mechanical" };
        hdp_board(&f, 1);
        hdp_draw(&f, 0);
        line = hud.simple.SimpleHoldDescriptionValue;
        T_EQ(line->hidden, !i);
        if (i) T_STREQ(line->Text, "Mechanisch");
        G_GetCargo(f.holder)->count = 0;
        hdp_draw(&f, 0); /* empty, it has the panel of any unit */
        T_EQ(hdp_number("Slot.blp"), 0);
        T_STREQ(hud.simple.SimpleClassValue->Text, "Mechanisch");
        hdp_end(&f);
    }
}

/* Whoever may give the holder orders sees who is aboard. An enemy and an ally read its ordinary panel; ours showed them
 * the passengers of every holder but the ship. */
TEST(wc3_hold_panel, only_who_commands_the_holder_sees_inside) {
    hdpFixture_t f;
    hdp_begin(&f, "Acar", 8);
    hdp_board(&f, 1);
    hdp_draw(&f, 1);
    T_EQ(hdp_number("BTNGrunt.blp") + hdp_number("Slot.blp") + hdp_number("SimpleHpBarConsoleSmall"), 0);
    uint32_t const mine = level.alliances[0][1], theirs = level.alliances[1][0];
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
    hdp_draw(&f, 1);
    T_EQ(hdp_number("BTNGrunt.blp"), 0);
    level.alliances[0][1] |= 1u << ALLIANCE_SHARED_CONTROL;
    hdp_draw(&f, 1);
    T_EQ(hdp_number("BTNGrunt.blp"), 1);
    level.alliances[0][1] = mine, level.alliances[1][0] = theirs;
    hdp_end(&f);
}

/* A corpse has no life to show. */
TEST(wc3_hold_panel, a_corpse_has_no_life_bar) {
    hdpFixture_t f;
    hdp_begin(&f, "Amtc", 8);
    edict_t *corpse = hdp_board(&f, 1);
    corpse->health.value = 0;
    corpse->svflags |= SVF_DEADMONSTER;
    corpse->aiflags |= AI_CORPSE_IN_CARGO;
    hdp_draw(&f, 0);
    T_EQ(hdp_number("BTNGrunt.blp"), 1);
    T_EQ(hdp_number("SimpleHpBarConsoleSmall"), 0);
    hdp_end(&f);
}

/* A passenger is in no snapshot, so the panel is sent anew when one heals or is hurt, and only then. Ours did that for
 * the ship alone. The gold line follows the mine the same way. */
TEST(wc3_hold_panel, the_panel_follows_life_and_gold) {
    hdpFixture_t f;
    hdp_begin(&f, "Aenc", 5);
    f.skills.abilList = "Shld,Aegm";
    f.holder->resources = 500;
    edict_t *unit = hdp_board(&f, 1);
    G_SelectEntity(f.player->client, f.holder);
    Get_Portrait_f(f.player);
    hdp_count = 0;
    G_RefreshInfoPanel(f.player);
    T_EQ(hdp_count, 0);
    unit->health.value = 700;
    G_RefreshInfoPanel(f.player);
    T_EQ(hdp_number("SimpleHpBarConsoleSmall"), 1);
    hdp_count = 0;
    G_RefreshInfoPanel(f.player);
    T_EQ(hdp_count, 0);
    f.holder->resources = 490;
    G_RefreshInfoPanel(f.player);
    T_ASSERT(hdp_count > 0);
    T_ASSERT(strstr(hud.simple.SimpleHoldDescriptionValue->Text, "490"));
    hdp_end(&f);
}
#endif
