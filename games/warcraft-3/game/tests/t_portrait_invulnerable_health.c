#ifdef BZ_TESTS
/* The hit points under the portrait of an invulnerable unit. 1.29.2 shows them: a probe map's Footman with Avul added
 * and one made invulnerable by SetUnitInvulnerable both read "420 / 420" over the red "Invulnerable" armor line, as
 * does Element TD 3.0's Builder (Acolyte with Avul, "220 / 220"). A gold mine shows none. We hid them for every
 * invulnerable unit. See
 * docs/games/warcraft-3/portrait-hit-points.md. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static char pih_health[32];
static uint32_t pih_count;
static void pih_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_STRING) return;
    if (frame->stat != UI_STAT_SELECTION_HEALTH_TEXT) return;
    ++pih_count;
    snprintf(pih_health, sizeof(pih_health), "%s", frame->text ? frame->text : "");
}
static void pih_unicast(edict_t *ent) { (void)ent; }
static int pih_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

/* Selects the unit alone and writes the portrait layer, keeping its health string. */
static void pih_show(edict_t *unit) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    G_SelectEntity(game.clients, unit);
    pih_count = 0;
    pih_health[0] = '\0';
    gi.Write = pih_write;
    gi.unicast = pih_unicast;
    game_test_media.FontIndex = pih_font;
    UI_WriteSelectedPortraitLayer(g_edicts);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.FontIndex = old_font;
    G_DeselectEntity(game.clients, unit);
}

TEST(wc3_portrait_invulnerable_health, invulnerable_units_keep_their_hit_points_gold_mines_show_none) {
    edict_t *foot, *mine;

    reset_entities();
    setup_test_world();
    g_edicts[0].client = game.clients;
    game.clients[0].ps.number = 0;
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 0);
    T_NOT_NULL(foot); T_NOT_NULL(mine);
    foot->s.player = 0;
    foot->health.value = foot->health.max_value = 420;
    pih_show(foot);
    T_EQ(pih_count, 1u);
    T_STREQ(pih_health, "420 / 420");

    /* SetUnitInvulnerable and the Avul ability both set the flag the armor line reads. */
    G_SetUnitFlag(foot, UNIT_FLAG_INVULNERABLE, true);
    T_ASSERT(S_UnitInvulnerable(foot));
    pih_show(foot);
    T_EQ(pih_count, 1u);
    T_STREQ(pih_health, "420 / 420");

    /* A unit that holds gold (Agld) shows them as well (info-panel-gold.j); they were hidden. The Gold Mine shows none
     * as an invulnerable building. */
    foot->resources = 5000;
    foot->class_id = mine->class_id;
    pih_show(foot);
    T_EQ(pih_count, 1u);
    T_STREQ(pih_health, "420 / 420");
    T_ASSERT(S_UnitTypeIsGoldMine(mine->class_id));
    mine->s.flags |= EF_BUILDING;
    G_SetUnitFlag(mine, UNIT_FLAG_INVULNERABLE, true);
    pih_show(mine);
    T_EQ(pih_count, 0u);
    reset_entities();
    setup_test_world();
}
#endif
