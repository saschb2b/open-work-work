/*
 * ed_scen_tech.c - the Scenario dialog's Techtree, Abilities and Upgrades pages (ed_scen.c, docs/editor.md#scenario):
 * which units, buildings, heroes, items and abilities the chosen players may not have (war3map.w3i's tech list) and
 * which upgrade levels are unavailable or researched for them (its upgrade list). [SD_Techtree] places Techtree and
 * Abilities, [SD_Upgrades] Upgrades. Techtree lists the Unit palette's objects of the map's edition (ed_unit.c),
 * Abilities AbilityData.slk's abilities useInEditor marks, Upgrades UpgradeData.slk's upgrades, by race.
 */
#include "ed_scen.h"
#include "common/mapinfo.h"
#include <limits.h>

#define ED_SC_LEVEL 160  // bytes; an upgrade level's name as its row shows it
#define ED_SC_ROWS 4096  // rows a Techtree or Abilities list holds: 1.29.2's tables list about 900 units and items and
                         // 700 abilities in all, a list one race and type of them; more are left out

/* Techtree's type menu entries by the Unit palette's groups; items are the last entry. */
static uint32_t const ed_sc_types[ED_GROUPS] = {
    [GROUP_UNITS] = 0,
    [GROUP_HEROES] = 1,
    [GROUP_BUILDINGS] = 2,
    [GROUP_SPECIAL] = 3,
};

/* The map's players as a mask: tech and upgrade entries that hold none of them are dropped. */
static uint32_t Ed_SCMapPlayers(w3iFile_t const *w) {
    uint32_t mask = 0;
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) mask |= 1u << p->number;
    return mask;
}

/* Whether war3map.w3i makes id unavailable to any of the players. */
static bool Ed_SCTechOff(w3iFile_t const *w, uint32_t id, uint32_t players) {
    FOR_EACH_ARRAY(w3iTech_t, t, w->techs) if (t->id == id && t->players & players) return true;
    return false;
}

/* id unavailable to the players (off) or available again: their bits join or leave its entry, an entry holding none
 * of the map's players goes. */
static void Ed_SCSetTech(w3iFile_t *w, uint32_t id, uint32_t players, bool off) {
    uint32_t const mask = Ed_SCMapPlayers(w);
    uint32_t n = 0;
    bool found = false;
    FOR_LOOP(i, ARRAY_COUNT(w->techs)) {
        w3iTech_t t = w->techs[i];
        if (t.id == id) t.players = off ? t.players | players : t.players & ~players, found = true;
        if (t.players & mask) w->techs[n++] = t;
    }
    ARRAY_COUNT(w->techs) = n;
    w3iTech_t *more = !found && off ? realloc(w->techs, (n + 1) * sizeof(*more)) : NULL;
    if (more) w->techs = more, more[ARRAY_COUNT(w->techs)++] = (w3iTech_t){ players, id };
    else if (!found && off) Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the tech tree");
    w->hasTech = true;
}

/* The availability war3map.w3i gives an upgrade level for the first of the players that has an entry; available
 * (war3map.w3i's default) without one. */
static uint32_t Ed_SCUpgrade(w3iFile_t const *w, uint32_t id, uint32_t level, uint32_t players) {
    FOR_EACH_ARRAY(w3iUpgrade_t, u, w->upgrades)
        if (u->id == id && u->level == level && u->players & players) return u->avail;
    return upgrade_available;
}

/* An upgrade level's availability for the players: their bits leave its entries, an entry holding none of the map's
 * players goes, and unless it is available (the default) they join the entry of that availability, a new one at the
 * end when there is none. */
static void Ed_SCSetUpgrade(w3iFile_t *w, uint32_t id, uint32_t level, uint32_t players, uint32_t avail) {
    uint32_t const mask = Ed_SCMapPlayers(w);
    uint32_t n = 0;
    bool found = avail == upgrade_available;
    FOR_LOOP(i, ARRAY_COUNT(w->upgrades)) {
        w3iUpgrade_t u = w->upgrades[i];
        bool const same = u.id == id && u.level == level;
        if (same) u.players = !found && u.avail == avail ? (found = true, u.players | players) : u.players & ~players;
        if (u.players & mask) w->upgrades[n++] = u;
    }
    ARRAY_COUNT(w->upgrades) = n;
    w3iUpgrade_t *more = !found ? realloc(w->upgrades, (n + 1) * sizeof(*more)) : NULL;
    if (more) w->upgrades = more, more[ARRAY_COUNT(w->upgrades)++] = (w3iUpgrade_t){ players, id, level, avail };
    else if (!found) Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the upgrades");
    w->hasUpg = true;
}

/* The players list (the chosen ones selected; a click adds or takes one) and Select All Players. */
static void Ed_SCPlayers(w3iFile_t const *w, edScenPart_t label, edScenPart_t list, edScenPart_t all, bool can) {
    Ed_SCLabel(Ed_SC(label), eds.text[C_PLAYERS]);
    Ed_Put(Ed_SC(list).x, Ed_SC(list).y, Ed_SC(list).w, Ed_SC(list).h);
    if (!can) Ed_Grey(true);
    if (nk_group_begin(ed.nk, "techplayers", NK_WINDOW_BORDER)) {
        nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) {
            uint32_t const bit = 1u << p->number;
            if (p->number >= MAP_WIDE_PLAYER_SLOTS) continue;
            bool const on = ed_sc.players & bit;
            if (nk_select_label(ed.nk, Ed_SCRow(ed_sc.names[p->number]), NK_TEXT_LEFT, on) != on && can)
                ed_sc.players ^= bit;
        }
        nk_group_end(ed.nk);
    }
    if (!can) Ed_Grey(false);
    if (Ed_SCButton(Ed_SC(all), eds.text[C_SELECTALL], can)) ed_sc.players = Ed_SCMapPlayers(w);
}

/* A row's icon at r, loaded the first time a row shows it. */
static void Ed_SCIcon(edButton_t *b, struct nk_rect r) {
    if (!b->gl && b->icon[0]) b->gl = ed.re->GetTextureGLName(ed.re->LoadTexture(b->icon));
    Ed_Put(r.x, r.y, r.w, r.h);
    nk_image(ed.nk, nk_image_id((int)b->gl));
}

/* Techtree's objects as its menus choose them: the Unit palette's of the map's edition but the start location, by race
 * (the Neutral entry every neutral and the Naga), type and Melee or Campaign; items by type alone. */
static uint32_t Ed_SCObjects(edButton_t **rows, uint32_t max) {
    uint32_t n = 0;
    FOR_EACH_ARRAY(uint32_t, i, edu.listed) {
        edUnitObj_t *o = &edu.objects[*i];
        bool const item = o->kind == W3_UK_ITEM;
        uint32_t const race = o->race < RACE_HOSTILE ? (uint32_t)o->race : ED_SCEN_RACES - 1;
        if (o->kind == W3_UK_START || n == max) continue;
        if (item ? ed_sc.type == ED_TECH_TYPES - 1
                 : ed_sc.type == ed_sc_types[o->group] && race == ed_sc.race && o->campaign == (ed_sc.campaign == 1))
            rows[n++] = &o->b;
    }
    return n;
}

/* Abilities' as its menus choose them: AbilityData.slk's that useInEditor marks, of the map's edition, by race and
 * type. TODO: World Editor's third menu (all, standard, the map's own abilities of war3map.w3a) is left out; the map's
 * own abilities are not listed. */
static uint32_t Ed_SCAbilities(edButton_t **rows, uint32_t max, bool tft) {
    uint32_t n = 0;
    FOR_EACH_ARRAY(edTechRow_t, a, eds.abilities)
        if (n < max && a->shown && (tft || !a->tft) && a->race == ed_sc.race && a->type == ed_sc.type) rows[n++] = &a->b;
    return n;
}

/* Techtree or Abilities: the custom flag (turning it off makes every object of the page available again; TODO: World
 * Editor asks first, WESTRING_WARNING_REVERTINGTECHTREE), the players, the menus, and a row per object: its icon,
 * name and whether the chosen players may have it. */
void Ed_PageTech(w3iFile_t *w, bool abil) {
    cstring_t races[ED_SCEN_RACES], types[ED_TECH_TYPES], camp[2] = { eds.text[C_MELEE], eds.text[C_CAMPAIGN] };
    uint32_t const flag = abil ? use_custom_abilities : use_custom_techtree, ntypes = abil ? ED_ABIL_TYPES : ED_TECH_TYPES;
    struct nk_rect const img = Ed_SC(SC_TT_IMAGE), nm = Ed_SC(SC_TT_NAME), chk = Ed_SC(SC_TT_CHECK);
    float const lh = Ed_SCV(SCV_TT_LINE_H);
    if (Ed_SCCheck(Ed_SC(SC_TT_CUSTOM), eds.text[abil ? C_CUSTOMABILITIES : C_CUSTOMTECHTREE], &w->flags, flag, true) &&
        !(w->flags & flag)) {
        FOR_LOOP(i, ARRAY_COUNT(w->techs)) if (Ed_IsAbility(w->techs[i].id) == abil) w->techs[i].players = 0;
        Ed_SCSetTech(w, 0, 0, false); /* id 0 is no object's: this drops the entries emptied above */
    }
    bool const on = w->flags & flag;
    FOR_LOOP(i, ED_SCEN_RACES) races[i] = eds.text[C_RACE_HUMAN + i];
    FOR_LOOP(i, ntypes) types[i] = eds.text[(abil ? C_ABIL_UNIT : C_TECH_UNIT) + i];
    ed_sc.type = MIN(ed_sc.type, ntypes - 1);
    Ed_SCPlayers(w, SC_TT_LABEL, SC_TT_LIST, SC_TT_ALL, on);
    Ed_SCLabel(Ed_SC(SC_TT_RACE_LABEL), eds.text[C_TECHRACE]);
    int32_t hit = Ed_SCMenu(Ed_SC(SC_TT_RACE), races, ED_SCEN_RACES, ed_sc.race, on);
    if (hit >= 0) ed_sc.race = (uint32_t)hit;
    Ed_SCLabel(Ed_SC(SC_TT_TYPE_LABEL), eds.text[C_TECHTYPE]);
    if ((hit = Ed_SCMenu(Ed_SC(SC_TT_TYPE), types, ntypes, ed_sc.type, on)) >= 0) ed_sc.type = (uint32_t)hit;
    if (!abil && (hit = Ed_SCMenu(Ed_SC(SC_TT_CAMPAIGN), camp, 2, ed_sc.campaign, on)) >= 0) ed_sc.campaign = (uint32_t)hit;
    Ed_SCLabel(Ed_SC(SC_TT_NAME_LABEL), eds.text[abil ? C_ABILNAME : C_TECHNAME]);
    Ed_SCLabel(Ed_SC(SC_TT_AVAIL_LABEL), eds.text[C_AVAILABLE]);
    static edButton_t *rows[ED_SC_ROWS];
    uint32_t const n = abil ? Ed_SCAbilities(rows, ED_SC_ROWS, w->format >= 25) : Ed_SCObjects(rows, ED_SC_ROWS);
    Ed_Put(Ed_SC(SC_TT_GROUP).x, Ed_SC(SC_TT_GROUP).y, Ed_SC(SC_TT_GROUP).w, Ed_SC(SC_TT_GROUP).h);
    if (!nk_group_begin(ed.nk, "techlist", NK_WINDOW_BORDER)) return;
    nk_layout_space_begin(ed.nk, NK_STATIC, MAX(1, n) * lh, INT_MAX);
    FOR_LOOP(i, n) {
        float const y = (float)i * lh;
        uint32_t avail = !Ed_SCTechOff(w, rows[i]->value, ed_sc.players);
        Ed_SCIcon(rows[i], nk_rect(img.x, y + img.y, img.w, img.h));
        Ed_SCLabel(nk_rect(nm.x, y + nm.y, nm.w, nm.h), rows[i]->text);
        if (Ed_SCCheck(nk_rect(chk.x, y + chk.y, 0, 0), "", &avail, 1, on && ed_sc.players))
            Ed_SCSetTech(w, rows[i]->value, ed_sc.players, !avail);
    }
    nk_layout_space_end(ed.nk);
    nk_group_end(ed.nk);
}

/* An upgrade level's name: the level-th of the profile's names, else the last (TODO: whether World Editor numbers the
 * levels a profile does not name is not compared). */
static void Ed_SCLevelName(char const *names, uint32_t level, char *out) {
    char const *at = names;
    for (uint32_t l = 0; l < level && strchr(at, ','); l++) at = strchr(at, ',') + 1;
    snprintf(out, ED_SC_LEVEL, "%.*s", (int)strcspn(at, ","), at);
}

/* Upgrades: the custom flag (turning it off makes every level available again), the players, the race, and a row per
 * level of each upgrade of the race and the map's edition, LevelIndent further in a level: its icon, name and its
 * availability for the chosen players. */
void Ed_PageUpgrades(w3iFile_t *w) {
    cstring_t races[ED_SCEN_RACES];
    cstring_t const states[ED_UPGRADE_STATES] = { eds.text[C_UP_UNAVAILABLE], eds.text[C_UP_AVAILABLE],
                                                  eds.text[C_UP_RESEARCHED] };
    struct nk_rect const img = Ed_SC(SC_UP_IMAGE), nm = Ed_SC(SC_UP_NAME), menu = Ed_SC(SC_UP_MENU);
    float const lh = Ed_SCV(SCV_UP_LINE_H), indent = Ed_SCV(SCV_UP_INDENT);
    if (Ed_SCCheck(Ed_SC(SC_UP_CUSTOM), eds.text[C_CUSTOMUPGRADES], &w->flags, use_custom_upgrades, true) &&
        !(w->flags & use_custom_upgrades))
        ARRAY_COUNT(w->upgrades) = 0;
    bool const on = w->flags & use_custom_upgrades, tft = w->format >= 25;
    FOR_LOOP(i, ED_SCEN_RACES) races[i] = eds.text[C_RACE_HUMAN + i];
    Ed_SCPlayers(w, SC_UP_LABEL, SC_UP_LIST, SC_UP_ALL, on);
    Ed_SCLabel(Ed_SC(SC_UP_RACE_LABEL), eds.text[C_UPGRADESRACE]);
    int32_t const race = Ed_SCMenu(Ed_SC(SC_UP_RACE), races, ED_SCEN_RACES, ed_sc.race, on);
    if (race >= 0) ed_sc.race = (uint32_t)race;
    uint32_t rows = 0;
    FOR_EACH_ARRAY(edTechRow_t, u, eds.upgrades) rows += u->shown && (tft || !u->tft) && u->race == ed_sc.race ? u->levels : 0;
    Ed_Put(Ed_SC(SC_UP_GROUP).x, Ed_SC(SC_UP_GROUP).y, Ed_SC(SC_UP_GROUP).w, Ed_SC(SC_UP_GROUP).h);
    if (!nk_group_begin(ed.nk, "upgradelist", NK_WINDOW_BORDER)) return;
    nk_layout_space_begin(ed.nk, NK_STATIC, MAX(1, rows) * lh, INT_MAX);
    uint32_t row = 0;
    FOR_EACH_ARRAY(edTechRow_t, u, eds.upgrades) {
        if (!u->shown || (!tft && u->tft) || u->race != ed_sc.race) continue;
        FOR_LOOP(l, u->levels) {
            char name[ED_SC_LEVEL];
            float const y = (float)row++ * lh, in = (float)l * indent;
            Ed_SCLevelName(u->names, l, name);
            Ed_SCIcon(&u->b, nk_rect(img.x + in, y + img.y, img.w, img.h));
            Ed_SCLabel(nk_rect(nm.x + in, y + nm.y, nm.w - in, nm.h), name);
            uint32_t const cur = MIN(Ed_SCUpgrade(w, u->b.value, l, ed_sc.players), ED_UPGRADE_STATES - 1);
            int32_t const hit = Ed_SCMenu(nk_rect(menu.x, y + menu.y, menu.w, menu.h), states, ED_UPGRADE_STATES, cur,
                                          on && ed_sc.players);
            if (hit >= 0 && (uint32_t)hit != cur) Ed_SCSetUpgrade(w, u->b.value, l, ed_sc.players, (uint32_t)hit);
        }
    }
    nk_layout_space_end(ed.nk);
    nk_group_end(ed.nk);
}
