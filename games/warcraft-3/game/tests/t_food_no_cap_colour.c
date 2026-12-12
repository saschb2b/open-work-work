#ifdef BZ_TESTS
/* With no food provided, 1.29.2's resource bar shows the food used alone ("2", not "2/0") in white: a probe map
 * with one Footman and no food buildings, run in retail, drew a white 2. The HUD coloured it red as over the cap,
 * so every map without supply (Sheep Tag, Fight Of Characters) showed a red food counter. Red stays for food used
 * over a real cap. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static void fnc_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void fnc_unicast(edict_t *ent) { (void)ent; }

/* The supply text's colour after the console is written for food used and the effective cap. */
static color32_t fnc_supply_colour(edict_t *ent, int32_t used, int32_t cap) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gi.Write = fnc_write, gi.unicast = fnc_unicast;
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(ent->client, used, cap);
    UI_WriteEnd(ent);
    gi.Write = old_write, gi.unicast = old_unicast;
    return hud.res.ResourceBarSupplyText->Font.Color;
}

TEST(wc3_food_no_cap_colour, food_used_with_no_food_provided_is_white_and_over_a_cap_is_red) {
    color32_t const white = COLOR32_WHITE, red = MAKE(color32_t, 255, 64, 64, 255);
    color32_t got;

    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    T_NOT_NULL(hud.res.ResourceBarSupplyText);
    got = fnc_supply_colour(&g_edicts[0], 2, 0);
    T_ASSERT(!memcmp(&got, &white, sizeof(got)));
    got = fnc_supply_colour(&g_edicts[0], 14, 10);
    T_ASSERT(!memcmp(&got, &red, sizeof(got)));
    got = fnc_supply_colour(&g_edicts[0], 5, 12);
    T_ASSERT(!memcmp(&got, &white, sizeof(got)));
}

#endif
