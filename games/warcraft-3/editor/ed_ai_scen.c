/*
 * ed_ai_scen.c - players and map description for the AI bridge (ed_ai.h, docs/editor/ai-players.md): ed_player turns
 * a player slot on or off and sets its controller, race and name, as the Scenario dialog's Players page does
 * (ed_scen.c), and ed_mapinfo sets Map Properties' name, author, description and suggested players. Each is one
 * undoable edit of the dialogs' kind (CMD_PROPS through Ed_WorkOpen and Ed_WorkOK), so war3map.j's World Editor parts
 * follow and the melee rule judges the map again.
 */
#include "ed_ai.h"
#include "ed_props.h"
#include "ed_scen.h"
#include "games/warcraft-3/common/w3_scenario.h"

#define ED_AI_TEXT 2048 // bytes; ed_mapinfo's text, Map Properties' field buffer (ed_props.c's ED_PROPS_TEXT)
#define ED_AI_INFOS (sizeof(ed_ai_infos) / sizeof(*ed_ai_infos)) // ed_mapinfo's fields

/* ed_player's controller words, war3map.w3i's player types 1 to 4, and none (the slot taken out). */
static cstring_t const ed_ai_controls[] = { "user", "computer", "neutral", "rescuable", "none" };
/* ed_player's race words, war3map.w3i's races 0 to 4 (the Players page's menu). */
static cstring_t const ed_ai_races[] = { "selectable", "human", "orc", "undead", "nightelf" };

/* The Map Properties texts ed_mapinfo sets, by name. */
static struct { cstring_t name; size_t at; } const ed_ai_infos[] = {
    { "name", offsetof(w3iFile_t, name) },
    { "author", offsetof(w3iFile_t, author) },
    { "desc", offsetof(w3iFile_t, desc) },
    { "players", offsetof(w3iFile_t, players) },
};

wtsFile_t const *Ed_AIWts(void) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.wts");
    return f ? f->data : NULL;
}

static int32_t Ed_AIWord(cstring_t word, cstring_t const *words, uint32_t count) {
    FOR_LOOP(i, count) if (!strcasecmp(word, words[i])) return (int32_t)i;
    return -1;
}

static w3iPlayer_t *Ed_AIPlayer(w3iFile_t *w, uint32_t number) {
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) if (p->number == number) return p;
    return NULL;
}

/* argv[from..] joined by single spaces into out: a name or a description may be quoted whole or given as words. */
static void Ed_AIRest(uint32_t from, char *out, size_t size) {
    size_t n = 0;
    out[0] = '\0';
    for (uint32_t i = from; i < (uint32_t)ed.ei.Argc() && n < size; i++)
        n += (size_t)snprintf(out + n, size - n, "%s%s", i > from ? " " : "", ed.ei.Argv(i));
}

/* One player line: number, controller, race, name and start, as ed_info lists them too. */
static void Ed_AIPlayerReply(cstring_t what, w3iFile_t const *w, wtsFile_t const *wts, uint32_t number) {
    w3iPlayer_t const *p = Ed_AIPlayer((w3iFile_t *)w, number);
    if (!p) return Ed_Reply("%s %u control=none", what, number);
    Ed_Reply("%s %u control=%s race=%s name=\"%s\" start=%g,%g", what, number,
             p->type >= 1 && p->type <= 4 ? ed_ai_controls[p->type - 1] : "?", p->race < 5 ? ed_ai_races[p->race] : "?",
             W3_TextOf(wts, p->name), p->start[0], p->start[1]);
}

/* ed_player <number> <user|computer|neutral|rescuable|none> [race] [name...]: the Players page's row for a slot. An
 * empty slot given a controller becomes a player (Human unless a race is given, named "<WESTRING_PLAYER> n" unless a
 * name is) with a start location placed beside the others (W3_AddPlayer, as the page's controller menu); none takes
 * the player and its start locations out. Numbers count from 0, as ed_spawn's owner. */
static void Ed_Player_f(void) {
    int32_t num = 0, ctl = -1, race = -1;
    int const argc = ed.ei.Argc();
    char name[ED_MAX_STRING];
    edCopies_t work;
    if (!Ed_AINeedMap("ed_player")) return;
    if (!ed.doc.w3i) return Ed_ReplyError("ed_player: %s keeps war3map.w3i as read", ed.doc.path);
    if (argc < 3 || !Ed_AIInt(ed.ei.Argv(1), &num) || (ctl = Ed_AIWord(ed.ei.Argv(2), ed_ai_controls, ED_CONTROLS)) < 0 ||
        (argc > 3 && (race = Ed_AIWord(ed.ei.Argv(3), ed_ai_races, ED_PLAYER_RACES)) < 0))
        return Ed_ReplyError("usage: ed_player <number> <user|computer|neutral|rescuable|none> [selectable|human|orc|undead|nightelf] [name]");
    if (num < 0 || (uint32_t)num >= MIN(W3_NeutralSlot(ed.doc.w3i), MAP_WIDE_PLAYER_SLOTS))
        return Ed_ReplyError("ed_player: the map has no player slot %d", num);
    if (!Ed_WorkOpen(&work)) return Ed_ReplyError("ed_player: %s", ed.status);
    w3iFile_t *w = work.w3i;
    w3iPlayer_t *p = Ed_AIPlayer(w, (uint32_t)num);
    bool ok = true;
    if (ctl == ED_CONTROLS - 1) ok = !p || W3_RemovePlayer(w, work.units, (uint32_t)num);
    else if (p) p->type = (uint32_t)ctl + 1;
    else {
        w3UnitSite_t site = { .w3e = ed.doc.w3e, .subver = work.units ? work.units->subver : 0 };
        bool const sited = W3_UnitSiteOf(&edu.tables, W3_START_LOCATION, &site);
        if (!sited) fprintf(stderr, "editor: the unit tables lack the start location; player %d gets none\n", num);
        w3NewPlayer_t const n = { (uint32_t)num, (uint32_t)ctl + 1, race < 0 ? 1 : (uint32_t)race, eds.text[C_PLAYER], sited ? &site : NULL };
        ok = W3_AddPlayer(w, work.wts, work.units, &n);
    }
    if (ok && (p = Ed_AIPlayer(w, (uint32_t)num)) != NULL) {
        if (race >= 0) p->race = (uint32_t)race;
        Ed_AIRest(4, name, sizeof(name));
        if (*name) ok = W3_SetText(&p->name, work.wts, name);
    }
    if (!ok) return Ed_WorkClose(&work), Ed_ReplyError("ed_player: player %d was not changed", num);
    if (!Ed_WorkOK(&work, S_SCENARIOPROPS)) return Ed_WorkClose(&work), Ed_ReplyError("ed_player: %s", ed.status);
    Ed_AIPlayerReply("player", ed.doc.w3i, Ed_AIWts(), (uint32_t)num);
}

/* ed_mapinfo [<name|author|desc|players> <text...>]: Map Properties' Description page, one field, as its OK makes it
 * (a war3map.wts entry; war3map.j's header names the map and author). Without arguments: the four as they are. */
static void Ed_MapInfo_f(void) {
    int const argc = ed.ei.Argc();
    char text[ED_AI_TEXT];
    edCopies_t work;
    int32_t f = -1;
    if (!Ed_AINeedMap("ed_mapinfo")) return;
    if (!ed.doc.w3i) return Ed_ReplyError("ed_mapinfo: %s keeps war3map.w3i as read", ed.doc.path);
    FOR_LOOP(i, ED_AI_INFOS) if (argc >= 2 && !strcasecmp(ed.ei.Argv(1), ed_ai_infos[i].name)) f = (int32_t)i;
    if (argc == 1) {
        FOR_LOOP(i, ED_AI_INFOS)
            Ed_Reply("mapinfo %s=\"%s\"", ed_ai_infos[i].name, W3_TextOf(Ed_AIWts(), *(char **)((uint8_t *)ed.doc.w3i + ed_ai_infos[i].at)));
        return;
    }
    if (f < 0 || argc < 3) return Ed_ReplyError("usage: ed_mapinfo [<name|author|desc|players> <text>]");
    Ed_AIRest(2, text, sizeof(text));
    if (!Ed_WorkOpen(&work)) return Ed_ReplyError("ed_mapinfo: %s", ed.status);
    if (!W3_SetText((char **)((uint8_t *)work.w3i + ed_ai_infos[f].at), work.wts, text))
        return Ed_WorkClose(&work), Ed_ReplyError("ed_mapinfo: out of memory");
    if (!Ed_WorkOK(&work, S_MAPPROPS)) return Ed_WorkClose(&work), Ed_ReplyError("ed_mapinfo: %s", ed.status);
    Ed_Reply("mapinfo %s=\"%s\"", ed_ai_infos[f].name, W3_TextOf(Ed_AIWts(), *(char **)((uint8_t *)ed.doc.w3i + ed_ai_infos[f].at)));
}

static struct { cstring_t name; void (*func)(void); } const ed_ai_scen_cmds[] = {
    { "ed_player", Ed_Player_f },
    { "ed_mapinfo", Ed_MapInfo_f },
};

void Ed_AIScenInit(void) {
    FOR_LOOP(i, sizeof(ed_ai_scen_cmds) / sizeof(*ed_ai_scen_cmds)) ed.ei.AddCommand(ed_ai_scen_cmds[i].name, ed_ai_scen_cmds[i].func);
}

void Ed_AIScenShutdown(void) {
    FOR_LOOP(i, sizeof(ed_ai_scen_cmds) / sizeof(*ed_ai_scen_cmds)) ed.ei.RemoveCommand(ed_ai_scen_cmds[i].name);
}
