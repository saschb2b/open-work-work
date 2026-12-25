/* What the label over a unit under the cursor says, for each viewer (#3011). Measured in 1.29.2 with
 * tools/parity/probes/input-hover-label.j, the same for a free cursor and one that aims:
 *   - your own unit has no label;
 *   - another player's unit or building has its owner's name in the relation's colour, and never its type;
 *   - a Hero adds its proper name and level, a mine its name and gold, for its own player too;
 *   - Neutral Hostile shows every unit's name, with its level unless that is 0, and no gold on a mine;
 *   - the other neutrals name their Heroes and mines, Neutral Passive also the buildings with UnitUI.slk's nbmmIcon
 *     (shops, fountains, taverns), and nothing else: no critter, villager or town house.
 * Ours named every unit by its type in white. The server writes the owner's line in its colour and the unit's name, so
 * the client needs neither the owner's name nor the relation's colour. */
#include "hud/hover_label.h"
#include "player/player_name.h"
#include "core/g_strings.h"
#include "games/warcraft-3/common/selection_circle.h"

_Static_assert(SELECT_RELATION_NEUTRAL == (int)WC3_RING_NEUTRAL && SELECT_RELATION_ENEMY == (int)WC3_RING_ENEMY,
               "the ring palette is indexed by selectionRelation_t");

#define HOVER_COLOR_SIZE 11 // bytes; "|cffrrggbb" and its NUL
#define HOVER_MINES 8 // types of mine named with each owner; retail has 3 a player can own, a map's ninth waits for its use

/* One owner's name as the viewers of one relation read it. Every unit of every snapshot asks for it, so it is rebuilt
 * only when the player's name changed. Derived from jass.name; not saved. */
typedef struct {
    char owner[sizeof(((gameClient_t *)0)->jass.name)];
    char text[MAX_PATHLEN];
} hoverOwner_t;

static hoverOwner_t hover_owners[MAX_PLAYERS][WC3_RING_RELATIONS];

/* The map's types of mine, looked for once: a script may rename a player with every kill. */
static struct {
    bool found;
    uint32_t count, types[HOVER_MINES];
} hover_mines;

void UI_ResetHoverLabels(void) {
    memset(hover_owners, 0, sizeof(hover_owners));
    memset(&hover_mines, 0, sizeof(hover_mines));
}

/* The player's name in the relation's colour. A colour inside the name ends in the relation's colour again: 1.29.2 draws
 * the rest of "|cff00ffffCy|ran" in it, where the text code's |r would leave it white. */
static cstring_t hover_owner_text(uint32_t player, selectionRelation_t relation, cstring_t name) {
    hoverOwner_t *entry = &hover_owners[player][relation];
    char color[HOVER_COLOR_SIZE];
    size_t len;

    if (!strcmp(entry->owner, name)) return entry->text;
    color32_t const ring = WC3_RingColor(&game.config.misc, (wc3RingRelation_t)relation);
    snprintf(color, sizeof(color), "|cff%02x%02x%02x", ring.r, ring.g, ring.b);
    strlcpy(entry->owner, name, sizeof(entry->owner));
    strlcpy(entry->text, color, sizeof(entry->text));
    for (cstring_t from = name; *from; from++) {
        len = strlen(entry->text);
        if (from[0] == '|' && (from[1] == 'r' || from[1] == 'R')) strlcat(entry->text, color, sizeof(entry->text)), from++;
        else if (len + 1 < sizeof(entry->text)) entry->text[len] = *from, entry->text[len + 1] = '\0';
    }
    strlcat(entry->text, "|r", sizeof(entry->text));
    return entry->text;
}

/* Keeps a type that shows its gold: a Gold Mine and what the Undead and the Night Elves put over one. */
static void add_mine(uint32_t type) {
    UnitAbilities_t const *row = G_UnitAbil(type);
    bool mine = false;
    if (!row || !row->abilList || hover_mines.count == HOVER_MINES) return;
    PARSE_LIST(row->abilList, abil, parse_segment) {
        uint32_t const code = G_AbilityCodeName(abil);
        mine |= code == MAKEFOURCC('A', 'g', 'l', 'd') || code == MAKEFOURCC('A', 'g', 'l', '2') ||
                code == MAKEFOURCC('A', 'b', 'g', 'm') || code == MAKEFOURCC('A', 'e', 'g', 'm');
    }
    if (mine) hover_mines.types[hover_mines.count++] = type;
}

/* Calls act with each text that an owner's line is a part of: the line, and the one over a mine of that player. */
static void each_owner_text(cstring_t line, void (*act)(cstring_t)) {
    char text[MAX_PATHLEN * 2];
    act(line);
    FOR_LOOP(i, hover_mines.count) {
        snprintf(text, sizeof(text), "%s\n%s", line, G_UnitName(hover_mines.types[i]));
        act(text);
    }
}

static void name_label(cstring_t text) { G_NameConfigstring(text); }

/* Whether another player's units have the same line: the computers of a game share one name. */
static bool line_is_shared(uint32_t player, cstring_t line) {
    FOR_LOOP(i, MAX_PLAYERS)
        FOR_LOOP(relation, WC3_RING_RELATIONS)
            if (i != player && !strcmp(hover_owners[i][relation].text, line)) return true;
    return false;
}

/* Names for the clients what the labels over a player's units can say, before one is seen: by its first use a line told
 * every client that somebody had come upon this player (#2207). Called again for a new name; the old lines are given
 * back, as a map that counts kills in its players' names would fill the pool. */
void UI_NameHoverOwner(uint32_t player) {
    cstring_t const name = player < PLAYER_NEUTRAL_AGGRESSIVE ? G_PlayerOwnName(G_GetPlayerClientByNumber(player)) : NULL;
    if (!hover_mines.found) {
        mapInfo_t const *info = level.mapinfo;
        FOR_LOOP(i, g_UnitUICount) add_mine(g_UnitUI[i].id);
        FOR_LOOP(i, info ? info->num_userCreatedUnits : 0) add_mine(info->userCreatedUnits[i].newUnitID);
        hover_mines.found = true;
    }
    FOR_LOOP(relation, WC3_RING_RELATIONS) {
        hoverOwner_t *entry = &hover_owners[player][relation];
        if (*entry->text && (!name || strcmp(entry->owner, name)) && !line_is_shared(player, entry->text))
            each_owner_text(entry->text, G_ForgetName);
        if (name) each_owner_text(hover_owner_text(player, relation, name), name_label);
        else memset(entry, 0, sizeof(*entry));
    }
}

/* A gold mine by its type, or a Haunted or Entangled one, over a mine or on bare ground. */
static bool hover_is_mine(edict_t const *ent) {
    mineOverlay_t const *ovl = G_GetMineOverlay(ent);
    /* The cheap tests first: a covered mine already proves an overlay. */
    return (ent->s.flags & EF_RESOURCE_SOURCE) || (ovl && ovl->parent) ||
        (G_UnitIsStructure(ent) && S_GoldMineIsOverlay(ent));
}

/* Hover values are presentation for one recipient. Zero means absent on the wire, so present resource values are offset
 * by one, below the flag of a labelled number. A Gold Mine and a Haunted or Entangled one each show their own gold,
 * "Gold: 0" when they have none. */
static uint32_t hover_gold(edict_t const *ent) { return MIN(ent->resources, ENT_HOVER_LABELED_VALUE - 2) + 1; }

/* Fills the snapshot's name slot and the number the client adds as a "Level" or "Gold:" line, and marks every mine: the
 * pointer over one is yellow for all players (r_cursor_mode.h). Only a Gold Mine's own type had the mark, so a Haunted
 * or Entangled one showed its owner's green or red (#3091).
 * A Hero's name and its owner's line are two names. They were one text, which no map start can name ahead: its first use
 * told every client that somebody had met this very Hero (#2207). A mine's gold leaves no room for a second name, but
 * a map has few types of mine, so UI_NameHoverOwner names each of them with each line. */
void UI_PublishHoverLabel(uint32_t viewer, edict_t const *ent, entityState_t *state) {
    uint32_t const player = ent->s.player;
    bool const hero = G_UnitIsHero(ent) && ent->unit_state, creep = player == PLAYER_NEUTRAL_AGGRESSIVE;
    bool const shop = player == PLAYER_NEUTRAL_PASSIVE && ent->data.UnitUI && ent->data.UnitUI->neutralBuildingMinimapIcon;
    int32_t const level = hero ? MAX(1, (int32_t)ent->unit_state->hero.level) : creep ? G_UnitLevel(ent) : 0;
    bool const mine = hover_is_mine(ent);
    uint32_t const gold = mine && !hero && !creep ? hover_gold(ent) : 0;
    cstring_t const owner = player < PLAYER_NEUTRAL_AGGRESSIVE && player != viewer
        ? G_PlayerOwnName(G_GetPlayerClientByNumber(player)) : NULL;
    cstring_t const line = owner ? hover_owner_text(player, G_SelectionRelation(viewer, ent), owner) : NULL;
    cstring_t name = hero ? G_HeroDisplayName(ent) : creep || shop || gold ? G_UnitDisplayName(ent) : line;
    char text[MAX_PATHLEN * 2]; /* more than the pool takes; G_NameConfigstring cuts between characters */

    if (mine) state->flags |= EF_RESOURCE_SOURCE;
    state->hover_value = level > 0 ? ENT_HOVER_LABEL((uint32_t)level, hero ? G_NameConfigstring(line) : 0) : gold;
    if (line && gold) snprintf(text, sizeof(text), "%s\n%s", line, name), name = text;
    state->name = G_NameConfigstring(name);
}
