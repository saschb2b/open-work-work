#include "g_local.h"
#include "g_minimap_markers.h"
#include "skills/s_skills.h"
#include "games/warcraft-3/common/minimap.h"
#include "games/warcraft-3/common/player_colors.h"

#define WC3_DEFAULT_MINIMAP_INDICATOR "UI\\Minimap\\Minimap-Ping.mdl"
/* Measured in 1.29.2 at 30 frames a second (alerts-and-minimap-pings.md#measured-in-1292): each ping stayed visible
 * about 0.2 s past its duration (PingMinimap at 1 and 3 seconds showed 1.2 and 3.17), so these are the visible times
 * less that. All three were one second, an unmeasured default (issue #574). */
#define WC3_BUILD_PING_DURATION 1.35f  // seconds; a finished Farm's ping showed 1.53
#define WC3_ATTACK_PING_DURATION 2.8f  // seconds; an attacked Footman's showed 2.95, twice
#define WC3_SIGNAL_PING_DURATION 5.0f  // seconds; an Alt-click's showed 5.13

/* The ping indicator model, war3skins.txt [Default] MinimapIndicator, published once at map load (G_LoadMap).
 * Fix (#2207, docs/architecture/fog-leaks.md): each ping wrote CS_MINIMAP with its recipient's race skin, and a
 * configstring goes to every client, so every player saw the moment anyone got a ping. 1.29.2's skins set it only in
 * [Default]; the configstring is one for all clients, so a race section's own value could not apply per player. */
void G_PublishMinimapIndicator(void) {
    cstring_t model = Theme_PlayerString(NULL, "MinimapIndicator", WC3_DEFAULT_MINIMAP_INDICATOR);
    gi.configstring(CS_MINIMAP, model && model[0] ? model : WC3_DEFAULT_MINIMAP_INDICATOR);
}

/* Serialize transient minimap presentation for one connected client. */
void G_SendMinimapPing(gameClient_t *client, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    edict_t *clent;

    if (!client || !position || duration <= 0.0f || !client->connected || !gi.MinimapPing) return;
    clent = G_GetPlayerEntityByNumber(client->ps.number);
    if (!clent || !clent->client) return;
    gi.MinimapPing(clent, position, duration, color.a ? color : COLOR32_WHITE, flags);
}

/* A [PingColor] key of UI\MiscData.txt (alpha, red, green, blue, as every Misc color); retail's own value where the
 * data has none. 1.29.2 drew a finished building's and PingMinimap's ping in PingColor (green) and an attack alert in
 * PingAttackColor (red) with the player recoloured blue, so neither follows the player's colour. */
color32_t G_MinimapPingColor(cstring_t key) {
    cstring_t value = Stb_IniCacheFind(&game.config.misc, "PingColor", key);
    int v[4];
    if (value && sscanf(value, "%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3]) == 4) {
        FOR_LOOP(i, 4) v[i] = MAX(0, MIN(255, v[i]));
        return MAKE(color32_t, (uint8_t)v[1], (uint8_t)v[2], (uint8_t)v[3], (uint8_t)v[0]);
    }
    return strcmp(key, "PingAttackColor") ? MAKE(color32_t, 0, 255, 0, 255) : MAKE(color32_t, 255, 0, 0, 255);
}

/* Derive owner alerts from the completed entity so no alert state enters save/load. */
void G_SendOwnerMinimapAlert(edict_t *ent) {
    gameClient_t *client;

    if (!ent || ent->s.player >= MAX_PLAYERS) return;
    client = G_GetPlayerClientByNumber(ent->s.player);
    if (!client || client->ps.number != ent->s.player) return;
    /* Measured for a finished building; training and research share the alert, unmeasured. */
    G_SendMinimapPing(client, &ent->s.origin2, WC3_BUILD_PING_DURATION, G_MinimapPingColor("PingColor"), MINIMAP_PING_REMEMBER);
}


/* How long an attack alert waits before the next of its kind, measured in 1.29.2 with a unit hit every 0.3 s or so
 * (alerts-and-minimap-pings.md#how-often-an-attack-alerts, #750): a map's AttackNotifyDelay of 2, 5 and 10 waited
 * 3.1, 6.3 and 12.7 s, and 20, 30 (the stock Units\MiscData.txt value) and 50 all 18.2 to 18.7 s. Every alert
 * waited the whole AttackNotifyDelay here, 30 s in a stock game. */
#define WC3_ATTACK_NOTIFY_DELAY_SCALE 1.25f // share of AttackNotifyDelay an alert waits; 10 s waited 12.7
#define WC3_ATTACK_NOTIFY_WAIT_MAX 18.0f    // seconds; the longest wait, whatever the delay; 30 and 50 waited 18.4

/* Automatic attack-alert policy is WC3 game logic, not a generic minimap feature. Each recipient waits for each kind
 * of alert apart (G_AttackAlertKind): a Farm attacked 5 s after a Footman alerted at once, and each repeated on its
 * own rhythm (measured, #750); every kind shared one wait. */
static uint32_t wc3_attack_alert_until[MAX_PLAYERS][4];

/* An alert's kind, its index into wc3_attack_alert_until: town or not, own or an ally's, each with its own sound and
 * advisor text. BZ_COMPAT_GUESS: only own unit and town alerts were measured apart; an ally's are assumed apart too. */
static uint32_t G_AttackAlertKind(bool allied, bool town) { return (allied ? 2 : 0) + town; }

void G_ResetAttackAlerts(void) {
    memset(wc3_attack_alert_until, 0, sizeof(wc3_attack_alert_until));
}

static bool G_AttackAlertRecipientInRange(gameClient_t const *recipient, vec2_t const *position) {
    float range = game.constants.attackNotifyRange;
    if (!recipient || !position || range <= 0.0f) return false;
    /* BZ_COMPAT_GUESS: retail exposes AttackNotifyRange but its exact camera metric is not
     * documented. Camera-target world distance is the least invasive interpretation and
     * is isolated here for straightforward replacement after retail capture. */
    return Vector2_distance(&recipient->camera.state.position, position) < range;
}

static bool G_AttackAlertCanNotify(gameClient_t const *recipient, vec2_t const *position, uint32_t kind) {
    uint32_t player, until;
    if (!recipient || !recipient->connected || !position) return false;
    player = recipient->ps.number;
    if (player >= MAX_PLAYERS || G_AttackAlertRecipientInRange(recipient, position)) return false;
    until = wc3_attack_alert_until[player][kind];
    return !until || G_Time() >= until;
}

static void G_AttackAlertCommitCooldown(gameClient_t const *recipient, uint32_t kind) {
    float wait;
    if (!recipient || recipient->ps.number >= MAX_PLAYERS) return;
    wait = MIN(MAX(0.0f, game.constants.attackNotifyDelay) * WC3_ATTACK_NOTIFY_DELAY_SCALE, WC3_ATTACK_NOTIFY_WAIT_MAX);
    wc3_attack_alert_until[recipient->ps.number][kind] = G_Time() + (uint32_t)(wait * 1000.0f);
}

/* Retail CommandStrings comments out its [AdvisorStrings] header, leaving the
 * advisor keys under [Errors]. Prefer an explicit advisor section for overrides,
 * then read the stock legacy placement from Errors. */
static cstring_t G_AttackAlertAdvisorString(bool allied, bool town) {
    cstring_t key = allied
        ? (town ? "Allytownattack" : "Allyunderattack")
        : (town ? "Townattack" : "Unitattack");
    cstring_t value = FindConfigValue("AdvisorStrings", key);
    if (!value || !value[0]) value = FindConfigValue("Errors", key);
    return value && value[0] ? G_LevelString(value) : NULL;
}

/* Replace the one retail %s player-name token without treating map data as a C
 * printf format string. Unknown percent sequences remain literal. */
static cstring_t G_AttackAlertFormatAdvisor(cstring_t source, cstring_t player_name) {
    static char formatted[4][MAX_GAMECACHE_STRING];
    static uint32_t cursor;
    char *out = formatted[cursor++ & 3];
    char *write = out;
    size_t remaining = sizeof(formatted[0]);

    if (!source || !source[0]) return NULL;
    while (*source && remaining > 1) {
        if (source[0] == '%' && source[1] == 's') {
            cstring_t name = player_name ? player_name : "";
            size_t count = MIN(strlen(name), remaining - 1);
            memcpy(write, name, count);
            write += count;
            remaining -= count;
            source += 2;
            continue;
        }
        *write++ = *source++;
        remaining--;
    }
    *write = '\0';
    return out;
}

static void G_AttackAlertShowAdvisor(gameClient_t *recipient, gameClient_t const *owner,
                                     bool allied, bool town) {
    edict_t *clent;
    cstring_t text;

    if (!recipient) return;
    text = G_AttackAlertAdvisorString(allied, town);
    if (!text || !text[0]) return;
    if (allied) text = G_AttackAlertFormatAdvisor(text, owner && owner->ps.name ? owner->ps.name : "");
    clent = G_GetPlayerEntityByNumber(recipient->ps.number);
    if (!clent || !clent->client) return;

    /* BZ_COMPAT_GUESS: the AdvisorStrings wording and alert semantics are retail
     * data, but the exact advisor-message lifetime/fade is not recovered in-tree.
     * Reuse the gameplay message overlay's automatic text-duration policy until a
     * direct retail capture supplies dedicated timing. Transient text deliberately
     * stays out of the Message Log. */
    UI_ShowTransientText(clent, NULL, text, UI_MessageDuration(text));
}

static void G_AttackAlertPlaySound(gameClient_t *recipient, bool allied, bool town) {
    edict_t *clent;
    cstring_t skin_key, alias;
    if (!recipient) return;
    skin_key = allied
        ? (town ? "AllyTownUnderAttackSound" : "AllyUnderAttackSound")
        : (town ? "TownAttackSound" : "UnderAttackSound");
    alias = Theme_PlayerString(recipient, skin_key, NULL);
    clent = G_GetPlayerEntityByNumber(recipient->ps.number);
    if (clent && alias && alias[0]) G_PlayUISoundForPlayer(clent, alias);
}

static void G_AttackAlertNotify(gameClient_t *recipient, edict_t *victim, bool allied, bool town) {
    color32_t const color = G_MinimapPingColor("PingAttackColor");
    uint32_t const kind = G_AttackAlertKind(allied, town);
    if (!recipient || !victim || !G_AttackAlertCanNotify(recipient, &victim->s.origin2, kind)) return;
    G_AttackAlertPlaySound(recipient, allied, town);
    G_AttackAlertShowAdvisor(recipient, G_GetPlayerClientByNumber(victim->s.player), allied, town);
    /* An alert opens with the converging wedges (MINIMAP_PING_ALERT, measured, #749); it opened as a plain ping. */
    uint32_t const flags = MINIMAP_PING_REMEMBER | MINIMAP_PING_ALERT;
    G_SendMinimapPing(recipient, &victim->s.origin2, WC3_ATTACK_PING_DURATION, color, flags);
    G_AttackAlertCommitCooldown(recipient, kind);
}

/* BZ_COMPAT_GUESS: use the resolved normal-weapon hit as the alarm producer. Retail
 * clearly distinguishes attack alarms from arbitrary spell/script damage, but whether a
 * miss/evade should alarm at swing/launch time still needs direct capture. Keeping this
 * entry point out of T_Damage prevents DoT and scripted health damage from alerting. */
void G_WC3_AttackAlert(edict_t *victim, edict_t *attacker) {
    gameClient_t *owner;
    bool town;

    if (!victim || !attacker || G_UnitHasFlag(victim, UNIT_FLAG_IGNORE_ALARM) || victim->s.player >= MAX_PLAYERS ||
        attacker->s.player >= MAX_PLAYERS || victim->s.player == attacker->s.player ||
        !S_SpellIsEnemy(attacker, victim)) return;
    owner = G_GetPlayerClientByNumber(victim->s.player);
    if (!owner || owner->ps.number != victim->s.player) return;

    /* BZ_COMPAT_GUESS: the stock skin distinguishes forces/town sounds, but the exact
     * retail town classifier is not documented. Treat authored buildings as town alerts
     * for now and keep the decision in one helper-sized expression for later correction. */
    town = G_UnitIsBuilding(victim->class_id);
    G_AttackAlertNotify(owner, victim, false, town);

    FOR_LOOP(i, game.max_clients) {
        gameClient_t *recipient = game.clients + i;
        if (recipient == owner || recipient->ps.number >= MAX_PLAYERS) continue;
        /* ALLIANCE_HELP_REQUEST is directional in WC3: the attacked owner chooses
         * whether this ally receives automatic help-request notifications. */
        if (!G_GetPlayerAlliance(&owner->ps, &recipient->ps, ALLIANCE_PASSIVE) ||
            !G_GetPlayerAlliance(&owner->ps, &recipient->ps, ALLIANCE_HELP_REQUEST)) continue;
        G_AttackAlertNotify(recipient, victim, true, town);
    }
}

/* Cursor color follows the skin's team-color image, not a hardcoded RGB palette. */
uint32_t G_SignalColorImage(gameClient_t *client) {
    cstring_t prefix = Theme_PlayerString(client, "TeamColor", NULL);
    cstring_t count_text = Theme_PlayerString(client, "TeamColors", NULL);
    uint32_t count = count_text ? strtoul(count_text, NULL, 10) : 0;
    uint32_t color = client->ps.color;
    PATHSTR path;
    if (!prefix || !*prefix || !count) {
        fprintf(stderr, "WC3 signal: missing or invalid TeamColor/TeamColors skin fields\n");
        return 0;
    }
    color %= count;
    if (client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] == WC3_MINIMAP_ALLY_COLOR_WORLD) {
        if (!G_TeamColorFilter("ColorIndexPlayer", &color)) return 0;
        if (color >= count) {
            fprintf(stderr, "WC3 signal: ColorIndexPlayer %u exceeds TeamColors %u\n", color, count);
            return 0;
        }
    }
    snprintf(path, sizeof(path), "%s%02u.blp", prefix, color);
    return GI_ImageIndex(&gi, path);
}

/* Signal is an overlay, not a replacement target callback. Right click/Esc
 * pops it; a left click emits an ally ping and restores the underlying command. */
bool G_SignalCommand(edict_t *ent, uint32_t argc, cstring_t argv[]) {
    gameClient_t *client = ent ? ent->client : NULL;
    vec2_t position;
    color32_t color;
    uint32_t rgb;
    if (!client || !argc) return false;
    if (!strcmp(argv[0], "signal")) {
        client->cursor_signal = true;
        return true;
    }
    if (!client->cursor_signal) return false;
    if (!strcmp(argv[0], "cancel") || !strcmp(argv[0], "smart") || !strcmp(argv[0], "smartpoint")) {
        client->cursor_signal = false;
        return true;
    }
    if (!strcmp(argv[0], "point") && argc >= 3) {
        position = (vec2_t){atof(argv[1]), atof(argv[2])};
        if (!isfinite(position.x) || !isfinite(position.y)) return true;
    } else if (!strcmp(argv[0], "select") && argc >= 2) {
        char *end;
        unsigned long number = strtoul(argv[1], &end, 10);
        /* Only a unit the sender sees, as a click can select (#2199): a forged number pinged any unit's spot in fog. */
        if (*end || !number || number >= globals.num_edicts || !g_edicts[number].inuse ||
            !G_FowPlayerCanHoverEntity(client->ps.number, &g_edicts[number]))
            return true;
        position = g_edicts[number].s.origin2;
    } else return false;
    client->cursor_signal = false;
    /* 1.29.2 drew an Alt-click in the pinging player's own colour (blue after SetPlayerColor(Player(0), blue)); it was
     * white for one second (issue #574). */
    rgb = WC3_PlayerColorRGB(WC3_PLAYER_COLORS_DEFAULT, G_PlayerTeamColor(client->ps.number));
    color = MAKE(color32_t, (uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255);
    /* It opens with the "!" and the expanding circle, as PingMinimapEx's extra effects (#749); it opened plain. */
    uint32_t const flags = MINIMAP_PING_REMEMBER | MINIMAP_PING_EXTRA_EFFECTS;
    FOR_LOOP(i, game.max_clients) {
        gameClient_t *recipient = game.clients + i;
        if (recipient == client || G_GetPlayerAlliance(&client->ps, &recipient->ps, ALLIANCE_PASSIVE))
            G_SendMinimapPing(recipient, &position, WC3_SIGNAL_PING_DURATION, color, flags);
    }
    return true;
}

/* The ally-colour filter is per-player presentation. Its Ally Color Mode button rides the console layer, so a
 * change drops the console cache and the next resource-bar pass re-sends the button with the new art. */
void G_SetMinimapAllyColor(gameClient_t *client, uint32_t mode) {
    client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = (uint16_t)MIN(mode, WC3_MINIMAP_ALLY_COLOR_WORLD);
    client->resourcebar.gold = -1;
}
