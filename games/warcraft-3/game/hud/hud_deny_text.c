/*
 * hud_deny_text.c — Deny Indicator (Options, Gameplay; issue #566, after Reforged 2.0's): a unit killed by its owner or
 * an ally gets a floating "Denied" over it (docs/games/warcraft-3/deny-indicator.md).
 *
 * The game tells every player who sees the dying unit, as it does a miss; the text carries UI_TEXT_OPTION with
 * cl_deny_indicator, so only a client whose player turned the option on draws it. Reforged's own marker is not
 * measured here: the look is this project's (the game-design skill), and a map may restyle it with DenyText* keys in
 * its UI\MiscData.txt. 1.29.2 has no deny marker.
 */
#include "../g_local.h"

#define DENY_TEXT "\x10" "cl_deny_indicator" "\x10" "Denied" // UI_TEXT_OPTION, the viewer's cvar, the word shown
#define DENY_TEXT_HEIGHT 0.024f   // WC3 UI units; the gold text's size, readable beside a bounty
#define DENY_TEXT_LIFETIME 1.5f   // seconds; a confirmation, shorter than a critical strike's 5
#define DENY_TEXT_FADE_START 0.75f // seconds; fades over its second half
#define DENY_TEXT_RISE 0.03f      // share of the viewport height per second; the bounty text's stock rise

/* A kill by the victim's own side: the killer's player treats the victim's as an ally (the same test that withholds
 * the bounty, G_AwardKillBounty). A unit that kills itself, or a death with no killer, is no deny. */
void G_DenyEvent(edict_t const *victim, edict_t const *killer) {
    miscText_t const tag = {
        .name = "Deny",
        .text = DENY_TEXT,
        .source = victim,
        .fallback_color = MAKE(color32_t, 230, 230, 255, 255), /* cool white: not gold's yellow nor damage's red */
        .fallback_lifetime = DENY_TEXT_LIFETIME,
        .fallback_fade_start = DENY_TEXT_FADE_START,
        .fallback_height = DENY_TEXT_HEIGHT,
        .fallback_velocity = { 0.0f, DENY_TEXT_RISE },
    };
    edict_t *viewers[MAX_CLIENTS];

    if (!victim || !killer || killer == victim || victim->s.player >= MAX_PLAYERS ||
        !G_PlayerTreatsPlayerAsAlly(killer->s.player, victim->s.player)) return;
    G_MiscFloatingText(&tag, viewers, G_UnitTextViewers(victim, viewers));
}
