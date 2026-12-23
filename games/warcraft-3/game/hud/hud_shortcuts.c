/*
 * hud_shortcuts.c -- Persistent Warcraft III Hero and idle-worker controls.
 */
#include "hud_local.h"
#include "hud_window_state.h"
#include "hud_unit_art.h"
#include "../g_tournament.h"
#include "../player/shortcuts.h"
#include "common/ui_command_grid.h"

/* One shortcut button, a Hero's or the idle-worker one (UI_WriteUnitShortcutLayer): `unit` is a damaged Hero to
 * pulse, `art` the icon it shows, `dead` a button that takes no click. */
typedef struct {
    uint32_t parent;
    float x, y;
    edict_t const *unit;
    cstring_t art;
    cstring_t command;
    cstring_t tooltip;
    bool damage_alert;
    bool dead;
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

static uint32_t UI_WriteUnitShortcutButton(shortcutButton_t const *button) {
    edict_t const *unit = button->unit;
    uiFrame_t frame;

    if (!unit || !button->art || !*button->art) return 0;
    memset(&frame, 0, sizeof(frame));
    frame.flags.type = FT_COMMANDBUTTON;
    frame.color = COLOR32_WHITE;
    /* An open window greys the icon in 1.29.2 and leaves the Hero's number and bars (#2957). A dead Hero's place keeps
     * the grey icon alone, which takes no click (#3046); it was the coloured one at half brightness. */
    if (button->dead || UI_HudBlocked(ui_current_client)) UI_SetDisabledIcon(&frame, button->art);
    else frame.tex.index = GI_ImageIndex(&gi, button->art), frame.onclick = button->command;
    frame.tooltip = button->tooltip;
    if (button->hero_shortcut) frame.flagsvalue |= UIFLAG_GAMEPAD_STATUS_ICON;
    if (button->gamepad_hud_shortcut) frame.flagsvalue |= UIFLAG_GAMEPAD_HUD_SHORTCUT;
    if (button->queueable) frame.flagsvalue |= UIFLAG_ORDER_QUEUEABLE;
    if (button->damage_alert && unit->unit_state->shortcut_alert_until > G_Time()) {
        frame.flagsvalue |= UIFLAG_ALERT_RED_PULSE;
        frame.value = (float)unit->unit_state->shortcut_alert_until;
    }
    UI_SetShortcutRect(&frame, button->parent, button->x, button->y, UI_COMMAND_SIZE, UI_COMMAND_SIZE);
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
     * border and keeps the empty portion legible over the world. In 1.29.2 it is 0.001 on every side. */
    frame.flags.type = FT_TEXTURE;
    frame.tex.index = GI_ImageIndex(&gi, "Textures\\Black32.blp");
    frame.color = COLOR32_BLACK;
    UI_SetShortcutRect(&frame, parent, x - 0.0010f, y - 0.0010f, 0.0400f, 0.0050f);
    UI_WriteProxyFrame(&frame, NULL, 0);

    memset(&frame, 0, sizeof(frame));
    frame.flags.type = FT_SIMPLESTATUSBAR;
    frame.flagsvalue |= UIFLAG_ENTITY_STATUSBAR;
    if (vital == ENT_HEALTH) frame.flagsvalue |= UIFLAG_HEALTH_GRADIENT;
    frame.stat = vital;
    frame.value = (float)hero->s.number;
    frame.tex.index = GI_ImageIndex(&gi, vital == ENT_HEALTH ? "SimpleHpBarConsole" : "SimpleManaBarConsole");
    frame.color = vital == ENT_HEALTH ? MAKE(color32_t, 0, 255, 0, 255) : MAKE(color32_t, 0, 0, 255, 255);
    UI_SetShortcutRect(&frame, parent, x, y, 0.0380f, 0.0030f);
    UI_WriteProxyFrame(&frame, NULL, 0);
}

static void WriteUnitShortcutLayer(edict_t *clent) {
    gameClient_t *client = clent->client;
    edict_t *first_idle = NULL;
    edict_t *heroes[WC3_HERO_BUTTONS];
    uint32_t living = 0;
    uint32_t idle_count = 0;
    uint32_t shortcut_root;
    char command[64];
    char tooltip[512]; /* a map's IDLE_PEON and IDLE_PEON_DESC with their colour codes */

    if (client->ps.stats[PLAYERSTATE_OBSERVER]) {
        G_ClearUnitShortcutVitals(client);
        UI_WriteTournament(clent);
        return;
    }

    UI_SetCurrentClient(client);
    UI_WriteStart(LAYER_UNIT_SHORTCUTS);
    shortcut_root = UI_WriteShortcutRoot();

    /* Entity passes only in a dirty rebuild: the Hero buttons' places, and the idle workers with the first one. */
    G_HeroShortcutRoster(client, heroes);
    FILTER_EDICTS(unit, G_UnitShowsIdleWorkerShortcut(client, unit)) {
        idle_count++;
        if (!first_idle) first_idle = unit;
    }

    /* Replace the whole cached roster on an invalidation, not on each tick.
     * The game sends small vital deltas from these entries independently of
     * world-visibility snapshots; shared control never grants extra vision. */
    G_ClearUnitShortcutVitals(client);
    FOR_LOOP(place, WC3_HERO_BUTTONS) if (heroes[place] && !M_IsDead(heroes[place])) living++;
    /* Keep the buttons and their existing interactions available if only the
     * optional HUD cache allocation fails. The bars stay unbound until the
     * next dirty rebuild can create a cache. */
    if (living) client->shortcuts.vitals = gi.MemAlloc(living * sizeof(*client->shortcuts.vitals));
    FOR_LOOP(place, WC3_HERO_BUTTONS) {
        edict_t *unit = heroes[place];
        if (!unit) continue;
        uint32_t const number = (uint32_t)(unit - globals.edicts);
        float const y = 0.02625f + place * 0.0500f;
        uint32_t const points = unit->unit_state->hero.skillpoints;
        bool const owned = unit->s.player == client->ps.number, dead = M_IsDead(unit);
        /* The icon names the Hero as the info panel and world hover do, so a script-given proper name shows here too. */
        cstring_t name = G_HeroDisplayName(unit);
        shortcutButton_t const button = {
            .parent = shortcut_root, .x = WC3_HUD_SHORTCUT_X, .y = y, .unit = unit, .command = command,
            .tooltip = tooltip, .art = G_UnitArtPath(unit, unit->class_id), .dead = dead,
            .damage_alert = owned && !dead, .hero_shortcut = true, .gamepad_hud_shortcut = true,
        };

        snprintf(command, sizeof(command), "herobutton %u", (unsigned)number);
        snprintf(tooltip, sizeof(tooltip), "Select %s", name && *name ? name : "Hero");
        uint32_t const portrait = UI_WriteUnitShortcutButton(&button);
        if (dead) continue; /* 1.29.2 shows neither his number nor his bars (input-hero-buttons.j s7) */
        if (client->shortcuts.vitals)
            client->shortcuts.vitals[client->shortcuts.vital_count++] =
                (unitShortcutVital_t){ .entity = number, .spawn_time = unit->spawn_time };
        if (points && portrait) {
            UI_WriteHeroPointGlow(client, portrait);
            UI_WriteCountBox(portrait, points);
        }
        /* Two passive bars always exist; a zero-max-mana Hero hides its mana
         * bar at render time, so a later acquired mana pool needs no rebuild. */
        UI_WriteHeroShortcutBar(shortcut_root, 0.0035f, y + 0.03925f, unit, ENT_HEALTH);
        UI_WriteHeroShortcutBar(shortcut_root, 0.0035f, y + 0.04375f, unit, ENT_MANA);
    }

    if (first_idle) {
        uint32_t number = (uint32_t)(first_idle - globals.edicts);
        /* 1.29.2 shows the viewer's race skin IdlePeon (war3skins.txt: Human BTNPeasant, Night Elf BTNWisp), or a
         * map's war3mapSkin.txt one, whatever the idle unit is: Footman Wars X's Wisp builder shows a Human player the
         * Peasant. The idle unit's own icon showed before. */
        shortcutButton_t const button = {
            .parent = shortcut_root, .x = WC3_HUD_SHORTCUT_X, .y = WC3_HUD_IDLE_WORKER_Y, .unit = first_idle,
            .art = UI_ThemeImagePath("IdlePeon"), .command = command, .tooltip = tooltip,
            .gamepad_hud_shortcut = true, .queueable = true,
        };
        snprintf(command, sizeof(command), "idleworker %u", (unsigned)number);
        /* GlobalStrings.fdf's "tip\nubertip", which a map's war3mapSkin.txt may rename; this was a fixed English
         * "Select Idle Worker". */
        snprintf(tooltip, sizeof(tooltip), "%s\n%s", UI_GetString("IDLE_PEON"), UI_GetString("IDLE_PEON_DESC"));
        UI_WriteCountBox(UI_WriteUnitShortcutButton(&button), idle_count);
    }

    UI_WriteEnd(clent);
    UI_SetCurrentClient(NULL);
}

/* For each machine of the player's by itself: the tooltip stands where that one's HUD, Classic or Modern, has it. */
void UI_WriteUnitShortcutLayer(edict_t *clent) {
    if (!clent || !clent->client) return;
    FOR_CLIENT_VIEWS(clent->client) WriteUnitShortcutLayer(clent);
}
