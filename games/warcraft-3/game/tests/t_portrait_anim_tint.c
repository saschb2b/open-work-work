#ifdef BZ_TESTS
/* Unit portrait animation properties and vertex-color tinting (issue #2800).
 * Retail 1.29.2 applies UnitProfile.animProps (upgrade,first/second/third) and runtime
 * AddUnitAnimationProperties (alternate) to the 3D portrait, tints it with unit vertex color
 * (authored UnitUI RGB and SetUnitVertexColor RGBA, hiding it at alpha 0 while keeping click),
 * and refreshes the portrait when either changes on a selected unit. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static char pat_anim[128];
static char pat_onclick[64];
static color32_t pat_color;
static uint32_t pat_model;
static uint32_t pat_frames;
static uiFrame_t pat_frame;

static void pat_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_PORTRAIT) return;
    pat_frames++;
    pat_frame = *frame;
    pat_model = frame->tex.index;
    pat_color = frame->color;
    strlcpy(pat_anim, frame->text ? frame->text : "", sizeof(pat_anim));
    strlcpy(pat_onclick, frame->onclick ? frame->onclick : "", sizeof(pat_onclick));
}
static void pat_unicast(edict_t *ent) { (void)ent; }
static int pat_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

static void pat_capture(edict_t *unit) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    G_SelectEntity(game.clients, unit);
    pat_frames = pat_model = 0;
    pat_color = (color32_t){ 0 };
    pat_anim[0] = pat_onclick[0] = '\0';
    gi.Write = pat_write;
    gi.unicast = pat_unicast;
    game_test_media.FontIndex = pat_font;
    UI_WriteSelectedPortraitLayer(g_edicts);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.FontIndex = old_font;
    G_DeselectEntity(game.clients, unit);
}

TEST(wc3_portrait_anim_tint, portrait_carries_animation_properties_and_vertex_color) {
    edict_t *unit;

    reset_entities();
    setup_test_world();
    g_edicts[0].client = game.clients;
    game.clients[0].ps.number = 0;
    game.clients[0].connected = true;

    unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0, 0);
    T_NOT_NULL(unit);
    unit->s.player = 0;
    unit->s.model = 77;
    unit->animation_props = "";

    /* Base unit sends plain "Portrait" and opaque white. */
    pat_capture(unit);
    T_EQ(pat_frames, 1u);
    T_EQ(pat_model, 77u);
    T_STREQ(pat_anim, "Portrait");
    T_EQ(pat_color.r, 255); T_EQ(pat_color.g, 255); T_EQ(pat_color.b, 255); T_EQ(pat_color.a, 255);

    /* The rectangle 1.29.2 draws at 1024x768, 1600x1200 and 1920x1080, seen with empty console art (#2895). */
    T_EQ(pat_frame.points.x[FPP_MIN].offset, (int16_t)(0.207f * UI_FRAMEPOINT_SCALE));
    T_EQ(pat_frame.points.y[FPP_MIN].offset, (int16_t)(-0.484f * UI_FRAMEPOINT_SCALE));
    T_FEQ(pat_frame.size.width, 0.090f, 0.0001f);
    T_FEQ(pat_frame.size.height, 0.0855f, 0.0001f);

    /* Tiered building animProps ("upgrade,first") travels in portrait animation text. */
    unit->animation_props = G_InternAnimationName("upgrade,first");
    pat_capture(unit);
    T_STREQ(pat_anim, "Portrait upgrade first");

    /* Runtime AddUnitAnimationProperties updates tags and invalidates a selected unit's portrait. */
    unit->animation_props = "";
    G_SelectEntity(game.clients, unit);
    game.clients[0].presentation_dirty = false;
    G_AddUnitAnimationProperties(unit, "alternate", true);
    T_ASSERT(game.clients[0].presentation_dirty);
    G_DeselectEntity(game.clients, unit);
    pat_capture(unit);
    T_STREQ(pat_anim, "Portrait alternate");

    /* Authored or scripted RGBA vertex color tints the portrait; alpha 0 hides model but keeps click. */
    unit->vertex_color = MAKE(color32_t, 255, 0, 0, 128);
    G_SetUnitFlag(unit, UNIT_FLAG_VERTEX_COLOR_SET, true);
    pat_capture(unit);
    T_EQ(pat_model, 77u);
    T_EQ(pat_color.r, 255); T_EQ(pat_color.g, 0); T_EQ(pat_color.b, 0); T_EQ(pat_color.a, 128);

    unit->vertex_color = MAKE(color32_t, 255, 0, 0, 0);
    pat_capture(unit);
    T_EQ(pat_frames, 1u);
    T_EQ(pat_model, 0u);
    T_ASSERT(strncmp(pat_onclick, "+portraitcamera ", 16) == 0);

    reset_entities();
    setup_test_world();
}
#endif
