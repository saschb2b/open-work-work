/*
 * hud_shortcuts.c -- Persistent Warcraft III Hero and idle-worker controls.
 */
#include "hud_local.h"
#include "hud_window_state.h"
#include "hud_unit_art.h"
#include "../g_tournament.h"

/* One shortcut button, a Hero's or the idle-worker one (UI_WriteUnitShortcutLayer): `unit` dims a dead Hero and
 * pulses a damaged one, `art` is the icon it shows. */
typedef struct {
    uint32_t parent;
    float x, y, size;
    edict_t const *unit;
    cstring_t art;
    cstring_t command;
    cstring_t tooltip;
    bool damage_alert;
    bool hero_shortcut;
    bool gamepad_hud_shortcut;
    bool queueable;
} shortcutButton_t;

static uint32_t UI_WriteShortcutRoot(void) {
    uiFrame_t frame;
    uint32_t number = ui_next_frame_number;

    memset(&frame, 0, sizeof(frame));
    frame.flags.type = FT_SIMPLEFRAME;
    frame.flagsvalue |= UIFLAG_EXTEND_WIDESCREEN_X;
    UI_SetFrameRect(&frame, 0.0f, 0.0f, UI_BASE_WIDTH, UI_BASE_HEIGHT);
    UI_WriteProxyFrame(&frame, NULL, 0);
    return number;
}

static void UI_SetShortcutRect(uiFrame_t *frame, uint32_t parent,
                               float x, float y, float w, float h) {
    frame->parent = parent;
    UI_SetFrameRect(frame, x, y, w, h);
    frame->points.x[FPP_MIN].relativeTo = UI_PARENT;
    frame->points.y[FPP_MIN].relativeTo = UI_PARENT;
}

/* Retail frames a button's count in the skin's CommandButtonNumberOverlay, a 32-texel box flush
 * in the button's bottom-right corner (its gold edge 3 texels in), with the digit centred inside. The count used to
 * be bare text right-aligned on the icon. The box is an overlay texture and the digit an overlay caption, so the
 * client paints icon, box, digit: as a plain texture the box went in the background pass under the icon and only the
 * digit showed (#652, docs/games/warcraft-3/unit-shortcuts.md#count-box). */
static void UI_WriteShortcutNumber(shortcutButton_t const *button, uint32_t number) {
    float const size = button->hero_shortcut ? 0.0160f : 0.0135f;
    float const x = button->x + button->size - size;
    float const y = button->y + button->size - size;
    uiFrame_t box = { .flags.type = FT_TEXTURE, .flags.alphaMode = BLEND_MODE_BLEND, .color = COLOR32_WHITE };
    uiFrame_t frame = { .flags.type = FT_TEXT, .color = COLOR32_WHITE };
    uiLabel_t label = { .textalignx = FONT_JUSTIFYCENTER, .textaligny = FONT_JUSTIFYMIDDLE };
    char text[16];

    if (!number) return;
    box.flagsvalue |= UIFLAG_TEXTURE_OVERLAY, frame.flagsvalue |= UIFLAG_TEXT_OVERLAY; /* flagsvalue shares flags' bits */
    /* A proxy frame registers a file path: resolve the skin key for this recipient first. */
    box.tex.index = GI_ImageIndex(&gi, UI_ThemeImagePath("CommandButtonNumberOverlay"));
    box.tex.coord[1] = box.tex.coord[3] = 0xff;
    UI_SetShortcutRect(&box, button->parent, x, y, size, size);
    UI_WriteProxyFrame(&box, NULL, 0);
    snprintf(text, sizeof(text), "%u", (unsigned)number);
    frame.text = text;
    label.font = GI_FontIndex(&gi, "Fonts\\FRIZQT__.TTF", button->hero_shortcut ? 8 : HUD_FONT_SIZE);
    UI_SetShortcutRect(&frame, button->parent, x, y, size, size);
    UI_WriteProxyFrame(&frame, &label, sizeof(label));
}

static uint32_t UI_WriteUnitShortcutButton(shortcutButton_t const *button) {
    edict_t const *unit = button->unit;
    uiFrame_t frame;

    if (!unit || !button->art || !*button->art) return 0;
    memset(&frame, 0, sizeof(frame));
    frame.flags.type = FT_COMMANDBUTTON;
    /* Dead Heroes stay in the roster so their button can still locate the
     * corpse. Dim the portrait while dead and restore it on revival. */
    frame.color = G_UnitIsHero(unit) && M_IsDead(unit)
        ? MAKE(color32_t, 128, 128, 128, 255) : COLOR32_WHITE;
    /* An open window greys the icon in 1.29.2 and leaves the Hero's number and bars (#2957). */
    if (UI_HudBlocked(ui_current_client)) UI_SetDisabledIcon(&frame, button->art);
    else frame.tex.index = GI_ImageIndex(&gi, button->art), frame.onclick = button->command;
    frame.tooltip = button->tooltip;
    if (button->hero_shortcut) frame.flagsvalue |= UIFLAG_GAMEPAD_STATUS_ICON;
    if (button->gamepad_hud_shortcut) frame.flagsvalue |= UIFLAG_GAMEPAD_HUD_SHORTCUT;
    if (button->queueable) frame.flagsvalue |= UIFLAG_ORDER_QUEUEABLE;
    if (button->damage_alert && unit->unit_state->shortcut_alert_until > G_Time()) {
        frame.flagsvalue |= UIFLAG_ALERT_RED_PULSE;
        frame.value = (float)unit->unit_state->shortcut_alert_until;
    }
    UI_SetShortcutRect(&frame, button->parent, button->x, button->y, button->size, button->size);
    UI_WriteProxyFrame(&frame, NULL, 0);
    return frame.number;
}

/* The point model plays behind the portrait, so particles outside its edges stay visible without
 * washing out the icon or the badge. Retail plays it on unselected Heroes with available points too. */
static void UI_WriteHeroPointGlow(gameClient_t *client, uint32_t portrait) {
    uiFrame_t frame = { .flags.type = FT_SPRITE, .color = COLOR32_WHITE, .text = "Cast" };
    cstring_t model = Theme_PlayerString(client, "HeroBarPointModel", "UI\\Buttons\\HeroLevel\\HeroLevel.mdl");
    frame.tex.index = GI_ModelIndex(&gi, model);
    if (!frame.tex.index) return;
    UI_SetFramePoint(&frame.points.x[FPP_MIN], FPP_MIN, UI_PARENT, 0.0f, false);
    UI_SetFramePoint(&frame.points.y[FPP_MIN], FPP_MAX, UI_PARENT, 0.0f, true);
    UI_WriteProxyFrameToParent(&frame, NULL, 0, portrait);
}

/* Bars bind to the client's HUD-only vital cache, independent of world snapshots. */
static void UI_WriteHeroShortcutBar(uint32_t parent, float x, float y, edict_t const *hero, uint32_t vital) {
    uiFrame_t frame = {0};

    /* Match the hover bars: a black backing gives the colored fill a clear
     * border and keeps the empty portion legible over the world. */
    frame.flags.type = FT_TEXTURE;
    frame.tex.index = GI_ImageIndex(&gi, "Textures\\Black32.blp");
    frame.color = COLOR32_BLACK;
    UI_SetShortcutRect(&frame, parent, x - 0.0008f, y - 0.0008f, 0.0400f, 0.0055f);
    UI_WriteProxyFrame(&frame, NULL, 0);

    memset(&frame, 0, sizeof(frame));
    frame.flags.type = FT_SIMPLESTATUSBAR;
    frame.flagsvalue |= UIFLAG_ENTITY_STATUSBAR;
    if (vital == ENT_HEALTH) frame.flagsvalue |= UIFLAG_HEALTH_GRADIENT;
    frame.stat = vital;
    frame.value = (float)hero->s.number;
    frame.tex.index = GI_ImageIndex(&gi, vital == ENT_HEALTH ? "SimpleHpBarConsole" : "SimpleManaBarConsole");
    frame.color = vital == ENT_HEALTH ? MAKE(color32_t, 0, 255, 0, 255) : MAKE(color32_t, 0, 0, 255, 255);
    UI_SetShortcutRect(&frame, parent, x, y, 0.0375f, 0.0031f);
    UI_WriteProxyFrame(&frame, NULL, 0);
}

void UI_WriteUnitShortcutLayer(edict_t *clent) {
    gameClient_t *client;
    edict_t *first_idle = NULL;
    edict_t * *heroes;
    uint32_t hero_count = 0;
    uint32_t idle_count = 0;
    uint32_t shortcut_root;
    char command[64];
    char tooltip[512]; /* a map's IDLE_PEON and IDLE_PEON_DESC with their colour codes */

    if (!clent || !(client = clent->client)) return;
    if (client->ps.stats[PLAYERSTATE_OBSERVER]) {
        G_ClearUnitShortcutVitals(client);
        UI_WriteTournament(clent);
        return;
    }

    heroes = gi.MemAlloc(MAX(1u, globals.num_edicts) * sizeof(*heroes));
    UI_SetCurrentClient(client);
    UI_WriteStart(LAYER_UNIT_SHORTCUTS);
    shortcut_root = UI_WriteShortcutRoot();

    /* One entity pass per dirty rebuild: collect Hero buttons while also
     * counting workers and choosing the first eligible one. Hero emission is
     * deferred so the roster can be sorted in the order the Heroes came into
     * play, as F1-F7 are (G_CompareHeroShortcutOrder). */
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *unit = &globals.edicts[i];

        if (G_UnitShowsHeroShortcut(client, unit)) {
            uint32_t insert = hero_count++;

            heroes[insert] = unit;
            while (insert > 0 && G_CompareHeroShortcutOrder(heroes[insert], heroes[insert - 1]) < 0) {
                edict_t *swap = heroes[insert - 1];
                heroes[insert - 1] = heroes[insert];
                heroes[insert] = swap;
                insert--;
            }
        }

        if (G_UnitShowsIdleWorkerShortcut(client, unit)) {
            idle_count++;
            if (!first_idle) first_idle = unit;
        }
    }

    /* Replace the whole cached roster on an invalidation, not on each tick.
     * The game sends small vital deltas from these entries independently of
     * world-visibility snapshots; shared control never grants extra vision. */
    G_ClearUnitShortcutVitals(client);
    if (hero_count) client->shortcuts.vitals = gi.MemAlloc(hero_count * sizeof(*client->shortcuts.vitals));
    /* Keep the buttons and their existing interactions available if only the
     * optional HUD cache allocation fails. The bars stay unbound until the
     * next dirty rebuild can create a cache. */
    client->shortcuts.vital_count = client->shortcuts.vitals ? hero_count : 0;
    FOR_LOOP(hero_slot, hero_count) {
        edict_t *unit = heroes[hero_slot];
        uint32_t const number = (uint32_t)(unit - globals.edicts);
        float const y = 0.0265f + hero_slot * 0.0500f;
        float const x = 0.0040f;
        uint32_t const points = unit->unit_state->hero.skillpoints;
        bool const owned = unit->s.player == client->ps.number;
        /* The icon names the Hero as the info panel and world hover do, so a script-given proper name shows here too. */
        cstring_t name = G_HeroDisplayName(unit);
        shortcutButton_t const button = {
            .parent = shortcut_root, .x = x, .y = y, .size = 0.0375f, .unit = unit, .command = command,
            .tooltip = tooltip, .art = G_UnitArtPath(unit, unit->class_id),
            .damage_alert = owned, .hero_shortcut = true, .gamepad_hud_shortcut = true,
        };

        if (client->shortcuts.vitals)
            client->shortcuts.vitals[hero_slot] = (unitShortcutVital_t){ .entity = number, .spawn_time = unit->spawn_time };
        snprintf(command, sizeof(command), "herobutton %u", (unsigned)number);
        snprintf(tooltip, sizeof(tooltip), "Select %s", name && *name ? name : "Hero");
        uint32_t const portrait = UI_WriteUnitShortcutButton(&button);
        if (points && portrait) UI_WriteHeroPointGlow(client, portrait);
        UI_WriteShortcutNumber(&button, points);
        /* Two passive bars always exist; a zero-max-mana Hero hides its mana
         * bar at render time, so a later acquired mana pool needs no rebuild. */
        UI_WriteHeroShortcutBar(shortcut_root, x, y + 0.0390f, unit, ENT_HEALTH);
        UI_WriteHeroShortcutBar(shortcut_root, x, y + 0.0430f, unit, ENT_MANA);
    }

    if (first_idle) {
        uint32_t number = (uint32_t)(first_idle - globals.edicts);
        /* 1.29.2 shows the viewer's race skin IdlePeon (war3skins.txt: Human BTNPeasant, Night Elf BTNWisp), or a
         * map's war3mapSkin.txt one, whatever the idle unit is: Footman Wars X's Wisp builder shows a Human player the
         * Peasant. The idle unit's own icon showed before. */
        shortcutButton_t const button = {
            .parent = shortcut_root, .x = WC3_HUD_IDLE_WORKER_X, .y = WC3_HUD_IDLE_WORKER_Y,
            .size = WC3_HUD_IDLE_WORKER_SIZE, .unit = first_idle, .art = UI_ThemeImagePath("IdlePeon"),
            .command = command, .tooltip = tooltip, .gamepad_hud_shortcut = true, .queueable = true,
        };
        snprintf(command, sizeof(command), "idleworker %u", (unsigned)number);
        /* GlobalStrings.fdf's "tip\nubertip", which a map's war3mapSkin.txt may rename; this was a fixed English
         * "Select Idle Worker". */
        snprintf(tooltip, sizeof(tooltip), "%s\n%s", UI_GetString("IDLE_PEON"), UI_GetString("IDLE_PEON_DESC"));
        UI_WriteUnitShortcutButton(&button);
        UI_WriteShortcutNumber(&button, idle_count);
    }

    UI_WriteEnd(clent);
    UI_SetCurrentClient(NULL);
    gi.MemFree(heroes);
}
