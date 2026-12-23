#ifdef BZ_TESTS
#include "t_utils.h"

static uiFrame_t hsp_portrait, hsp_sparkle, hsp_life, hsp_mana;
static char hsp_badge[16];
static char hsp_sparkle_sequence[16];
static bool hsp_count_frame;
static float hsp_badge_width;
static uint32_t hsp_badge_font;

static int hsp_model(cstring_t name) {
    return strstr(name, "HeroLevel") ? 17 : 1;
}

static int hsp_font(cstring_t name, uint32_t size) {
    (void)name;
    return (int)size;
}

static void hsp_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->onclick && !strncmp(frame->onclick, "herobutton ", 11))
        hsp_portrait = *frame;
    if (frame->flags.type == FT_SPRITE) {
        hsp_sparkle = *frame;
        strlcpy(hsp_sparkle_sequence, frame->text ? frame->text : "", sizeof(hsp_sparkle_sequence));
    }
    if (frame->flags.type == FT_SIMPLESTATUSBAR && frame->stat == ENT_HEALTH)
        hsp_life = *frame;
    if (frame->flags.type == FT_SIMPLESTATUSBAR && frame->stat == ENT_MANA)
        hsp_mana = *frame;
    if (frame->flags.type == FT_TEXTURE && frame->flagsvalue & UIFLAG_TEXTURE_OVERLAY) {
        hsp_count_frame = frame->tex.index != 0;
        hsp_badge_width = frame->size.width;
    }
    if (frame->flags.type == FT_TEXT && frame->text && frame->buffer.size == sizeof(uiLabel_t)) {
        strlcpy(hsp_badge, frame->text, sizeof(hsp_badge));
        hsp_badge_font = ((uiLabel_t const *)frame->buffer.data)->font;
    }
}

static void hsp_unicast(edict_t *recipient) { (void)recipient; }

static void hsp_expect_points(edict_t *player, bool has_point) {
    hsp_sparkle = (uiFrame_t){0};
    hsp_badge[0] = hsp_sparkle_sequence[0] = '\0';
    hsp_count_frame = false;
    UI_WriteUnitShortcutLayer(player);

    T_STREQ(hsp_badge, has_point ? "1" : "");
    T_EQ(hsp_count_frame, has_point);
    T_EQ(hsp_sparkle.tex.index, has_point ? 17 : 0);
    if (has_point) {
        T_FEQ(hsp_badge_width, 0.0160f, 0.0002f);
        T_EQ(hsp_badge_font, 9);
        T_ASSERT(!(hsp_sparkle.flagsvalue & UIFLAG_SPRITE_OVERLAY));
        T_EQ(hsp_sparkle.parent, hsp_portrait.number);
        T_STREQ(hsp_sparkle_sequence, "Cast");
        T_ASSERT(!hsp_sparkle.onclick && !hsp_sparkle.tooltip);
    }
}

TEST(wc3_hero_shortcut_presentation, portrait_vitals_and_unspent_point_indicator) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_model)(cstring_t) = game_test_media.ModelIndex;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;

    reset_entities();
    setup_test_world();
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    edict_t *hero = alloc_test_unit(FS_SLKKey("Hpal"), 64.0f, 64.0f);
    UnitProfile_t profile = *hero->data.UnitProfile;
    profile.art = "TestUI\\Textures\\solid_white.blp";
    hero->data.UnitProfile = &profile;
    hero->s.player = 0;
    hero->svflags |= SVF_MONSTER;
    hero->unit_state->hero.level = 4;
    hero->unit_state->hero.skillpoints = 1;
    T_ASSERT(G_UnitShowsHeroShortcut(client, hero));
    gi.Write = hsp_write;
    gi.unicast = hsp_unicast;
    game_test_media.ModelIndex = hsp_model;
    game_test_media.FontIndex = hsp_font;
    hsp_portrait = hsp_life = hsp_mana = (uiFrame_t){0};

    G_SelectEntity(client, hero);
    hsp_expect_points(player, true);
    T_FEQ(hsp_portrait.size.width, 0.0380f, 0.0002f);
    T_FEQ(hsp_portrait.size.height, 0.0380f, 0.0002f);
    T_FEQ((float)hsp_portrait.points.x[FPP_MIN].offset / UI_FRAMEPOINT_SCALE, 0.00375f, 0.0002f);
    T_FEQ(-(float)hsp_portrait.points.y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE, 0.02625f, 0.0002f);
    T_ASSERT(hsp_portrait.flagsvalue & UIFLAG_GAMEPAD_HUD_SHORTCUT);
    T_EQ((uint32_t)hsp_life.value, hero->s.number);
    T_EQ((uint32_t)hsp_mana.value, hero->s.number);
    T_ASSERT(hsp_life.flagsvalue & UIFLAG_ENTITY_STATUSBAR);
    T_ASSERT(hsp_life.flagsvalue & UIFLAG_HEALTH_GRADIENT);
    T_ASSERT(hsp_mana.flagsvalue & UIFLAG_ENTITY_STATUSBAR);
    T_EQ(hsp_mana.color.g, 0);
    T_EQ(hsp_mana.color.b, 255);

    G_DeselectEntity(client, hero);
    hsp_expect_points(player, true);
    G_SelectEntity(client, hero);
    client->shortcuts.dirty = false;
    T_ASSERT(G_HeroModifySkillPoints(hero, -1));
    T_ASSERT(client->shortcuts.dirty);
    hsp_expect_points(player, false);
    G_DeselectEntity(client, hero);
    T_ASSERT(G_HeroModifySkillPoints(hero, 1));
    hsp_expect_points(player, true);

    G_ClearUnitShortcutVitals(client);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.ModelIndex = old_model;
    game_test_media.FontIndex = old_font;
}
#endif
