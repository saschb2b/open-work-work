#ifdef BZ_TESTS
/* Enhanced Tooltips off shows each tooltip's short form, as 1.29.2 does: a command's or an item's name and cost line
 * without the description, the damage and armor icons' stat lines without the type's description, the Hero
 * attributes without their effects, and no resource-bar tooltip at all. The game marks that detail between
 * UI_TOOLTIP_DETAIL_BEGIN and _END; the client drops it (test_net_tooltip_detail.c,
 * docs/gameplay-and-sound-options.md#enhanced-tooltips). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void UI_TestFormatDamageTooltip(char *tip, size_t tip_size, char *body, size_t body_size, attackType_t type,
                                int32_t min_damage, int32_t max_damage, float range, float cooldown,
                                cstring_t upgrade_name, uint32_t upgrade_level);
void UI_TestFormatArmorTooltip(char *tip, size_t tip_size, char *body, size_t body_size, uint32_t type, float armor,
                               float move_speed, cstring_t upgrade_name, uint32_t upgrade_level);
void UI_TestSetHeroAttributesTooltip(frameDef_t *icon, cstring_t primary);
cstring_t UI_TestResourceTooltip(void);

static int ttd_image(cstring_t name) { return name && *name; }

/* The text's detail, from its first BEGIN to the END that closes it, or NULL with none; `before` gets what precedes. */
static cstring_t ttd_detail(cstring_t text, char *before, size_t size) {
    cstring_t begin = strchr(text, UI_TOOLTIP_DETAIL_BEGIN);
    snprintf(before, size, "%.*s", begin ? (int)(begin - text) : (int)strlen(text), text);
    return begin;
}

TEST(wc3_tooltip_detail, the_long_parts_are_marked_as_detail) {
    char text[1024], tip[256], body[1536], before[1536];
    frameDef_t icon = { 0 };
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    cstring_t detail;

    game_test_media.ImageIndex = ttd_image;
    UI_FormatTooltip("hfoo", "Train Footman", "A warrior.", 0, text, sizeof(text));
    game_test_media.ImageIndex = old_image;
    detail = ttd_detail(text, before, sizeof(before));
    T_ASSERT(!strncmp(before, "Train Footman|n<Icon,", 21));
    T_STREQ(detail, "\x0e|nA warrior.\x0f");

    UI_TestFormatArmorTooltip(tip, sizeof(tip), body, sizeof(body), 4, 6.0f, 270.0f, NULL, 0);
    detail = ttd_detail(body, before, sizeof(before));
    T_ASSERT(strstr(before, "Move Speed:") && !strstr(before, "\n\n"));
    T_ASSERT(detail && !strncmp(detail, "\x0e\n\n", 3) && detail[strlen(detail) - 1] == UI_TOOLTIP_DETAIL_END);
    UI_TestFormatDamageTooltip(tip, sizeof(tip), body, sizeof(body), ATK_PIERCE, 21, 36, 600.0f, 1.5f, NULL, 0);
    detail = ttd_detail(body, before, sizeof(before));
    T_ASSERT(strstr(before, "Range:") && !strstr(before, "\n\n"));
    T_ASSERT(detail && !strncmp(detail, "\x0e\n\n", 3) && detail[strlen(detail) - 1] == UI_TOOLTIP_DETAIL_END);

    /* Every effect line sits inside its own detail; the attribute names and the primary mark stay outside. */
    UI_TestSetHeroAttributesTooltip(&icon, "STR");
    T_NOT_NULL(strstr(icon.Ubertip, "Strength:\n - Primary Attribute\x0e\n - Each point increases damage by 1\x0f"));
    T_NOT_NULL(strstr(icon.Ubertip, "\x0e\n - Each point increases hit points by 25\x0f"));
    T_NOT_NULL(strstr(icon.Ubertip, "\x0f\nAgility:\x0e"));
    T_NOT_NULL(strstr(icon.Ubertip, "\x0f\nIntelligence:\x0e"));

    /* A resource tooltip is all detail: its BEGIN opens it and runs to the end of its Ubertip. */
    T_EQ(UI_TestResourceTooltip()[0], UI_TOOLTIP_DETAIL_BEGIN);
    T_NULL(strchr(UI_TestResourceTooltip(), UI_TOOLTIP_DETAIL_END));
}

/* A requirement shows with the option off too: 1.29.2 drew "Train Rifleman" and "Requires: - Blacksmith" without the
 * description (rqprobe, a Barracks with no Blacksmith). A missing research goes before the description, a locked
 * Hero level or a disable reason after it, and a second requirement keeps the first one's detail. */
TEST(wc3_tooltip_detail, requirements_stay_outside_the_detail) {
    gameCommandButton_t button = { .ubertip = "A warrior." };
    char text[1024], before[1024];

    UI_AppendTooltipRequirement(&button, "Requires: Blacksmith", true);
    UI_FormatTooltip("", "Train Rifleman", button.ubertip, 0, text, sizeof(text));
    T_STREQ(ttd_detail(text, before, sizeof(before)), "\x0e|nA warrior.\x0f");
    T_STREQ(before, "Train Rifleman|nRequires: Blacksmith");

    UI_AppendTooltipRequirement(&button, "Not enough mana", false);
    UI_FormatTooltip("", "Train Rifleman", button.ubertip, 0, text, sizeof(text));
    T_STREQ(text, "Train Rifleman|nRequires: Blacksmith\x0e|nA warrior.\x0f|nNot enough mana");

    snprintf(button.ubertip, sizeof(button.ubertip), "Heals a unit.");
    UI_AppendTooltipRequirement(&button, "Requires: Level 6", false);
    UI_FormatTooltip("", "Learn Holy Light", button.ubertip, 0, text, sizeof(text));
    T_STREQ(text, "Learn Holy Light|n\x0eHeals a unit.|n\x0fRequires: Level 6");

    button.ubertip[0] = '\0';
    UI_AppendTooltipRequirement(&button, "Requires: Level 6", false);
    UI_FormatTooltip("", "Learn Holy Light", button.ubertip, 0, text, sizeof(text));
    T_STREQ(text, "Learn Holy Light|n\x0e\x0fRequires: Level 6");
}
#endif
