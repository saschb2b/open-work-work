#ifdef BZ_TESTS
/*
 * t_quick_cast.c - Quick Cast (issue #569, docs/games/warcraft-3/quick-cast.md).
 *
 * A command button's hotkey reaches the game as "quickcast <entity> <x> <y> <command>": the cursor's target, then the
 * command the hotkey sends anyway. With the player's option on, when that command opens a spell's target mode, the
 * game finishes it at once as the click on that target would, or, for a spell with an area preview, when the key is
 * let go ("-quickcast <entity> <x> <y>"). The unit gets the same order a click gives; an invalid target fails as the
 * click does and leaves the target mode open.
 * The world is t_quick_cast.h's; the per-ability choice is t_quick_cast_per_ability.c's.
 */
#include "t_quick_cast.h"

/* The issue's probe: Storm Bolt's hotkey over an enemy casts at once, as the click on it would. */
TEST(wc3_quick_cast, unit_target_hotkey_casts_on_the_unit_under_the_cursor) {
    qcWorld_t w = qc_begin("-", true);
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 200);
    char number[16];
    snprintf(number, sizeof(number), "%d", foe->s.number);
    qc_press(&w, number, "200", "0", QC_BOLT);
    T_EQ(G_GetIssuedOrderId(w.caster), G_OrderId("thunderbolt"));
    T_EQ(G_GetIssuedOrderTarget(w.caster), foe);
    T_ASSERT(!qc_targeting(&w));
    qc_end(&w);
}

/* A point spell without an area preview casts at the cursor's ground point on the press, also over a unit. */
TEST(wc3_quick_cast, point_target_hotkey_casts_at_the_cursor) {
    qcWorld_t w = qc_begin("-", true);
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 300);
    char number[16];
    snprintf(number, sizeof(number), "%d", foe->s.number);
    qc_press(&w, number, "300", "40", QC_CLOUD);
    qc_expect_point(w.caster, 300, 40);
    T_ASSERT(!qc_targeting(&w));
    qc_end(&w);
}

/* An area spell keeps its target mode while the key is held and casts where the cursor is when it is let go. */
TEST(wc3_quick_cast, area_hotkey_casts_on_release) {
    qcWorld_t w = qc_begin("300", true);
    qc_press(&w, "-", "300", "40", QC_CLOUD);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_ASSERT(qc_targeting(&w));
    qc_release(&w, "-", "320", "60");
    qc_expect_point(w.caster, 320, 60);
    T_ASSERT(!qc_targeting(&w));
    qc_end(&w);
}

/* Escape (the Cancel button's command) or a right-click while the area key is held cancels: the release casts nothing. */
TEST(wc3_quick_cast, cancel_while_held_drops_the_release) {
    FOR_LOOP(i, 2) {
        qcWorld_t w = qc_begin("300", true);
        qc_press(&w, "-", "300", "40", QC_CLOUD);
        if (i) G_ClientCommand(w.player, 3, (cstring_t[]){ "smart", "0", "0" });
        else G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });
        T_ASSERT(!qc_targeting(&w));
        qc_release(&w, "-", "320", "60");
        T_EQ(G_GetIssuedOrderId(w.caster), 0);
        qc_end(&w);
    }
}

/* A target the click refuses is refused the same way: Storm Bolt's hotkey over the caster's own footman issues no
 * order, plays the click's error sound and keeps the target mode open (its line: t_spell_refusal.c, #1211); over an
 * enemy without the mana it plays the error sound and leaves the normal card open. */
TEST(wc3_quick_cast, invalid_target_fails_as_the_click_and_keeps_targeting) {
    qcWorld_t w = qc_begin("-", true);
    edict_t *own = qc_unit(0, 200), *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, -200);
    char number[16];
    snprintf(number, sizeof(number), "%d", own->s.number);
    qc_press(&w, number, "200", "0", QC_BOLT);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_EQ(qc_error_sounds, 1);
    T_ASSERT(qc_targeting(&w));
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });

    w.caster->mana.value = 0;
    snprintf(number, sizeof(number), "%d", foe->s.number);
    qc_press(&w, number, "-200", "0", QC_BOLT);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_EQ(qc_error_sounds, 2);
    T_ASSERT(!qc_targeting(&w));
    qc_end(&w);
}

/* With the option off the client still reports the cursor, and the game runs the hotkey's command alone: the target
 * mode opens and waits for the click, as with the plain command. A release with no Quick Cast pending, and a press
 * whose command is not a spell's target mode (Move, with the option on), do nothing more than that command. */
TEST(wc3_quick_cast, without_quick_cast_targeting_is_unchanged) {
    qcWorld_t w = qc_begin("-", false);
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 200);
    char number[16];
    snprintf(number, sizeof(number), "%d", foe->s.number);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "AHtb" });
    T_ASSERT(qc_targeting(&w));
    qc_release(&w, "-", "320", "60");
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_ASSERT(qc_targeting(&w));
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });
    qc_press(&w, number, "200", "0", QC_BOLT);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_ASSERT(qc_targeting(&w));
    qc_end(&w);

    w = qc_begin("-", true);
    G_ClientCommand(w.player, 6, (cstring_t[]){ "quickcast", "-", "300", "40", "button", "CmdMove" });
    T_ASSERT(qc_targeting(&w));
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    qc_end(&w);
}
#endif
