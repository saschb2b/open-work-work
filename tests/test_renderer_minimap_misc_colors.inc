/* #1096: 1.29.2 draws minimap contacts in UI\MiscData.txt's [FogOfWar] colours (A,R,G,B): FogColorPlayer the
 * viewer's own, FogColorAlly and FogColorEnemy with ally colours on, FogColorCreepNormal the neutral players', and a
 * building remembered in fog at FogColorFogMaskAlpha of its colour. The Classic palette takes them; Reforged keeps its
 * player colours 2 and 0 for allies and enemies. Before, allies and enemies were palette colours in both, the neutral
 * blue and the 192 constants measured from shots. */
static char rmmc_palette[4];
static cstring_t rmmc_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "r_player_colors") ? rmmc_palette : fallback;
}

/* One ordinary contact's colour as a minimap draw takes it: R_DrawMinimapEntityMarkers picks the alliance colours. */
static color32_t rmmc_color(uint32_t owner, uint32_t flags, float y) {
    renderEntity_t const contact = { .owner = owner, .flags = flags, .origin = { -64, y, 0 } };
    color32_t color;
    R_DrawMinimapEntityMarkers();
    R_MinimapOrdinaryContactTexture(&contact, &color);
    return color;
}
#define RMMC_IS(c, R, G, B) do { color32_t const k = (c); T_EQ(k.r, R); T_EQ(k.g, G); T_EQ(k.b, B); } while (0)

TEST(renderer_game, minimap_colours_come_from_fog_of_war_data) {
    struct render_globals saved = tr;
    cstring_t (*saved_cvar)(cstring_t, cstring_t) = ri.CvarString;
    char text[] = "[FogOfWar]\nFogColorPlayer=255,250,251,252\nFogColorAlly=255,1,2,3\nFogColorEnemy=255,200,5,6\n"
                  "FogColorCreepNormal=255,7,8,9\nFogColorFogMaskAlpha=128\n";
    stbIniCache_t misc = {0}, none = {0};
    war3map_t map = { .width = 3, .height = 3, .center = { -128, -128 } };
    uint8_t const grid[] = { 255, 255, 128, 255 }; /* (-64,64) is in fog, (-64,-64) in sight */
    tr.world = &map;
    tr.viewDef.player = 0;
    tr.viewDef.game_variant = WC3_MINIMAP_ALLY_COLOR_MINIMAP;
    tr.viewDef.entities = NULL;
    tr.viewDef.fow_width = tr.viewDef.fow_height = 2;
    tr.viewDef.fow_data = grid;
    tr.viewDef.rdflags = 0;
    ri.CvarString = rmmc_cvar;
    T_ASSERT(Stb_IniCacheLoadBuffer(&misc, text));
    R_W3SetMinimapColors(&misc);

    snprintf(rmmc_palette, sizeof(rmmc_palette), "0"); /* Classic: the data's own */
    RMMC_IS(rmmc_color(0, 0, -64), 250, 251, 252);
    RMMC_IS(rmmc_color(2, 0, -64), 1, 2, 3);
    RMMC_IS(rmmc_color(1, RF_HOSTILE, -64), 200, 5, 6);
    RMMC_IS(rmmc_color(PLAYER_NEUTRAL_AGGRESSIVE, RF_HOSTILE, -64), 7, 8, 9);
    RMMC_IS(rmmc_color(1, RF_HOSTILE | RF_BUILDING, 64), 100, 3, 3); /* 128/255 of it in fog */

    snprintf(rmmc_palette, sizeof(rmmc_palette), "1"); /* Reforged: its player colours 2 and 0 */
    RMMC_IS(rmmc_color(2, 0, -64), 26, 228, 181);
    RMMC_IS(rmmc_color(1, RF_HOSTILE, -64), 248, 4, 2);
    RMMC_IS(rmmc_color(PLAYER_NEUTRAL_AGGRESSIVE, RF_HOSTILE, -64), 7, 8, 9);

    /* Data without the section logs and takes 1.29.2's stock values. */
    R_W3SetMinimapColors(&none);
    snprintf(rmmc_palette, sizeof(rmmc_palette), "0");
    RMMC_IS(rmmc_color(0, 0, -64), 255, 255, 255);
    RMMC_IS(rmmc_color(2, 0, -64), 0, 255, 210);
    RMMC_IS(rmmc_color(PLAYER_NEUTRAL_AGGRESSIVE, RF_HOSTILE, -64), 0, 0, 50);
    RMMC_IS(rmmc_color(1, RF_HOSTILE | RF_BUILDING, 64), 192, 0, 0);
    Stb_IniCacheFree(&misc);
    ri.CvarString = saved_cvar;
    tr = saved;
}
#undef RMMC_IS
