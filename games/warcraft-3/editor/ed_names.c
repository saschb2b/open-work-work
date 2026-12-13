/*
 * ed_names.c - an owner's name, badge and colour, a type's palette object, and the Inspector's few strings
 * (ed_names.h). One answer for every panel: the gold mine of Neutral Passive was "15" in the Inspector, "U16" in the
 * Outliner and "Neutral Passive" in the properties dialog.
 */
#include "ed_names.h"
#include "editor/edp.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define ED_NEUTRALS 4 // players from W3_NeutralSlot on: Neutral Hostile, Victim, Extra and Passive

static cstring_t const ed_name_keys[EN_COUNT] = {
    [EN_HOSTILE] = "WESTRING_PLAYER_NA",
    [EN_VICTIM] = "WESTRING_PLAYER_NV",
    [EN_EXTRA] = "WESTRING_PLAYER_NE",
    [EN_PASSIVE] = "WESTRING_PLAYER_NP",
    [EN_DEFAULT] = "WESTRING_EAX_DEFAULT", /* "Default": World Editor names no default of a placed unit's field */
    [EN_EDIT] = "WESTRING_UE_EDITITEM",    /* "&Edit %s" */
    [EN_RANDITEM] = "WESTRING_RANDOM_ITEM",
};

static char ed_name_text[EN_COUNT][ED_MAX_STRING];

void Ed_LoadNames(stbIniCache_t const *strings) {
    FOR_LOOP(i, EN_COUNT) Ed_Resolve(strings, ed_name_keys[i], ed_name_text[i]);
}

cstring_t Ed_NameText(edNameText_t text) { return ed_name_text[text]; }

/* The owner of a player number as the properties dialog names it: the Unit palette's owner (the map's players,
 * Neutral Hostile, Neutral Passive), else a neutral by its place from W3_NeutralSlot, else World Editor's name of a
 * player the map does not list (its key where the strings lack it, as the Unit palette shows one), else the number
 * itself: past every slot no name exists. */
cstring_t Ed_OwnerName(uint32_t player, char out[ED_MAX_STRING]) {
    uint32_t const neutral = W3_NeutralSlot(ed.doc.w3i);
    FOR_LOOP(i, edu.num_owners)
        if (edu.owners[i].value == player) return snprintf(out, ED_MAX_STRING, "%s", edu.owners[i].text), out;
    if (player >= neutral && player - neutral < ED_NEUTRALS)
        snprintf(out, ED_MAX_STRING, "%s", ed_name_text[EN_HOSTILE + player - neutral]);
    else if (player < MAP_WIDE_PLAYER_SLOTS && edu.players[player][0])
        snprintf(out, ED_MAX_STRING, "%s", edu.players[player]);
    else if (player < MAP_WIDE_PLAYER_SLOTS) snprintf(out, ED_MAX_STRING, "WESTRING_PLAYER_%02u", player);
    else snprintf(out, ED_MAX_STRING, "%u", player);
    return out;
}

/* One character of a name onto a badge: a whole UTF-8 sequence, an ASCII letter in upper case; the badge keeps its
 * end. *s moves past it. */
static size_t Ed_TagChar(cstring_t *s, char tag[ED_TAG], size_t n) {
    size_t len = 1;
    while ((*s)[len] && ((unsigned char)(*s)[len] & 0xC0) == 0x80) len++;
    if (!**s || n + len >= ED_TAG) return n;
    FOR_LOOP(i, len) tag[n + i] = (char)toupper((unsigned char)(*s)[i]);
    *s += len;
    return n + len;
}

/* An owner's badge from its name: the first letter of the first word and the number the second word begins with, else
 * the second word's first letter ("Player 1 (Red)" P1, "Neutral Passive" NP, "Joueur 12 (Brun)" J12); a name of one
 * word gives its first two letters, a number itself. */
void Ed_OwnerTag(uint32_t player, char tag[ED_TAG]) {
    char name[ED_MAX_STRING];
    cstring_t s = Ed_OwnerName(player, name), next = strchr(s, ' ');
    size_t n = 0;
    while (next && *next == ' ') next++;
    if (isdigit((unsigned char)*s)) next = s;
    else n = Ed_TagChar(&s, tag, n);
    if (!next || !*next) next = s;
    if (isdigit((unsigned char)*next)) while (isdigit((unsigned char)*next) && n + 1 < ED_TAG) tag[n++] = *next++;
    else n = Ed_TagChar(&next, tag, n);
    tag[n] = '\0';
}

/* A player's colour in the palette the player chose (re.TeamColor, as the Scenario dialog's boxes); the neutrals,
 * whom the game draws black, take the theme's muted text so their badge stays readable on a dark panel. */
struct nk_color Ed_OwnerColor(uint32_t player) {
    if (player >= W3_NeutralSlot(ed.doc.w3i)) return Edp_Theme()->text_muted;
    color32_t const c = ed.re->TeamColor(player);
    return nk_rgb(c.r, c.g, c.b);
}

edUnitObj_t *Ed_UnitObjOf(uint32_t id) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == id) return o;
    return NULL;
}

edObject_t const *Ed_DoodadObjOf(uint32_t id) {
    FOR_EACH_ARRAY(edObject_t, o, edd.objects) if (o->row->id == id) return o;
    return NULL;
}
