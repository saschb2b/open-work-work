#ifdef BZ_TESTS
/* The font size of the hit point and mana texts under the portrait (#1035). 1.29.2 draws them larger than our other
 * HUD text: in its 1024x768 frames (tools/parity/probes/portrait-hp.j) FRIZQT's 0, 3 and 9 step 9, 8 and 9 pixels,
 * as they do at 0.011 of the UI height; at HUD_FONT_SIZE, 0.010, they stepped 8, so `20000 / 20000` was 91 pixels and
 * showed where 1.29.2 drops it as wider than the 98-pixel bar. */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define PTS_SIZE 11 // thousandths of the UI height; the portrait texts' font, from 1.29.2's steps above

static uint32_t pts_health, pts_mana;
static void pts_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    uint32_t font;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_STRING) return;
    if (!frame->buffer.data || frame->buffer.size < sizeof(uiLabel_t)) return;
    font = ((uiLabel_t const *)frame->buffer.data)->font;
    if (frame->stat == UI_STAT_SELECTION_HEALTH_TEXT) pts_health = font;
    if (frame->stat == UI_STAT_SELECTION_MANA_TEXT) pts_mana = font;
}
static void pts_unicast(edict_t *ent) { (void)ent; }
static int pts_font(cstring_t name, uint32_t size) { (void)name; return (int)size; } // the size stands as the index

TEST(wc3_portrait_text_size, health_and_mana_use_1_29_2s_larger_font) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    edict_t *priest;

    reset_entities();
    setup_test_world();
    g_edicts[0].client = game.clients;
    game.clients[0].ps.number = 0;
    priest = alloc_test_unit(MAKEFOURCC('h','m','p','r'), 0, 0);
    T_NOT_NULL(priest);
    priest->s.player = 0;
    priest->health.value = priest->health.max_value = 290;
    priest->mana.value = priest->mana.max_value = 200;
    G_SelectEntity(game.clients, priest);
    pts_health = pts_mana = 0;
    gi.Write = pts_write;
    gi.unicast = pts_unicast;
    game_test_media.FontIndex = pts_font;
    UI_WriteSelectedPortraitLayer(g_edicts);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.FontIndex = old_font;
    G_DeselectEntity(game.clients, priest);
    T_EQ(pts_health, (uint32_t)PTS_SIZE);
    T_EQ(pts_mana, (uint32_t)PTS_SIZE);
    reset_entities();
    setup_test_world();
}
#endif
