#ifdef BZ_TESTS
/* The hit points under the portrait of a building, and of a text too wide for the portrait, as 1.29.2 draws them
 * (issue #732, tools/parity/probes/portrait-hp.j). An invulnerable building shows none (a Farm with Avul or
 * SetUnitInvulnerable, the Circle of Power, a shop, the Fountain of Health), a Farm without shows "500 / 500", and an
 * invulnerable Footman keeps its own. A text wider than the portrait's bar ("150000 / 150000") is not drawn at all,
 * which the portrait's labels ask of the client with UILABEL_HIDE_OVERFLOW. We showed a building's either way and cut
 * a wide text at both ends. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static char pbh_health[32];
static uint32_t pbh_count, pbh_flags;
static void pbh_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_STRING) return;
    if (frame->stat != UI_STAT_SELECTION_HEALTH_TEXT) return;
    ++pbh_count;
    snprintf(pbh_health, sizeof(pbh_health), "%s", frame->text ? frame->text : "");
    pbh_flags = frame->buffer.data && frame->buffer.size >= sizeof(uiLabel_t) ?
        ((uiLabel_t const *)frame->buffer.data)->flags : 0;
}
static void pbh_unicast(edict_t *ent) { (void)ent; }
static int pbh_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

/* Selects the unit alone and writes the portrait layer, keeping its health string and label flags. */
static void pbh_show(edict_t *unit) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    G_SelectEntity(game.clients, unit);
    pbh_count = pbh_flags = 0;
    pbh_health[0] = '\0';
    gi.Write = pbh_write;
    gi.unicast = pbh_unicast;
    game_test_media.FontIndex = pbh_font;
    UI_WriteSelectedPortraitLayer(g_edicts);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.FontIndex = old_font;
    G_DeselectEntity(game.clients, unit);
}

TEST(wc3_portrait_building_health, invulnerable_buildings_show_none_and_wide_text_is_dropped) {
    edict_t *farm, *foot;

    reset_entities();
    setup_test_world();
    g_edicts[0].client = game.clients;
    game.clients[0].ps.number = 0;
    farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 0, 0);
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 512, 0);
    T_NOT_NULL(farm); T_NOT_NULL(foot);
    farm->s.player = foot->s.player = 0;
    farm->s.flags |= EF_BUILDING;
    farm->health.value = farm->health.max_value = 500;
    foot->health.value = foot->health.max_value = 150000;
    T_ASSERT(G_UnitIsStructure(farm));

    pbh_show(farm);
    T_EQ(pbh_count, 1u);
    T_STREQ(pbh_health, "500 / 500");
    T_ASSERT(pbh_flags & UILABEL_HIDE_OVERFLOW);

    G_SetUnitFlag(farm, UNIT_FLAG_INVULNERABLE, true);
    T_ASSERT(S_UnitInvulnerable(farm));
    pbh_show(farm);
    T_EQ(pbh_count, 0u);
    G_SetUnitFlag(farm, UNIT_FLAG_INVULNERABLE, false);
    pbh_show(farm);
    T_EQ(pbh_count, 1u);

    /* An invulnerable unit keeps its own; the client drops "150000 / 150000" as too wide for the bar. */
    G_SetUnitFlag(foot, UNIT_FLAG_INVULNERABLE, true);
    pbh_show(foot);
    T_EQ(pbh_count, 1u);
    T_STREQ(pbh_health, "150000 / 150000");
    T_ASSERT(pbh_flags & UILABEL_HIDE_OVERFLOW);
    reset_entities();
    setup_test_world();
}
#endif
