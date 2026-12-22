#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

/* EscMenuTemplates.fdf's EscMenuSliderTemplate in shape: the track is the ControlBackdrop child, which holds the corner
 * flags, corner size, insets and border; the slider frame itself has no backdrop. The corner flags, size and insets
 * are not retail's, so the test cannot pass on constants the writer fills in itself. */
static char const slider_fdf[] =
    "Frame \"SLIDER\" \"TrackSlider\" {\n"
    "  Width 0.125, Height 0.012,\n"
    "  SliderLayoutHorizontal,\n"
    "  ControlBackdrop \"TrackSliderBackdrop\",\n"
    "  Frame \"BACKDROP\" \"TrackSliderBackdrop\" {\n"
    "    DecorateFileNames,\n"
    "    BackdropTileBackground,\n"
    "    BackdropBackground \"EscMenuSliderBackground\",\n"
    "    BackdropCornerFlags \"UL|UR|BL|BR\",\n"
    "    BackdropCornerSize 0.007,\n"
    "    BackdropBackgroundSize 0.006,\n"
    "    BackdropBackgroundInsets 0.003 0.0035 0.004 0.0045,\n"
    "    BackdropEdgeFile \"EscMenuSliderBorder\",\n"
    "    BackdropBlendAll,\n"
    "  }\n"
    "}\n";

static uiScrollBar_t slider_art;
static uint32_t slider_writes;
static void slider_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_SLIDER || frame->buffer.size < sizeof(slider_art)) return;
    memcpy(&slider_art, frame->buffer.data, sizeof(slider_art)), slider_writes++;
}

/* Esc, Options: the Gamma and volume sliders drew their track as a black bar, the tiled background without its border,
 * because the writer took the track from the slider frame's own (empty) backdrop. The track is the ControlBackdrop. */
TEST(wc3_slider_track, slider_track_is_its_control_backdrop) {
    __typeof__(gi.Write) old_write = gi.Write;
    char fdf[sizeof(slider_fdf)];
    frameDef_t *slider, *track;

    UI_ClearTemplates();
    memcpy(fdf, slider_fdf, sizeof(fdf)); /* the parser writes into its buffer */
    T_ASSERT(UI_ParseFDF_Buffer("t_slider_track.fdf", fdf));
    slider = UI_FindFrame("TrackSlider");
    track = UI_FindFrame("TrackSliderBackdrop");
    T_NOT_NULL(slider);
    T_NOT_NULL(track);
    T_ASSERT(track->Backdrop.CornerFlags != 0 && slider->Backdrop.CornerFlags == 0);

    gi.Write = slider_write, slider_writes = 0;
    UI_ResetFrameWriteList();
    UI_WriteFrame(slider);
    gi.Write = old_write;

    T_EQ(slider_writes, 1);
    T_EQ(slider_art.background.CornerFlags, (int16_t)track->Backdrop.CornerFlags);
    T_FEQ(slider_art.background.CornerSize, 0.007f, 0.0001f);
    T_FEQ(slider_art.background.BackgroundInsets[0], 0.003f, 0.0001f);
    T_FEQ(slider_art.background.BackgroundInsets[1], 0.0035f, 0.0001f);
    T_FEQ(slider_art.background.BackgroundInsets[2], 0.004f, 0.0001f);
    T_FEQ(slider_art.background.BackgroundInsets[3], 0.0045f, 0.0001f);
    T_ASSERT(slider_art.background.Background != 0 && slider_art.background.EdgeFile != 0);
    T_ASSERT(slider_art.background.TileBackground && !slider_art.background.Opaque);

    UI_ResetFrameWriteList();
    UI_ClearTemplates();
}

/* A slider that cannot be moved, as Game Speed in a LAN game, had the live border and knob and looked as if it worked.
 * Retail's skin has a grey border and knob for it (EscMenuSliderTemplate's disabled backdrops). */
TEST(wc3_slider_track, a_slider_that_cannot_be_moved_is_grey) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(game.config.theme) old_theme = game.config.theme;
    char fdf[sizeof(slider_fdf)];
    frameDef_t *slider;

    UI_ClearTemplates();
    memcpy(fdf, slider_fdf, sizeof(fdf)); /* the parser writes into its buffer */
    T_ASSERT(UI_ParseFDF_Buffer("t_slider_track.fdf", fdf));
    T_NOT_NULL(slider = UI_FindFrame("TrackSlider"));
    memset(&game.config.theme, 0, sizeof(game.config.theme));
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.theme,
                                    "[Default]\n"
                                    "EscMenuSliderBackground=TestUI\\Textures\\slider-track.blp\n"
                                    "EscMenuSliderBorder=TestUI\\Textures\\slider-border.blp\n"
                                    "EscMenuSliderDisabledBorder=TestUI\\Textures\\slider-border-off.blp\n"
                                    "EscMenuSliderThumbButton=TestUI\\Textures\\slider-knob.blp\n"
                                    "EscMenuSliderDisabledThumbButton=TestUI\\Textures\\slider-knob-off.blp\n"));
    gi.Write = slider_write;
    FOR_LOOP(off, 2) {
        UI_SetEnabled(slider, !off);
        slider_writes = 0;
        UI_ResetFrameWriteList();
        UI_WriteFrame(slider);
        T_EQ(slider_writes, 1);
        T_EQ(slider_art.background.Background, GI_ImageIndex(&gi, "TestUI\\Textures\\slider-track.blp"));
        T_EQ(slider_art.background.EdgeFile, GI_ImageIndex(&gi, off ? "TestUI\\Textures\\slider-border-off.blp"
                                                                    : "TestUI\\Textures\\slider-border.blp"));
        T_EQ(slider_art.thumbButton.Background, GI_ImageIndex(&gi, off ? "TestUI\\Textures\\slider-knob-off.blp"
                                                                       : "TestUI\\Textures\\slider-knob.blp"));
    }
    gi.Write = old_write;
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = old_theme;
    UI_ResetFrameWriteList();
    UI_ClearTemplates();
}
#endif
