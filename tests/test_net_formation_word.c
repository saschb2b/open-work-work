/* test_net_formation_word.c — Alt adds "formation" to an order, after Shift's "queue" and before Ctrl's "subgroup",
 * only while the player has the Formation toggle option on (cl_formation_toggle), as 1.29.2's Alt flips formation
 * movement for one move or attack order (docs/games/warcraft-3/formation-movement.md). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);

static struct {
    cstring_t toggle, subgroup; /* the two options */
    uint32_t mods;              /* KEY_MOD_* held */
    cstring_t words;            /* what the order ends in */
} const fw_rows[] = {
    { "1", "0", KEY_MOD_ALT, " formation" },
    { "1", "0", KEY_MOD_SHIFT | KEY_MOD_ALT, " queue formation" },
    { "1", "1", KEY_MOD_ALT | KEY_MOD_CTRL, " formation subgroup" },
    { "1", "1", KEY_MOD_SHIFT | KEY_MOD_ALT | KEY_MOD_CTRL, " queue formation subgroup" },
    { "1", "0", KEY_MOD_SHIFT, " queue" },
    { "0", "0", KEY_MOD_ALT, "" },
    { "0", "1", KEY_MOD_ALT | KEY_MOD_CTRL, " subgroup" },
};

TEST(client_screen, alt_adds_formation_to_orders_when_the_toggle_is_on) {
    test_client_stubs_init();
    FOR_LOOP(i, sizeof(fw_rows) / sizeof(*fw_rows)) {
        test_client_stubs_set_cvar("cl_formation_toggle", fw_rows[i].toggle);
        test_client_stubs_set_cvar("cl_subgroup_order", fw_rows[i].subgroup);
        T_STREQ(CL_OrderModifierWords(fw_rows[i].mods), fw_rows[i].words);
    }
    test_client_stubs_set_cvar("cl_formation_toggle", "1");
    test_client_stubs_set_cvar("cl_subgroup_order", "0");
}
