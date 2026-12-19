/* world/unit_tint.c - the colour one player sees a unit in: its authored or scripted vertex colour with the tint and
 * the fade of its state over it. 1.29.2 draws a unit and its portrait in the same one (portrait-fade.j, #2943;
 * docs/games/warcraft-3/unit-vertex-color.md). The authoritative vertex_color stays as it is. */
#include "world/unit_tint.h"
#include "skills/s_skills.h"

#define WC3_FADED_ALPHA 0.5f // of 1; 1.29.2 draws ethereal units, and for their owner invisible and melded ones, at half
#define WC3_PHASE_SHIFT_ALPHA 0.0f // of 1; a phase-shifted unit and its portrait vanish until it returns

/* Measured on a white model: 1.29.2 showed 94, 126, 62 at half alpha over black, and 19, 95, 254 (portrait-fade.j). */
static color32_t const ethereal_tint = { .r = 191, .g = 255, .b = 127, .a = 255 };
static color32_t const illusion_tint = { .r = 19, .g = 95, .b = 255, .a = 255 };

static color32_t tinted(color32_t color, color32_t tint) {
    color.r = (uint8_t)((uint32_t)color.r * tint.r / 255u);
    color.g = (uint8_t)((uint32_t)color.g * tint.g / 255u);
    color.b = (uint8_t)((uint32_t)color.b * tint.b / 255u);
    return color;
}

/* How far the unit has faded into an invisibility, 0 to 1. Every invisibility ends at the same half, and two fades at
 * once go no further (a Banished unit with Permanent Invisibility); multiplying them drew such a unit at a quarter. */
static float unit_hidden(edict_t const *unit) {
    if (!unit->unit_state) return 0.0f;
    return S_UnitHasInvisibilityState(unit) ? 1.0f : MAX(S_WindWalkProgress((edict_t *)unit),
        MAX(S_PermanentInvisibilityProgress(unit), S_ShadowMeldProgress(unit)));
}

/* Hero dissipation, ethereal form, Phase Shift and the fade into invisibility show to every viewer who sees the unit;
 * only the illusion's blue is for the owner and shared vision. Fix (#2990): the fade was for the owner alone too, so an
 * enemy saw a Blademaster whole until he vanished. 1.29.2's enemy sees him fade to half, as his owner does
 * (wind-walk-view.j), and sees a unit with Permanent Invisibility that he detects at half. */
bool G_UnitTint(edict_t *viewer, edict_t const *unit, color32_t *out) {
    uint32_t player;
    color32_t color;
    float alpha = 1.0f, fade = 1.0f;
    bool tint;

    if (!unit || !unit->inuse || !out) return false;
    tint = G_UnitHasFlag(unit, UNIT_FLAG_VERTEX_COLOR_SET);
    color = tint ? unit->vertex_color : COLOR32_WHITE;
    /* Doodads and destructables never have any of these states, and they are most edicts (6,000 of 8,500 on Divide
     * and Conquer, each with an empty unit_state): asking every one of them for both statuses, for each recipient,
     * was over half the tint pass (#1269). */
    if (!(unit->svflags & SVF_STATIC_SCENERY)) {
        alpha = G_UnitDissipatePresentationAlpha(unit);
        if (unit_hasstatusstate(unit, WC3_STATUS_STATE_ETHEREAL)) {
            fade = WC3_FADED_ALPHA;
            color = tinted(color, ethereal_tint);
        }
        if (S_UnitHasStatus(unit, MAKEFOURCC('B','p','s','h'))) alpha *= WC3_PHASE_SHIFT_ALPHA;
    }

    /* Most entities have no authored tint, no fade and are no illusion. Reject those before the potentially expensive
     * FoW/detector queries, which decide for all others. */
    if (!(unit->svflags & SVF_STATIC_SCENERY)) fade = MIN(fade, 1.0f - (1.0f - WC3_FADED_ALPHA) * unit_hidden(unit));
    if (!tint && alpha >= 1.0f && fade >= 1.0f && !(unit->aiflags & AI_ILLUSION)) return false;

    if (viewer && viewer->client) {
        player = viewer->client->ps.number;
        if (unit->s.player != player && !G_FowPlayerCanSeeEntity(player, unit)) return false;
        if ((unit->aiflags & AI_ILLUSION) &&
            (unit->s.player == player || G_FowPlayersShareVision(player, unit->s.player))) {
            color = tinted(color, illusion_tint);
            tint = true;
        }
    }

    alpha *= fade;
    if (!tint && alpha >= 1.0f) return false;
    color.a = (uint8_t)MIN(255, MAX(0, (int)((float)color.a * alpha + 0.5f)));
    *out = color;
    return true;
}
