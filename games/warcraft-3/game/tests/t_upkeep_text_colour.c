#ifdef BZ_TESTS
/*
 * t_upkeep_text_colour.c — the upkeep text takes its colour from its string.
 *
 * 1.29.2's GlobalStrings.fdf colours each upkeep label itself (UPKEEP_NONE "|Cff00ff00No Upkeep", UPKEEP_LOW
 * |Cffffff00, UPKEEP_HIGH |Cffff0000), and ResourceBar.fdf's ResourceBarUpkeepText sets no FontColor, so the text is
 * white under those codes. DotA v6.83c's war3mapSkin.txt sets UPKEEP_NONE=v6.83c with no code, which retail draws
 * white. We tinted the text by upkeep tier in code, so the map's version label came out green.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);

static void utc_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void utc_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_upkeep_text_colour, a_map_upkeep_text_without_a_colour_code_draws_white) {
    stbIniCache_t old_skin = game.config.map_skin, skin = { 0 };
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    color32_t const white = COLOR32_WHITE;

    reset_entities();
    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    T_NOT_NULL(hud.res.ResourceBarUpkeepText);
    T_ASSERT(Stb_IniCacheLoadBuffer(&skin, "[FrameDef]\nUPKEEP_NONE=v6.83c\n"));
    game.config.map_skin = skin;
    gi.Write = utc_write, gi.unicast = utc_unicast;
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(game.clients, 0, 0);
    UI_WriteEnd(g_edicts);
    gi.Write = write, gi.unicast = unicast;
    T_STREQ(hud.res.ResourceBarUpkeepText->Text, "v6.83c");
    T_ASSERT(!memcmp(&hud.res.ResourceBarUpkeepText->Font.Color, &white, sizeof(white)));
    game.config.map_skin = old_skin;
    Stb_IniCacheFree(&skin);
}
#endif
