#ifdef BZ_TESTS
/* The Hero and idle-worker buttons' count, unspent skill points and idle workers, sits in the skin's gold
 * CommandButtonNumberOverlay box painted over the icon, the digit over the box, as in 1.29.2: a level 4 Archmage with
 * 3 points shows "3" in the box, a level 3 Paladin with none no box (docs/games/warcraft-3/unit-shortcuts.md#count-box). */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define SCB_MAX 64 // frames; one shortcut layer with a Hero and the idle-worker button writes about 12

static struct { uiFrame_t frame; char text[16]; } scb[SCB_MAX];
static uint32_t scb_count;

static int scb_image(cstring_t name) { return name && *name; }
static int scb_font(cstring_t name, uint32_t size) { return (void)size, name && *name; }
static void scb_unicast(edict_t *ent) { (void)ent; }
static void scb_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || scb_count >= SCB_MAX) return;
    scb[scb_count].frame = *frame;
    snprintf(scb[scb_count].text, sizeof(scb[scb_count].text), "%s", frame->text ? frame->text : "");
    scb_count++;
}

/* The count box and digit written for `count`, or false when there is no such digit. */
static bool scb_count_frames(cstring_t count, uiFrame_t const **box, uiFrame_t const **digit) {
    FOR_LOOP(i, scb_count) {
        if (strcmp(scb[i].text, count) || i == 0 || scb[i - 1].frame.flags.type != FT_TEXTURE) continue;
        *box = &scb[i - 1].frame, *digit = &scb[i].frame;
        return true;
    }
    return false;
}

static edict_t *scb_unit(uint32_t class_id, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 64.0f);
    unit->svflags |= SVF_MONSTER, unit->s.player = 0;
    return unit;
}

TEST(wc3_shortcut_count_box, counts_sit_in_an_overlay_box_with_an_overlay_digit) {
    gameClient_t *client = &game.clients[0];
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    edict_t *mage, *paladin, *worker; /* two fixture Paladins standing for retail's Archmage and Paladin */
    UnitProfile_t const profile = { .art = "TestUI\\Textures\\solid_white.blp" }; /* the box belongs to a drawn button */
    uiFrame_t const *box, *digit;
    cstring_t const counts[] = { "3", "1" }; /* the Archmage's points, the one idle worker */

    reset_entities();
    setup_test_world();
    client->ps.number = 0, client->connected = true;
    g_edicts[0].client = client;
    mage = scb_unit(MAKEFOURCC('H','p','a','l'), 64.0f);
    paladin = scb_unit(MAKEFOURCC('H','p','a','l'), 128.0f);
    worker = scb_unit(MAKEFOURCC('h','p','e','a'), 192.0f);
    mage->data.UnitProfile = paladin->data.UnitProfile = &profile;
    mage->unit_state->hero.level = 4, mage->unit_state->hero.skillpoints = 3;
    paladin->unit_state->hero.level = 3, paladin->unit_state->hero.skillpoints = 0;
    worker->stand = unit_stand;
    unit_stand(worker);
    T_ASSERT(G_UnitShowsHeroShortcut(client, mage) && G_UnitShowsHeroShortcut(client, paladin));
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(client, worker));

    scb_count = 0;
    gi.Write = scb_write, gi.unicast = scb_unicast;
    game_test_media.ImageIndex = scb_image, game_test_media.FontIndex = scb_font;
    UI_WriteUnitShortcutLayer(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;
    game_test_media.ImageIndex = old_image, game_test_media.FontIndex = old_font;

    FOR_LOOP(i, sizeof(counts) / sizeof(*counts)) {
        T_ASSERT(scb_count_frames(counts[i], &box, &digit));
        if (!scb_count_frames(counts[i], &box, &digit)) continue;
        T_ASSERT(box->tex.index);
        T_ASSERT(box->flagsvalue & UIFLAG_TEXTURE_OVERLAY); /* painted after the button, not under its icon */
        T_EQ(digit->flags.type, FT_TEXT);
        T_ASSERT(digit->flagsvalue & UIFLAG_TEXT_OVERLAY); /* and the digit after the box */
    }
    /* The Paladin's level is no count: no box, no digit (retail shows unspent points, not the level). */
    T_ASSERT(!scb_count_frames("4", &box, &digit) && !scb_count_frames("0", &box, &digit));
    G_ClearUnitShortcutVitals(client);
}
#endif
