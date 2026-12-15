#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/hud_local.h"
#include "../hud/hud_parts.h"

static struct {
    uint32_t roots;
    uiFrame_t wide;
    uiFrame_t clip;
    uiFrame_t game;
    uiFrame_t newest;
    uiFrame_t older;
} cv_frames;

static void cv_write(pfWriteType_t type, void const *value) {
    if (type != PF_UIFRAME || !value) return;
    uiFrame_t const *frame = value;
    if (frame->flagsvalue & UIFLAG_EXTEND_WIDESCREEN_X) {
        cv_frames.roots++;
        cv_frames.wide = *frame;
    }
    if (frame->flags.type == FT_FRAME && (frame->flagsvalue & UIFLAG_CLIP_CHILDREN))
        cv_frames.clip = *frame;
    if (frame->flags.type != FT_TEXT || !frame->text) return;
    if (!strcmp(frame->text, "Viewport map text")) cv_frames.game = *frame;
    if (strstr(frame->text, "Newest viewport line")) cv_frames.newest = *frame;
    if (strstr(frame->text, "Older viewport line")) cv_frames.older = *frame;
}

TEST(wc3_chat_viewport, only_chat_anchors_to_the_full_screen_in_both_hud_modes) {
    reset_entities();
    setup_test_world();
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = ent->client;
    client->connected = true;
    client->chat.to = CHAT_TO_ALL;
    client->ps.client_ui_state = CLIENT_UI_GAME;
    level.mapinfo = NULL;
    UI_LoadHudMessage();
    UI_ShowText(ent, &MAKE(vec2_t, 0.3f, 0.1f), "Viewport map text", 4);
    G_ClientCommand(ent, 2, (cstring_t[]){ "say_all", "Older viewport line" });
    G_ClientCommand(ent, 2, (cstring_t[]){ "say_all", "Newest viewport line" });

    __typeof__(gi.Write) const old_write = gi.Write;
    bool const was_modern = UI_ClientModernHud(client);
    gi.Write = cv_write;
    FOR_LOOP(mode, 2) {
        memset(&cv_frames, 0, sizeof(cv_frames));
        UI_SetClientModernHud(client, mode != 0);
        WriteStoredMessageLayer(ent);

        T_EQ(cv_frames.roots, 1u);
        T_NE(cv_frames.wide.number, 0u);
        T_EQ(cv_frames.clip.parent, cv_frames.wide.number);
        T_EQ(cv_frames.clip.points.x[FPP_MIN].targetPos, FPP_MIN);
        T_EQ(cv_frames.clip.points.x[FPP_MIN].offset, (int16_t)(0.00625f * UI_FRAMEPOINT_SCALE));
        T_EQ(cv_frames.clip.points.y[FPP_MAX].targetPos, FPP_MAX);
        T_EQ(cv_frames.clip.points.y[FPP_MAX].offset, (int16_t)(0.21f * UI_FRAMEPOINT_SCALE));
        T_NE(cv_frames.game.number, 0u);
        T_NE(cv_frames.game.parent, cv_frames.clip.number);
        T_NE(cv_frames.game.parent, cv_frames.wide.number);
        T_EQ(cv_frames.newest.parent, cv_frames.clip.number);
        T_EQ(cv_frames.older.parent, cv_frames.clip.number);
        T_EQ(cv_frames.newest.points.y[FPP_MAX].targetPos, FPP_MAX);
        T_EQ(cv_frames.older.points.y[FPP_MAX].relativeTo, cv_frames.newest.number);
        T_EQ(cv_frames.older.points.y[FPP_MAX].targetPos, FPP_MIN);
    }
    gi.Write = old_write;
    UI_SetClientModernHud(client, was_modern);
}
#endif
