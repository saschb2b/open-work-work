/*
 * ed_unit.c - World Editor's Unit palette and placing units, buildings, heroes, items and start locations
 * (docs/editor/units-and-items.md). The palette lists the units of Units\UnitData.slk that UnitUI.slk shows in the
 * editor (inEditor 1, hiddenInEditor 0), the items of ItemData.slk and the start location, The Frozen Throne's
 * (version 1) only in its maps. A unit's race menu entry is its race, the neutrals' UnitUI.slk hostilePal; its group
 * Special (UnitUI.slk special), Buildings (UnitBalance.slk isbldg), Heroes or Units; the melee menu its campaign
 * column. Names and icons are the profile files' Name, EditorSuffix and Art. The players are the open map's
 * war3map.w3i players, then Neutral Hostile and Neutral Passive. With an object chosen a click on the map places one
 * there with World Editor's defaults (w3_units.c) as one edit: war3mapUnits.doo takes it at its end with the next
 * creation number. A start location is one per player: the click moves the player's own if there is one, and the
 * player's war3map.w3i start follows it. Units stamp nothing into war3map.wpm (docs/editor/pathing.md). The map's
 * custom units and items (war3map.w3u, w3t) are listed beside their bases, and every object the map changes shows
 * the name and the icon the Object Editor has for it.
 */
#include "ed_object.h"
#include "ed_creeplevel.h"
#include "ed_escape.h"
#include "ed_filter.h"
#include "ed_workspace.h"
#include "editor/edp_inspect.h"
#include <stdlib.h>

#define ED_UNIT_ART "Art" /* the profile column of an object's icon, the field uico of a unit and iico of an item */

/* The race menu: each entry's string and the UnitData.slk race it lists; the neutrals list the other races by
 * hostilePal, the items ItemData.slk. TODO: World Editor 1.29.2's entries are in its own code; these are its strings
 * (WESTRING_RACE_*, WESTRING_NEUTRAL_*, WESTRING_ITEMS) in an order not compared. */
static struct {
    cstring_t key, race;
} const ed_races[ED_RACES] = {
    [RACE_HUMAN] = { "WESTRING_RACE_HUMAN", "human" },
    [RACE_ORC] = { "WESTRING_RACE_ORC", "orc" },
    [RACE_UNDEAD] = { "WESTRING_RACE_UNDEAD", "undead" },
    [RACE_NIGHTELF] = { "WESTRING_RACE_NIGHTELF", "nightelf" },
    [RACE_HOSTILE] = { "WESTRING_NEUTRAL_HOSTILE", NULL },
    [RACE_PASSIVE] = { "WESTRING_NEUTRAL_PASSIVE", NULL },
    [RACE_NAGA] = { "WESTRING_RACE_NEUTRAL_NAGA", "naga" },
    [RACE_ITEMS] = { "WESTRING_ITEMS", NULL },
};

/* The groups' headings. TODO: their order in World Editor 1.29.2 is not compared. */
static cstring_t const ed_group_keys[ED_GROUPS] = {
    [GROUP_UNITS] = "WESTRING_UNITS",
    [GROUP_BUILDINGS] = "WESTRING_UTYPE_BUILDINGS",
    [GROUP_HEROES] = "WESTRING_UTYPE_HEROES",
    [GROUP_SPECIAL] = "WESTRING_UTYPE_SPECIAL",
};

/* The item class menu: ItemData.slk's class and its string; entry 0 is any class. */
static struct {
    cstring_t cls, key;
} const ed_classes[ED_CLASSES] = {
    { NULL, "WESTRING_ITEMCLASS_ANY" },
    { "Permanent", "WESTRING_ITEMCLASS_PERMANENT" },
    { "Charged", "WESTRING_ITEMCLASS_CHARGED" },
    { "PowerUp", "WESTRING_ITEMCLASS_POWERUP" },
    { "Artifact", "WESTRING_ITEMCLASS_ARTIFACT" },
    { "Purchasable", "WESTRING_ITEMCLASS_PURCHASABLE" },
    { "Campaign", "WESTRING_ITEMCLASS_CAMPAIGN" },
    { "Miscellaneous", "WESTRING_ITEMCLASS_MISCELLANEOUS" },
};

static cstring_t const ed_unit_keys[U_TEXTS] = {
    [U_MELEE] = "WESTRING_MELEE",
    [U_CAMPAIGN] = "WESTRING_CAMPAIGN",
    [U_ANYLEVEL] = "WESTRING_ANYLEVEL",
    [U_LEVEL] = "WESTRING_LEVEL",
    [U_PLAYER_NA] = "WESTRING_PLAYER_NA",
    [U_PLAYER_NP] = "WESTRING_PLAYER_NP",
    [U_START] = "WESTRING_STARTLOCATION",
};

edUnits_t edu;
static edGaps_t ed_gaps[2]; /* what the profile files lack since the last Ed_ProfileGaps: a Name, an Art */

static void Ed_Gap(edGaps_t *g, cstring_t sec) {
    size_t const at = strlen(g->ids);
    if (g->count++ < ED_GAP_IDS) snprintf(g->ids + at, sizeof(g->ids) - at, "%s%s", at ? " " : "", sec);
}

/* A profile value as shown: a WESTRING_ key's string, else the text itself without quotes around it. */
static void Ed_ProfileText(stbIniCache_t const *strings, cstring_t value, char *out) {
    size_t len = strlen(value);
    if (!strncmp(value, "WESTRING_", 9)) {
        Ed_Resolve(strings, value, out);
        return;
    }
    if (len >= 2 && value[0] == '"' && value[len - 1] == '"') value++, len -= 2;
    snprintf(out, ED_MAX_STRING, "%.*s", (int)len, value);
}

/* Profile files as one INI text, each after the one before, from a list ending with NULL (w3_profile_files, the
 * Scenario dialog's abilities and upgrades): an object's sections in its Func and Strings files are both searched.
 * A file the data lacks is logged by Ed_ReadText. */
char *Ed_ReadProfile(cstring_t const *files) {
    char *all = NULL;
    size_t len = 0;
    for (cstring_t const *p = files; *p; p++) {
        char *text = Ed_ReadText(*p), *grown;
        size_t const n = text ? strlen(text) : 0;
        if (text && !(grown = realloc(all, len + n + 2)))
            fprintf(stderr, "editor: out of memory for %s\n", *p);
        else if (text) all = grown, memcpy(all + len, text, n), all[len + n] = '\n', len += n + 1, all[len] = '\0';
        free(text);
    }
    return all;
}

/* An object's tooltip (Name, a space and EditorSuffix) and icon (Art's first image) from the profile files; without a
 * Name it shows its id, and both gaps are logged. */
void Ed_ProfileButton(stbIniCache_t const *strings, stbIniCache_t const *profile, uint32_t id, edButton_t *b) {
    char sec[5], suffix[ED_MAX_STRING] = "";
    snprintf(sec, sizeof(sec), "%.4s", (char const *)&id);
    cstring_t const name = Stb_IniCacheFind(profile, sec, "Name"), art = Stb_IniCacheFind(profile, sec, "Art");
    cstring_t const more = Stb_IniCacheFind(profile, sec, "EditorSuffix");
    if (name) Ed_ProfileText(strings, name, b->text);
    else snprintf(b->text, sizeof(b->text), "%s", sec);
    if (more) Ed_ProfileText(strings, more, suffix);
    size_t const at = strlen(b->text);
    if (suffix[0]) snprintf(b->text + at, sizeof(b->text) - at, " %s", suffix);
    snprintf(b->icon, sizeof(b->icon), "%.*s", art ? (int)strcspn(art, ",") : 0, art ? art : "");
    if (!name) Ed_Gap(&ed_gaps[0], sec);
    if (!art) Ed_Gap(&ed_gaps[1], sec);
    b->value = id;
}

/* What Ed_ProfileButton missed since the last call, one line for each of Name and Art: how many of the table's
 * objects lack it and which, as many ids as ED_GAP_IDS. 1.29.2's data gives about 100 abilities no Art, and a line
 * for each buried the start-up log's real gaps. */
void Ed_ProfileGaps(cstring_t table) {
    FOR_LOOP(k, 2) {
        edGaps_t *g = &ed_gaps[k];
        cstring_t const more = g->count > ED_GAP_IDS ? " ..." : "";
        if (g->count)
            fprintf(stderr, "editor: the profile files give %u %s no %s: %s%s\n", g->count, table, k ? "Art" : "Name", g->ids, more);
        *g = (edGaps_t){ 0 };
    }
}

/* A unit's race menu entry: its race's, else Neutral Hostile or Passive by UnitUI.slk's hostilePal. TODO: creeps,
 * critters, commoner, demon and other are not told apart further; World Editor 1.29.2's rule is not compared. */
static edRace_t Ed_RaceOf(w3UnitRow_t const *u) {
    FOR_LOOP(r, ED_RACES) if (ed_races[r].race && u->race && !strcmp(ed_races[r].race, u->race)) return (edRace_t)r;
    return u->hostile ? RACE_HOSTILE : RACE_PASSIVE;
}

/* An item's class menu entry; 0 (any class only), logged, for a class the menu lacks. */
static uint32_t Ed_ClassOf(w3ItemRow_t const *it) {
    for (uint32_t c = 1; c < ED_CLASSES; c++) if (it->cls && !strcmp(it->cls, ed_classes[c].cls)) return c;
    fprintf(stderr, "editor: Units\\ItemData.slk's %.4s has class %s, which no menu entry lists\n",
            (char const *)&it->id, it->cls ? it->cls : "(none)");
    return 0;
}

/* The palette's strings, then its objects: every unit and item of the tables and the start location, whose icon is
 * UI\WorldEditData.txt's [WorldEditArt] StartLocationIcon. The tables stay loaded for the placements. */
void Ed_LoadUnits(stbIniCache_t const *strings, stbIniCache_t const *data) {
    stbIniCache_t profile = { 0 };
    Ed_FreeUnits();
    FOR_LOOP(i, U_TEXTS) Ed_Resolve(strings, ed_unit_keys[i], edu.text[i]);
    FOR_LOOP(i, ED_RACES) Ed_Resolve(strings, ed_races[i].key, edu.races[i]);
    FOR_LOOP(i, ED_GROUPS) Ed_Resolve(strings, ed_group_keys[i], edu.groups[i]);
    FOR_LOOP(i, ED_CLASSES) Ed_Resolve(strings, ed_classes[i].key, edu.classes[i]);
    FOR_LOOP(p, MAP_WIDE_PLAYER_SLOTS) {
        char key[ED_MAX_STRING];
        snprintf(key, sizeof(key), "WESTRING_PLAYER_%02u", p);
        if (strings && Stb_IniCacheFind(strings, "WorldEditStrings", key)) Ed_Resolve(strings, key, edu.players[p]);
    }
    edu.tables = (w3UnitTables_t){ .path = Ed_PathTables() };
    W3_LoadUnitTables(&edu.tables);
    w3UnitTables_t const *t = &edu.tables;
    char *text = Ed_ReadProfile(w3_profile_files);
    if (text && !Stb_IniCacheLoadBuffer(&profile, text)) fprintf(stderr, "editor: the profile files do not parse\n");
    if (!(edu.objects = calloc(ARRAY_COUNT(t->units) + ARRAY_COUNT(t->items) + 1, sizeof(*edu.objects)))) {
        fprintf(stderr, "editor: out of memory for the Unit palette\n");
        Stb_IniCacheFree(&profile), free(text);
        return;
    }
    FOR_EACH_ARRAY(w3UnitRow_t, u, t->units) {
        edUnitObj_t *o = &edu.objects[ARRAY_COUNT(edu.objects)++];
        Ed_ProfileButton(strings, &profile, u->id, &o->b);
        W3_UnitKind(t, u->id, &o->kind);
        o->race = Ed_RaceOf(u), o->campaign = u->campaign, o->tft = u->version >= 1;
        o->group = u->special ? GROUP_SPECIAL : o->kind == W3_UK_BUILDING ? GROUP_BUILDINGS
                 : o->kind == W3_UK_HERO ? GROUP_HEROES : GROUP_UNITS;
        o->shown = u->inEditor && !u->hidden, o->level = u->level;
        if (Ed_CreepRace(o->race)) edu.clevels = MAX(edu.clevels, u->level + 1);
    }
    FOR_EACH_ARRAY(w3ItemRow_t, it, t->items) {
        edUnitObj_t *o = &edu.objects[ARRAY_COUNT(edu.objects)++];
        Ed_ProfileButton(strings, &profile, it->id, &o->b);
        o->kind = W3_UK_ITEM, o->race = RACE_ITEMS, o->tft = it->version >= 1, o->shown = true;
        o->level = it->level, o->cls = Ed_ClassOf(it), edu.levels = MAX(edu.levels, it->level + 1);
    }
    edUnitObj_t *start = &edu.objects[ARRAY_COUNT(edu.objects)++];
    cstring_t const icon = data ? Stb_IniCacheFind(data, "WorldEditArt", "StartLocationIcon") : NULL;
    if (!icon) fprintf(stderr, "editor: UI\\WorldEditData.txt has no StartLocationIcon in [WorldEditArt]\n");
    *start = (edUnitObj_t){ .kind = W3_UK_START, .race = ED_RACES, .group = GROUP_SPECIAL, .shown = true };
    start->b.value = W3_START_LOCATION;
    memcpy(start->b.text, edu.text[U_START], sizeof(start->b.text));
    snprintf(start->b.icon, sizeof(start->b.icon), "%s", icon ? icon : "");
    Ed_ProfileGaps("units and items");
    Stb_IniCacheFree(&profile), free(text);
}

void Ed_FreeUnits(void) {
    free(edu.objects), free(edu.listed);
    W3_FreeUnitTables(&edu.tables);
    edu = (edUnits_t){ .object = -1 };
}

static int Ed_UnitByName(void const *a, void const *b) {
    uint32_t const i = *(uint32_t const *)a, j = *(uint32_t const *)b;
    int const c = strcasecmp(edu.objects[i].b.text, edu.objects[j].b.text);
    return c ? c : (i > j) - (i < j);
}

/* The open map's objects by name, The Frozen Throne's where its war3mapUnits.doo is subversion 11. */
static void Ed_UnitListed(void) {
    unitsFile_t const *file = ed.doc.place[LAYER_UNITS];
    bool const tft = file && file->subver >= 11;
    uint32_t const count = ARRAY_COUNT(edu.objects);
    uint32_t *listed = count ? malloc(count * sizeof(*listed)) : NULL;
    free(edu.listed), edu.listed = listed, ARRAY_COUNT(edu.listed) = 0;
    if (count && !listed) fprintf(stderr, "editor: out of memory for the Unit palette's list\n");
    FOR_LOOP(i, listed ? count : 0)
        if (edu.objects[i].shown && (tft || !edu.objects[i].tft)) listed[ARRAY_COUNT(edu.listed)++] = i;
    if (listed) qsort(listed, ARRAY_COUNT(edu.listed), sizeof(*listed), Ed_UnitByName);
}

/* An object's name and icon as the map's object data gives them over the tables: the Object Editor's name for it and
 * its Art field's first image (a unit's uico, an item's iico), through the Object Editor's own lookup. The icon loads
 * again when it changed. */
static void Ed_UnitLook(w3ObjKind_t kind, edUnitObj_t *o) {
    uint32_t const base = o->base ? o->base : o->b.value;
    edObj_t const obj = { .id = o->b.value, .base = base, .custom = o->base != 0, .use = Ed_ObjUse(o->kind) };
    char art[W3O_MAX_VALUE];
    PATHSTR icon;
    Ed_ObjName(kind, obj.id, base, o->b.text, sizeof(o->b.text));
    if (!Ed_ObjColumn(kind, &obj, ED_UNIT_ART, art, sizeof(art))) return;
    snprintf(icon, sizeof(icon), "%.*s", (int)strcspn(art, ","), art);
    if (strcmp(icon, o->b.icon)) memcpy(o->b.icon, icon, sizeof(icon)), o->b.gl = 0;
}

/* The map's custom units and items after the tables' objects, each as its base is listed (race, group, class), then
 * the list again; the chosen object stays chosen while it is there. A custom object whose base the palette lacks is
 * logged and left out. Every object shows the name and the icon the map gives it (Ed_UnitLook): a custom one its own,
 * a standard one the map changed the changed ones, and the tables' again once the map no longer changes it.
 * TODO: a custom object's changed race, group or class is not followed; its base's are. */
void Ed_UnitCustoms(void) {
    uint32_t const chosen = edu.object >= 0 ? edu.objects[edu.object].b.value : 0;
    uint32_t n = 0;
    while (n < ARRAY_COUNT(edu.objects) && !edu.objects[n].base) n++;
    ARRAY_COUNT(edu.objects) = n, edu.object = -1;
    FOR_LOOP(i, n) {
        edUnitObj_t *o = &edu.objects[i];
        w3ObjKind_t const k = o->kind == W3_UK_ITEM ? W3O_ITEMS : W3O_UNITS;
        objFile_t const *f = ed.doc.open ? Ed_ObjFile(k) : NULL;
        bool const changed = o->kind != W3_UK_START && f && W3_ObjRecord(f, o->b.value);
        if (changed || o->changed) Ed_UnitLook(k, o);
        o->changed = changed;
    }
    for (w3ObjKind_t k = W3O_UNITS; k <= W3O_ITEMS; k++) {
        objFile_t const *f = ed.doc.open ? Ed_ObjFile(k) : NULL;
        uint32_t const more = f ? ARRAY_COUNT(f->custom) : 0;
        edUnitObj_t *grown = more ? realloc(edu.objects, (ARRAY_COUNT(edu.objects) + more) * sizeof(*grown)) : NULL;
        if (more && !grown) fprintf(stderr, "editor: out of memory for the custom objects\n");
        if (!grown) continue;
        edu.objects = grown;
        FOR_EACH_ARRAY(objRecord_t, r, f->custom) {
            int32_t base = -1;
            FOR_LOOP(i, n) if (edu.objects[i].b.value == r->base) base = (int32_t)i;
            if (base < 0) {
                fprintf(stderr, "editor: the Unit palette has no %.4s, the base of %s's %.4s\n", (char const *)&r->base,
                        ed.doc.path, (char const *)&r->id);
                continue;
            }
            edUnitObj_t *o = &edu.objects[ARRAY_COUNT(edu.objects)++];
            *o = edu.objects[base], o->base = r->base, o->b.value = r->id, o->changed = false;
            Ed_UnitLook(k, o);
        }
    }
    Ed_UnitListed();
    FOR_EACH_ARRAY(uint32_t, i, edu.listed) if (edu.objects[*i].b.value == chosen) edu.object = (int32_t)*i;
}

/* The open map's objects (Ed_UnitCustoms) and its owners: its war3map.w3i players in the file's order, then Neutral
 * Hostile and Neutral Passive by W3_NeutralSlot. A player whose WESTRING_PLAYER_ the strings lack shows the key,
 * logged. Nothing is chosen; the first player and race are.
 * TODO: World Editor 1.29.2 sorts as its list does and may begin on another player or race; not compared. */
void Ed_UnitOpen(void) {
    w3iFile_t const *w3i = ed.doc.w3i;
    uint32_t const neutral = W3_NeutralSlot(w3i);
    edu.object = -1, edu.rng = (ed.time * 2654435761u) | 1, edu.owner = edu.race = edu.melee = edu.level = edu.cls = 0;
    Ed_UnitCustoms();
    edu.num_owners = 0;
    if (!w3i) fprintf(stderr, "editor: %s keeps its war3map.w3i as read: the Unit palette offers neutrals only\n",
                      ed.doc.path);
    for (uint32_t i = 0; w3i && i < ARRAY_COUNT(w3i->playerList); i++) {
        uint32_t const p = w3i->playerList[i].number;
        edButton_t *b = &edu.owners[edu.num_owners];
        if (p >= MAP_WIDE_PLAYER_SLOTS || edu.num_owners + 2 >= ED_MAX_OWNERS) {
            fprintf(stderr, "editor: %s's war3map.w3i player %u is past the Unit palette's players\n", ed.doc.path, p);
            continue;
        }
        if (!edu.players[p][0])
            fprintf(stderr, "editor: World Editor's strings lack WESTRING_PLAYER_%02u; the editor shows the key\n", p);
        if (edu.players[p][0]) memcpy(b->text, edu.players[p], sizeof(b->text));
        else snprintf(b->text, sizeof(b->text), "WESTRING_PLAYER_%02u", p);
        b->value = p, edu.num_owners++;
    }
    FOR_LOOP(k, 2) {
        edButton_t *b = &edu.owners[edu.num_owners++];
        memcpy(b->text, edu.text[U_PLAYER_NA + k], sizeof(b->text));
        b->value = neutral + k * W3_PASSIVE;
    }
}

/* Whether the chosen owner is one of the map's players rather than a neutral. */
static bool Ed_OwnerIsPlayer(void) { return edu.owner + 2 < edu.num_owners; }

/* Where an object goes in the open map, owned by the chosen player; an item by Neutral Passive, as every item of the
 * 1.29.2 maps is. A custom object goes as its base does, under its own id. */
static w3UnitSite_t Ed_UnitSite(edUnitObj_t const *o) {
    unitsFile_t const *file = ed.doc.place[LAYER_UNITS];
    uint32_t const neutral = W3_NeutralSlot(ed.doc.w3i);
    w3UnitSite_t s = { .w3e = ed.doc.w3e, .subver = file ? file->subver : 0 };
    W3_UnitSiteOf(&edu.tables, o->base ? o->base : o->b.value, &s);
    s.id = o->b.value;
    s.player = o->kind == W3_UK_ITEM ? neutral + W3_PASSIVE : edu.owners[edu.owner].value;
    s.hostile = s.player == neutral;
    return s;
}

/* The chosen object placed at x, y as one edit, with World Editor's defaults and the creation number after the
 * highest war3mapUnits.doo holds; a start location of a player who has one moves it there instead (one move). A start
 * location is only a player's: with a neutral chosen nothing is placed. TODO: whether World Editor 1.29.2 moves the
 * player's start location or refuses a second is not compared.
 * turn is a script's facing for it (ed_place, radians) over World Editor's own, NULL as a click places; a start
 * location takes none, since the one a player has is moved, not placed. */
bool Ed_UnitPlaceTurned(float x, float y, float const *turn) {
    edList_t const *list = Ed_List(LAYER_UNITS);
    if (edu.object < 0) return false;
    if (edu.objects[edu.object].kind == W3_UK_START && (turn || !Ed_OwnerIsPlayer())) return false;
    w3UnitSite_t site = Ed_UnitSite(&edu.objects[edu.object]);
    site.turn = turn;
    dooUnit_t u = W3_NewUnit(&site, (float[]){ x, y }, &edu.rng);
    dooUnit_t const *recs = list ? (dooUnit_t const *)list->recs : NULL;
    FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) {
        if (site.kind == W3_UK_START && recs[i].id == u.id && recs[i].player == u.player) {
            Ed_Move(LAYER_UNITS, i, recs[i].pos, u.pos);
            return true;
        }
        u.editorId = MAX(u.editorId, recs[i].editorId + 1);
    }
    return Ed_Place(LAYER_UNITS, &u);
}

bool Ed_UnitPlaceAt(float x, float y) { return Ed_UnitPlaceTurned(x, y, NULL); }

/* The placement a click at the pointer would make, without making it: false while no object is chosen or the pointer is
 * off the map. The viewport draws its model there (ed_models.c) and an outline. */
bool Ed_UnitPlacing(dooUnit_t *u) {
    vec3_t hit;
    if (edu.object < 0 || !ed.over_map || ed.drag != DRAG_NONE) return false;
    if (!Ed_Trace(ed.pointer.x, ed.pointer.y, &hit)) return false;
    uint32_t seed = edu.rng; /* the draws the click will make, without making them */
    w3UnitSite_t const site = Ed_UnitSite(&edu.objects[edu.object]);
    *u = W3_NewUnit(&site, (float[]){ hit.x, hit.y }, &seed);
    return true;
}

/* The chosen object's site, which the placement ghost checks (ed_ghost.c); false while none is chosen. */
bool Ed_ChosenSite(w3UnitSite_t *site) {
    if (edu.object < 0) return false;
    *site = Ed_UnitSite(&edu.objects[edu.object]);
    return true;
}

/* Where a click would place the chosen object: an outline at the spot, put on the grid as the placement would be. */
void Ed_DrawUnitPlacing(struct nk_command_buffer *out) {
    dooUnit_t u;
    if (Ed_UnitPlacing(&u)) Ed_DrawOutline(out, u.pos);
}

/* A start location placed or moved takes its war3map.w3i player's start along, as World Editor keeps them together
 * (1,059 of the 1,065 start locations of the 1.29.2 maps stand at it); undone, the start goes back. A placement keeps
 * the start it replaced in from; a move takes the start along only from where the start location stood. TODO: a
 * deleted start location leaves the player's start where it was; World Editor 1.29.2 is not compared. */
void Ed_StartApply(edCmd_t *cmd, bool forward) {
    edList_t const *list = Ed_List(LAYER_UNITS);
    if (cmd->layer != LAYER_UNITS || (cmd->kind != CMD_PLACE && cmd->kind != CMD_MOVE) || !list) return;
    bool const in = cmd->kind == CMD_MOVE || forward;
    dooUnit_t const *u = in ? &((dooUnit_t const *)list->recs)[cmd->index] : &cmd->rec.unit;
    w3iPlayer_t *p = NULL;
    if (u->id != (uint32_t)W3_START_LOCATION) return;
    for (uint32_t i = 0; ed.doc.w3i && i < ARRAY_COUNT(ed.doc.w3i->playerList); i++)
        if (ed.doc.w3i->playerList[i].number == u->player) p = &ed.doc.w3i->playerList[i];
    if (!p) {
        fprintf(stderr, "editor: %s has no war3map.w3i player %u the editor changes; its start stays\n", ed.doc.path,
                u->player);
        return;
    }
    float const *left = cmd->kind == CMD_MOVE ? (forward ? cmd->from : cmd->to) : NULL;
    if (left && (p->start[0] != left[0] || p->start[1] != left[1])) return; /* apart before: left apart */
    if (cmd->kind == CMD_PLACE && forward) memcpy(cmd->from, p->start, sizeof(cmd->from));
    memcpy(p->start, in ? u->pos : cmd->from, sizeof(p->start));
}

/* Whether the palette lists an object under the menus' choices: the race's units of the melee menu's kind, the items
 * of the level and class chosen, and the start location under every player race while a player of the map owns. */
static bool Ed_UnitShown(edUnitObj_t const *o) {
    if (o->kind == W3_UK_START) return Ed_OwnerIsPlayer() && edu.race < RACE_HOSTILE;
    if (o->race != (edRace_t)edu.race) return false;
    if (o->kind == W3_UK_ITEM) return (!edu.level || o->level + 1 == edu.level) && (!edu.cls || o->cls == edu.cls);
    return o->campaign == (edu.melee == 1) && (!Ed_CreepRace(o->race) || !edu.level || o->level + 1 == edu.level);
}

/* The object of an id chosen for the owner menu's entry owner, as clicks do it (a script's ed_choose, ed_choose.c):
 * the owner, the race menu on the object's race, the melee menu on Melee or Campaign as its campaign column says, the
 * items' level and class menus back on any only where they hide it, then the click on its icon, which shows the
 * palette and puts the terrain brush and the Doodad palette's object down. False, and nothing changed, when the open
 * map's palette does not list the id or it is the start location and the owner a neutral, who has none. */
bool Ed_UnitChoose(uint32_t id, uint32_t owner) {
    FOR_EACH_ARRAY(uint32_t, i, edu.listed) {
        edUnitObj_t const *o = &edu.objects[*i];
        if (o->b.value != id) continue;
        if (o->kind == W3_UK_START && owner + 2 >= edu.num_owners) return false;
        edu.owner = owner;
        if (o->kind != W3_UK_START) edu.race = o->race;
        else if (edu.race >= RACE_HOSTILE) edu.race = RACE_HUMAN; /* every player race lists the start location */
        if (o->kind != W3_UK_START && o->kind != W3_UK_ITEM) edu.melee = o->campaign;
        if (!Ed_UnitShown(o)) edu.level = edu.cls = 0;
        edd.palette = PALETTE_UNITS, edu.object = (int32_t)*i, edd.object = -1, ed.brush.tool = -1, ed.sel.index = -1;
        return true;
    }
    return false;
}

/* The menus' entries as shown. */
static void Ed_OwnerText(uint32_t i, char *out) { snprintf(out, ED_MAX_STRING, "%s", edu.owners[i].text); }
static void Ed_RaceText(uint32_t i, char *out) { snprintf(out, ED_MAX_STRING, "%s", edu.races[i]); }
static void Ed_MeleeText(uint32_t i, char *out) { snprintf(out, ED_MAX_STRING, "%s", edu.text[U_MELEE + i]); }
static void Ed_ClassText(uint32_t i, char *out) { snprintf(out, ED_MAX_STRING, "%s", edu.classes[i]); }
static void Ed_LevelText(uint32_t i, char *out) {
    if (!i) snprintf(out, ED_MAX_STRING, "%s", edu.text[U_ANYLEVEL]);
    else snprintf(out, ED_MAX_STRING, "%.*s %u", ED_MAX_STRING / 2, edu.text[U_LEVEL], i - 1);
}

/* A drop-down of count entries in the layout's next slot, the chosen one shown; the choice after this frame. */
static uint32_t Ed_Drop(void (*entry)(uint32_t i, char *out), uint32_t count, uint32_t chosen, float w, float h) {
    struct nk_context *nk = ed.nk;
    char text[ED_MAX_STRING];
    entry(chosen, text);
    struct nk_vec2 const drop = nk_vec2(w, count * (h + nk->style.window.spacing.y) + 2 * nk->style.window.padding.y);
    if (nk_combo_begin_label(nk, text, drop)) {
        Ed_EscapePopup();
        nk_layout_row_dynamic(nk, h, 1);
        FOR_LOOP(i, count) {
            entry(i, text);
            if (nk_combo_item_label(nk, text, NK_TEXT_LEFT)) chosen = i;
        }
        nk_combo_end(nk);
    }
    return chosen;
}

/* The listed objects under the menus' choices as ButtonSize_Medium icons, cols to a line: a race's under the group
 * headings that have any, the items under none. A click on one chooses it (the terrain brush and the Doodad palette's
 * object go down), on the chosen one (or Escape) puts it down. An icon loads when it is first drawn. */
static void Ed_UnitList(uint32_t cols) {
    struct nk_context *nk = ed.nk;
    float const b = (float)ed.button, lab = (float)ed.lay[LAY_LABEL].height;
    if (Ed_FilterActive(ED_FILTER_UNIT)) {
        nk_layout_row_static(nk, b, (int)b, (int)cols);
        FOR_EACH_ARRAY(uint32_t, i, edu.listed) {
            edUnitObj_t *o = &edu.objects[*i];
            bool const chosen = edu.object == (int32_t)*i;
            if ((o->kind == W3_UK_START && edu.owner + 2 >= edu.num_owners) ||
                !Ed_FilterMatch(ED_FILTER_UNIT, o->b.text, o->b.value))
                continue;
            if (!o->b.gl && o->b.icon[0]) o->b.gl = ed.re->GetTextureGLName(ed.re->LoadTexture(o->b.icon));
            struct nk_rect const r = nk_widget_bounds(nk);
            if (Ed_PalButton(&o->b, chosen)) {
                if (chosen) edu.object = -1;
                else Ed_UnitChoose(o->b.value, edu.owner);
            }
            Ed_CreepBadge(o, r);
        }
        return;
    }
    bool const items = edu.race == RACE_ITEMS;
    FOR_LOOP(g, items ? 1 : ED_GROUPS) {
        uint32_t n = 0;
        FOR_EACH_ARRAY(uint32_t, i, edu.listed)
            n += Ed_UnitShown(&edu.objects[*i]) && (items || edu.objects[*i].group == g);
        if (!n) continue;
        if (!items) nk_layout_row_dynamic(nk, lab, 1), nk_label(nk, edu.groups[g], NK_TEXT_LEFT);
        nk_layout_row_static(nk, b, (int)b, (int)cols);
        FOR_EACH_ARRAY(uint32_t, i, edu.listed) {
            edUnitObj_t *o = &edu.objects[*i];
            bool const chosen = edu.object == (int32_t)*i;
            if (!Ed_UnitShown(o) || (!items && o->group != g)) continue;
            if (!o->b.gl && o->b.icon[0]) o->b.gl = ed.re->GetTextureGLName(ed.re->LoadTexture(o->b.icon));
            struct nk_rect const r = nk_widget_bounds(nk);
            if (Ed_PalButton(&o->b, chosen))
                edu.object = chosen ? -1 : (int32_t)*i, edd.object = -1, ed.brush.tool = -1, ed.sel.index = -1;
            Ed_CreepBadge(o, r);
        }
    }
}

/* The Unit palette in the palette window's place, at least min_w wide: the player menu, the race menu and beside it
 * Melee or Campaign, for the items the level and class menus under them, each as WorldEditLayout.txt's
 * [UnitItemPalette] sizes it (MenuRowH apart, MenuDivW between), then the list. While an object is chosen a click on
 * the map places it. TODO: World Editor 1.29.2's palette is a dialog resource of its own; the player menu's width and
 * the list are not in its data, and the neutrals' LocaleMenu (by tileset) is not built: every neutral is listed. */
void Ed_UnitPalette(float min_w) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    edLayout_t const *lay = &ed.lay[LAY_UNITS];
    edRect_t const *race = &ed.parts[PART_UP_RACE], *melee = &ed.parts[PART_UP_CAMPAIGN];
    edRect_t const *level = &ed.parts[PART_UP_LEVEL], *cls = &ed.parts[PART_UP_CLASS];
    float const b = (float)ed.button, row = (float)lay->row, menu = (float)race->h;
    float const pair = (float)(MAX(race->w + melee->w, level->w + cls->w) + lay->div);
    float const w = MAX(min_w, pair + 2 * s->padding.x + 2 * s->border);
    float const full_list = ED_UNIT_ROWS * (b + s->spacing.y) + 2 * s->group_padding.y + 2 * s->group_border;
    float const list = MAX(3 * (b + s->spacing.y), full_list - EDP_ROW_H - s->spacing.y);
    float const h = Ed_TitleH() + 2 * s->padding.y + 2 * s->border + 3 * row + EDP_ROW_H + list + 2 * s->spacing.y;
    float const inner = w - 2 * (s->padding.x + s->border + s->group_padding.x + s->group_border) - s->scrollbar_size.x;
    struct nk_rect const r = Ed_WorkspacePaletteRect(w, h);
    nk_flags const flags = NK_WINDOW_TITLE | Ed_BarFlags(); /* the dock's panel, flush, no frame of its own */
    if (nk_begin_titled(nk, "units", Ed_Text(S_PALETTE_UNITS), r, flags)) {
        nk_style_push_vec2(nk, &nk->style.window.spacing, nk_vec2((float)lay->div, row - menu));
        nk_layout_row_dynamic(nk, menu, 1);
        uint32_t const owner = Ed_Drop(Ed_OwnerText, edu.num_owners, edu.owner, w, menu);
        edu.owner = owner;
        bool const items = edu.race == RACE_ITEMS;
        nk_layout_row(nk, NK_STATIC, menu, items ? 1 : 2, (float[]){ (float)race->w, (float)melee->w });
        uint32_t const chose = Ed_Drop(Ed_RaceText, ED_RACES, edu.race, w, menu);
        if (!items) edu.melee = Ed_Drop(Ed_MeleeText, 2, edu.melee, w, menu);
        if (items) {
            nk_layout_row(nk, NK_STATIC, menu, 2, (float[]){ (float)level->w, (float)cls->w });
            edu.level = Ed_Drop(Ed_LevelText, edu.levels + 1, edu.level, w, menu);
            edu.cls = Ed_Drop(Ed_ClassText, ED_CLASSES, edu.cls, w, menu);
        } else if (Ed_CreepRace(edu.race)) { /* the creeps' level menu in the row the item menus take */
            nk_layout_row(nk, NK_STATIC, menu, 1, (float[]){ (float)level->w });
            edu.level = Ed_Drop(Ed_LevelText, edu.clevels + 1, edu.level, w, menu);
        } else nk_layout_row_dynamic(nk, menu, 1), nk_spacing(nk, 1);
        if (chose != edu.race) edu.level = edu.cls = 0; /* the items' level and the creeps' are different menus */
        edu.race = chose;
        /* The chosen object stays chosen while the menus' new choice still lists it: another player keeps the unit
         * (the owner menu put it down, and the next clicks on the map placed nothing and said nothing); another race,
         * or a neutral for the start location, has no such object and puts it down. */
        if (edu.object >= 0 && !Ed_FilterActive(ED_FILTER_UNIT) && !Ed_UnitShown(&edu.objects[edu.object])) edu.object = -1;
        nk_style_pop_vec2(nk);
        Ed_FilterBox(ED_FILTER_UNIT);
        nk_layout_row_dynamic(nk, list, 1);
        if (nk_group_begin(nk, "unitlist", NK_WINDOW_BORDER)) {
            Ed_UnitList((uint32_t)MAX(1.0f, (inner + s->spacing.x) / (b + s->spacing.x)));
            nk_group_end(nk);
        }
    }
    nk_end(nk);
}

bool Ed_UnitFixedFacing(uint32_t id) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == id) return W3_FixedFacing(o->kind);
    return false;
}
