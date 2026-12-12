#ifdef BZ_TESTS
/* The idle-worker button's tooltip is GlobalStrings.fdf's IDLE_PEON over IDLE_PEON_DESC in 1.29.2 ("Idle Workers
 * (F8)" / "One or more workers aren't earning their keep."), and maps rename it (Castle Fight: "Your Builder"). The
 * HUD wrote a fixed English "Select Idle Worker". */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

static char idle_tooltip[256];

static void idle_tooltip_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;

    if (type == PF_UIFRAME && frame && frame->onclick && !strncmp(frame->onclick, "idleworker ", 11))
        snprintf(idle_tooltip, sizeof(idle_tooltip), "%s", frame->tooltip ? frame->tooltip : "");
}

static int idle_tooltip_image(cstring_t name) { return name && *name; }
static int idle_tooltip_font(cstring_t name, uint32_t size) { (void)size; return name && *name; }
static void idle_tooltip_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_idle_worker_tooltip, idle_worker_button_reads_idle_peon_strings) {
    static char fdf[] = "StringList {\n IDLE_PEON \"Spare Hands (F8)\",\n IDLE_PEON_DESC \"Nobody is working.\",\n}\n";
    gameClient_t *client = &game.clients[0];
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    UnitProfile_t profile;
    edict_t *clent, *worker;

    reset_entities();
    setup_test_world();
    T_ASSERT(UI_ParseFDF_Buffer("IdleWorkerTooltip.fdf", fdf));
    client->ps.number = 0;
    client->connected = true;
    clent = &g_edicts[0];
    clent->client = client;
    worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 96.0f, 96.0f);
    worker->svflags |= SVF_MONSTER;
    worker->s.player = 0;
    T_NOT_NULL(worker->data.UnitProfile);
    profile = *worker->data.UnitProfile;
    profile.art = "TestUI\\Textures\\solid_white.blp";
    worker->data.UnitProfile = &profile;
    worker->stand = unit_stand;
    unit_stand(worker);
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(client, worker));

    idle_tooltip[0] = '\0';
    gi.Write = idle_tooltip_write;
    gi.unicast = idle_tooltip_unicast;
    game_test_media.ImageIndex = idle_tooltip_image;
    game_test_media.FontIndex = idle_tooltip_font;
    UI_WriteUnitShortcutLayer(clent);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.ImageIndex = old_image;
    game_test_media.FontIndex = old_font;

    T_STREQ(idle_tooltip, "Spare Hands (F8)\nNobody is working.");
    G_ClearUnitShortcutVitals(client);
}
#endif
