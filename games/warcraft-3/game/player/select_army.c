/*
 * player/select_army.c -- one key for the player's whole army ("cmd selectarmy", #2964,
 * docs/games/warcraft-3/army-key.md).
 *
 * StarCraft II's F2, which Warcraft III players keep asking for. 1.29.2 has nothing like it, so the shipped config.cfg
 * binds no key: a player chooses one on the Hotkeys page of Options, and without it nothing changes.
 */
#include "g_tournament.h"
#include "player/select_army.h"
#include "player/selection_prefs.h"
#include "player/shortcuts.h"
#include "skills/s_skills.h"

/* Whether a unit goes to a fight with the rest: it walks, and it strikes, casts or blows itself up. Heroes, summoned
 * units and Militia do. Workers, buildings, illusions and units in training are no fighters (G_TournamentFighter), a
 * Ghoul at the trees stays at work, a ward stands where it was put, and a Zeppelin, a Shade and a transport ship have
 * neither a weapon nor mana. */
bool G_UnitIsArmy(edict_t const *unit) {
    if (!G_TournamentFighter(unit) || (unit->s.flags & EF_GATHERING)) return false;
    if ((unit->aiflags & AI_IMMOBILE) || unit->data.UnitBalance->speed <= 0) return false;
    return S_UnitHasWeapon(unit) || unit->mana.max_value > 0 || G_UnitHasClassification(unit, WC3_UNIT_TYPE_SAPPER);
}

/* The player's own ones that can be selected now: a unit in a transport cannot, and an ally's shared army is the
 * ally's to lead. */
static bool army_member(gameClient_t *client, edict_t const *unit) {
    return unit->inuse && unit->s.player == client->ps.number && G_UnitIsArmy(unit) && G_UnitCanBeSelected(client, unit);
}

/* The order of the multi-selection panel, Heroes first; units of one type stand by their number. */
static bool army_before(edict_t const *a, edict_t const *b) {
    int32_t const order = G_CompareSelectionOrder(a, b);
    return order ? order < 0 : a->s.number < b->s.number;
}

/* The first `max` of the army behind `after`, or of the whole army without it, in that order. */
static uint32_t army_next(gameClient_t *client, edict_t const *after, edict_t **units, uint32_t max) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, army_member(client, ent) && (!after || army_before(after, ent))) {
        uint32_t at = n;
        if (n < max) n++;
        else if (army_before(ent, units[max - 1])) at = max - 1;
        else continue;
        for (; at > 0 && army_before(ent, units[at - 1]); at--) units[at] = units[at - 1];
        units[at] = ent;
    }
    return n;
}

/* An army larger than one selection comes in parts, a press for each. The last unit of the part that is selected now,
 * NULL when the selection is anything else, so that the next press begins with the first part again. */
static edict_t const *army_part_end(gameClient_t *client, uint32_t limit) {
    edict_t const *first = NULL, *last = NULL;
    uint32_t selected = 0, before = 0, within = 0;
    FOR_SELECTED_UNITS(client, ent) {
        if (!army_member(client, ent)) return NULL;
        if (!first || army_before(ent, first)) first = ent;
        if (!last || army_before(last, ent)) last = ent;
        selected++;
    }
    if (selected != limit) return NULL;
    FILTER_EDICTS(ent, army_member(client, ent)) {
        if (army_before(ent, first)) before++;
        else if (!army_before(last, ent)) within++;
    }
    return within == limit && before % limit == 0 ? last : NULL;
}

/* A press without an army leaves the selection as it is, as F8 without an idle worker does. */
void G_SelectArmy(edict_t *clent) {
    gameClient_t *client = clent ? clent->client : NULL;
    edict_t *units[WC3_SELECTION_MAX];
    if (!client) return;
    uint32_t const limit = MIN(G_SelectionLimit(client), WC3_SELECTION_MAX);
    edict_t const *after = army_part_end(client, limit);
    uint32_t n = army_next(client, after, units, limit);
    if (!n && after) n = army_next(client, NULL, units, limit);
    if (n) G_SelectShortcutUnits(clent, units, n, false);
}
