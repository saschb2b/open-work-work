/* #1096: 1.29.2 edges a map that does not fill the minimap with UI\MiscData.txt [Minimap] MinimapColorBorder
 * (255,60,60,70): one line along each side of the map's area inside the frame. A wide map gets the top and bottom, a
 * tall one the sides, a square or nearly square one none (1.29.2 shots of 16 maps, PNG). We drew none. */
static vertex_t rmb_lines[4][2];
static uint32_t rmb_count;
void R_DrawUILineStrip(vertex_t const *vertices, uint32_t count) {
    T_EQ(count, 2u);
    if (rmb_count < 4 && count == 2) memcpy(rmb_lines[rmb_count], vertices, sizeof(rmb_lines[0]));
    rmb_count++;
}

/* The lines R_DrawMinimap draws in `frame` for a playable area of w x h. */
static uint32_t rmb_draw(rect_t const *frame, float w, float h) {
    static texture_t image = { .texid = 93, .width = 256, .height = 256 };
    static war3map_t map = { .width = 3, .height = 3 };
    tr.world = &map; tr.minimap = &image; tr.viewDef.entities = NULL; tr.viewDef.num_entities = 0;
    tr.viewDef.minimapWorld = MAKE(rect_t, -w * 0.5f, -h * 0.5f, w, h);
    rmb_count = 0;
    R_DrawMinimap(frame, NULL, NULL);
    return rmb_count;
}

TEST(renderer_game, minimap_edges_a_letterboxed_map_in_the_border_colour) {
    struct render_globals saved = tr;
    rect_t const frame = { 0.3f, 0.1f, 0.14f, 0.14f };
    char text[] = "[Minimap]\nMinimapColorBorder=255,61,62,71\n";
    stbIniCache_t misc = {0}, none = {0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&misc, text));
    R_W3SetMinimapColors(&misc);

    /* Twice as wide as tall: the band is 0.07 tall, centred, lines on its top and bottom across the whole width. */
    T_EQ(rmb_draw(&frame, 4096, 2048), 2u);
    FOR_LOOP(i, 2) {
        float const y = frame.y + 0.035f + (i ? 0.07f : 0.0f);
        T_FEQ(rmb_lines[i][0].position.x, frame.x, 0.0001f);
        T_FEQ(rmb_lines[i][1].position.x, frame.x + frame.w, 0.0001f);
        T_FEQ(rmb_lines[i][0].position.y, y, 0.0001f);
        T_FEQ(rmb_lines[i][1].position.y, y, 0.0001f);
        T_EQ(rmb_lines[i][0].color.r, 61); T_EQ(rmb_lines[i][0].color.g, 62); T_EQ(rmb_lines[i][0].color.b, 71);
    }
    /* Tall: the left and right sides. */
    T_EQ(rmb_draw(&frame, 2048, 4096), 2u);
    T_FEQ(rmb_lines[0][0].position.x, frame.x + 0.035f, 0.0001f);
    T_FEQ(rmb_lines[1][0].position.x, frame.x + 0.105f, 0.0001f);
    T_FEQ(rmb_lines[0][0].position.y, frame.y, 0.0001f);
    T_FEQ(rmb_lines[0][1].position.y, frame.y + frame.h, 0.0001f);
    /* Square, or nearly: none. 1.29.2 edged Footman Frenzy's 56x52 cells, not Fight of Characters' 84x88 or DotA's
     * 118x120. */
    T_EQ(rmb_draw(&frame, 4096, 4096), 0u);
    T_EQ(rmb_draw(&frame, 118 * 128, 120 * 128), 0u);
    T_EQ(rmb_draw(&frame, 84 * 128, 88 * 128), 0u);
    T_EQ(rmb_draw(&frame, 56 * 128, 52 * 128), 2u);

    /* Data without the key logs and takes 1.29.2's (60,60,70). */
    R_W3SetMinimapColors(&none);
    T_EQ(rmb_draw(&frame, 4096, 2048), 2u);
    T_EQ(rmb_lines[0][0].color.r, 60); T_EQ(rmb_lines[0][0].color.b, 70); T_EQ(rmb_lines[0][0].color.a, 255);
    Stb_IniCacheFree(&misc);
    tr = saved;
}
