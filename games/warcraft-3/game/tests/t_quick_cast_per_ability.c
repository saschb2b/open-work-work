#ifdef BZ_TESTS
/*
 * t_quick_cast_per_ability.c - a button's own Quick Cast (issue #2136, docs/games/warcraft-3/quick-cast.md).
 *
 * The Hotkeys page keeps a spell's own choice in the player's CustomKeys.txt as "QuickCast=1" or "QuickCast=0" in the
 * ability's section; a spell without one follows the player's Quick Cast option ("userinfo cl_quick_cast"). The
 * client reports the cursor with every command button's hotkey, so the game decides both: a spell marked on casts at
 * the cursor with the option off, one marked off waits for the click with the option on, and a file whose QuickCast
 * is neither 0 nor 1 keeps nothing of that line.
 */
#include "t_quick_cast.h"

/* Storm Bolt's hotkey over an enemy footman, with player 0's file `keys` and option `on`; whether it cast. */
static bool qcpa_bolt(cstring_t keys, bool on) {
    qcWorld_t w = qc_begin("-", on);
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 200);
    char number[16];
    bool cast;
    G_SetCustomKeys(0, keys);
    snprintf(number, sizeof(number), "%d", foe->s.number);
    qc_press(&w, number, "200", "0", QC_BOLT);
    cast = G_GetIssuedOrderId(w.caster) == G_OrderId("thunderbolt") && G_GetIssuedOrderTarget(w.caster) == foe;
    T_EQ(qc_targeting(&w), !cast); /* not cast: the target mode waits for the click */
    G_SetCustomKeys(0, NULL);
    qc_end(&w);
    return cast;
}

/* The issue's done-when: marked on casts with the option off, marked off asks for the click with it on. */
TEST(wc3_quick_cast_per_ability, a_buttons_own_choice_comes_before_the_option) {
    T_ASSERT(qcpa_bolt("[AHtb]\nQuickCast=1\n", false));
    T_ASSERT(!qcpa_bolt("[AHtb]\nQuickCast=0\n", true));
}

/* Without a choice of its own, or with another spell's, a spell follows the option either way; so does a player
 * whose client sent no file (Custom Keyboard Shortcuts off). */
TEST(wc3_quick_cast_per_ability, a_spell_without_its_own_choice_follows_the_option) {
    T_ASSERT(qcpa_bolt("[Aclf]\nQuickCast=0\n", true));
    T_ASSERT(!qcpa_bolt("[Aclf]\nQuickCast=1\n", false));
    T_ASSERT(qcpa_bolt(NULL, true));
    T_ASSERT(!qcpa_bolt(NULL, false));
}

/* An area spell marked on holds its preview with the option off and casts where the key is let go. */
TEST(wc3_quick_cast_per_ability, an_area_spell_marked_on_casts_on_release) {
    qcWorld_t w = qc_begin("300", false);
    vec2_t spot;
    G_SetCustomKeys(0, "[Aclf]\nQuickCast=1\n");
    qc_press(&w, "-", "300", "40", QC_CLOUD);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    qc_release(&w, "-", "320", "60");
    T_EQ(G_GetIssuedOrderId(w.caster), G_OrderId("cloudoffog"));
    T_ASSERT(G_GetIssuedOrderPoint(w.caster, &spot));
    T_FEQ(spot.x, 320, 0.01f);
    G_SetCustomKeys(0, NULL);
    qc_end(&w);
}

/* QuickCast takes 0 or 1 only: another value is logged and dropped, so the spell follows the option. The line is
 * kept beside the section's other keys, and a file without it (written before the toggle) loads as before. */
TEST(wc3_quick_cast_per_ability, the_file_keeps_only_zero_or_one) {
    qcWorld_t w = qc_begin("-", false);
    T_EQ(G_SetCustomKeys(0, "[AHtb]\nHotkey=B\nQuickCast=yes\n"), 1u);
    T_NULL(G_CustomKeyValue(0, "AHtb", "QuickCast"));
    T_EQ(G_SetCustomKeys(0, "[AHtb]\nHotkey=B\nQuickCast=1\n"), 2u);
    T_STREQ(G_CustomKeyValue(0, "AHtb", "QuickCast"), "1");
    T_EQ(G_SetCustomKeys(0, "[AHtb]\nHotkey=B\n"), 1u);
    T_NULL(G_CustomKeyValue(0, "AHtb", "QuickCast"));
    G_SetCustomKeys(0, NULL);
    qc_end(&w);
}
#endif
