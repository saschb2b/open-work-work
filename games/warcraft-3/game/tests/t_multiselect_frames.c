#ifdef BZ_TESTS
#include "t_utils.h"

static uiFrame_t msf_frame;
static uint32_t msf_count, msf_columns;
static vec2_t msf_pitch;
static uiMultiselectItem_t msf_items[WC3_SELECTION_MAX];

static int msf_image(cstring_t name) {
    if (!name) return 0;
    if (strstr(name, "solid_white.blp")) return 31;
    if (strstr(name, "human-statbar-edge.blp")) return 32;
    return 1;
}

static void msf_capture(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->flags.type != FT_MULTISELECT) return;
    uiMultiselect_t const *multi = frame->buffer.data;
    msf_frame = *frame;
    msf_count = multi->numitems;
    msf_columns = multi->numcolumns;
    msf_pitch = multi->offset;
    memcpy(msf_items, multi->items, msf_count * sizeof(msf_items[0]));
}

TEST(wc3_multiselect_frames, authors_a_framed_classic_grid_and_keeps_compact_cells) {
    reset_entities();
    setup_test_world();
    stbIniCache_t old_theme = game.config.theme, theme = {0};
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    T_ASSERT(Stb_IniCacheLoadBuffer(&theme, "[Default]\nGroupButtonBorder=TestUI\\Textures\\solid_white.blp\n"));
    game.config.theme = theme;
    gi.Write = msf_capture;
    game_test_media.ImageIndex = msf_image;
    gameClient_t *viewer = G_GetPlayerEntityByNumber(0)->client;
    edict_t *selected[13];
    FOR_LOOP(i, 13) {
        selected[i] = alloc_test_unit(FS_SLKKey("hfoo"), (float)i * 32, 0);
        selected[i]->svflags |= SVF_MONSTER;
        selected[i]->s.player = viewer->ps.number;
        G_SelectEntity(viewer, selected[i]);
    }

    UI_WriteMultiselect(selected, 12, viewer);
    T_EQ(msf_count, 12);
    T_EQ(msf_columns, 6);
    T_FEQ(msf_pitch.x, 0.03125f, 0.0001f);
    T_FEQ(msf_pitch.y, 0.050f, 0.0001f);
    T_FEQ((float)msf_frame.points.x[FPP_MIN].offset / UI_FRAMEPOINT_SCALE, 0.309375f, 0.0001f);
    T_FEQ((float)msf_frame.points.y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE, -0.5015625f, 0.0001f);
    T_FEQ(msf_frame.size.width, 0.0296875f, 0.0001f);
    T_FEQ(msf_frame.size.height, 0.028125f, 0.0001f);
    T_FEQ(msf_frame.value, 0.00546875f, 0.0001f);
    T_EQ(msf_frame.tex.index, 31);
    T_EQ(msf_frame.tex.index2, 32);
    T_EQ(msf_items[0].entity, selected[0]->s.number);
    T_EQ(msf_items[6].entity, selected[6]->s.number);
    T_ASSERT(msf_items[6].flags & UI_MULTISELECT_ITEM_FOCUSED);

    UI_WriteMultiselect(selected, 13, viewer);
    T_EQ(msf_count, 13);
    T_EQ(msf_columns, 8);
    T_FEQ(msf_pitch.x, 0.022f, 0.0001f);
    T_FEQ(msf_pitch.y, 0.038f, 0.0001f);
    T_FEQ(msf_frame.size.width, 0.019f, 0.0001f);
    T_FEQ(msf_frame.size.height, 0.019f, 0.0001f);
    T_EQ(msf_frame.tex.index, 0);
    T_EQ(msf_frame.tex.index2, 0);
    T_EQ(msf_items[12].entity, selected[12]->s.number);
    gi.Write = old_write;
    game_test_media.ImageIndex = old_image;
    game.config.theme = old_theme;
    Stb_IniCacheFree(&theme);
    reset_entities();
}

/* A unit that changes its type in a group gets its new icon (#3323): the panel is sent again, once. */
TEST(wc3_multiselect_frames, a_type_change_in_a_group_sends_its_icons_again) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    edict_t *player, *selected[2];
    reset_entities();
    setup_test_world();
    player = G_GetPlayerEntityByNumber(0);
    player->client->connected = true;
    FOR_LOOP(i, 2) {
        selected[i] = alloc_test_unit(FS_SLKKey("hfoo"), (float)i * 32, 0);
        selected[i]->svflags |= SVF_MONSTER;
        selected[i]->s.player = 0;
        G_SelectEntity(player->client, selected[i]);
    }
    G_InitUnitOrders(selected[1]);
    gi.Write = msf_capture;
    G_RefreshInfoPanel(player);
    T_EQ(msf_count, 2);
    msf_count = 0;
    G_RefreshInfoPanel(player);
    T_EQ(msf_count, 0);

    T_ASSERT(G_TransformUnitType(selected[1], FS_SLKKey("hpea")));
    G_RefreshInfoPanel(player);
    T_EQ(msf_count, 2);
    T_EQ(msf_items[1].entity, selected[1]->s.number);
    T_ASSERT(msf_items[0].flags & UI_MULTISELECT_ITEM_FOCUSED);
    T_ASSERT(!(msf_items[1].flags & UI_MULTISELECT_ITEM_FOCUSED));
    msf_count = 0;
    G_RefreshInfoPanel(player);
    T_EQ(msf_count, 0);
    gi.Write = old_write;
    reset_entities();
}
#endif
