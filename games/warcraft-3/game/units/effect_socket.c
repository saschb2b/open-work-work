/*
 * effect_socket.c - the point of a unit's model that an effect hangs on, as the data or a script names it, and the unit
 * that wears the effect (#3133, #3134, #3135).
 *
 * 1.29.2 reads a name word by word and knows 27 words by their first four letters (common/attach_words.h), in lower case
 * only. The data parts its words with commas and takes an unknown one for "origin". A script's words are parted by
 * blanks alone: its "hand,left" is the one word "hand", while "hand left" and "left hand" both ask for the left one. The
 * unit's type adds its Attachmentlinkprops, "alternate" for Metamorphosis and other second forms. The game's renderer
 * finds the point (renderer/r_socket.c), as this module reads no attachment points of models.
 * (tools/parity/probes/input-effect-points.j, input-effect-words.j; Warcraft III.exe 0x489320, 0x4ac720)
 */
#include "g_local.h"
#include "units/effect_draw.h"
#include "games/warcraft-3/common/attach_words.h"

#define SOCKET_NAME 64 // bytes; the words of an asked name for the renderer, which takes at most eight

/* Adds the words of name, parted by any of ends, to out in the spelling of the models' own points. */
static void socket_add(char out[SOCKET_NAME], cstring_t name, cstring_t ends, cstring_t unknown) {
    size_t used = strlen(out);
    for (name += strspn(name, ends); *name; name += strcspn(name, ends), name += strspn(name, ends)) {
        int const word = WC3_AttachWord(name, false);
        cstring_t const text = word < 0 ? unknown : wc3_attach_words[word];
        if (used + strlen(text) + 2 > SOCKET_NAME) return;
        if (used) out[used++] = ' ';
        out[used] = (char)toupper((unsigned char)*text);
        strlcpy(out + used + 1, text + 1, SOCKET_NAME - used - 1);
        used += strlen(text);
    }
}

/* Writes the name that the renderer looks for on a unit of the profile's type (NULL for one without). Returns its words,
 * "" when a script names no point.
 * Fix (#3368): art whose data names no point, such as a net and the glow of a healed unit, stood at the unit's own place.
 * 1.29.2 has it on the first point of the model's file: the left foot of a Footman, the Origin Ref of a Knight. */
static cstring_t socket_ask(char ask[SOCKET_NAME + 1], cstring_t name, effectSocket_t kind, UnitProfile_t const *profile) {
    bool const script = kind == SOCKET_SCRIPT;
    string_t const words = ask + (kind == SOCKET_DATA_ONE);
    memset(ask, 0, SOCKET_NAME + 1);
    if (words > ask) *ask = WC3_ATTACH_EXACT;
    socket_add(words, name, script ? " " : ", ", script ? WC3_ATTACH_UNKNOWN : "origin");
    if (*words && profile && profile->attachmentLinkProps)
        socket_add(words, profile->attachmentLinkProps, ", ", WC3_ATTACH_UNKNOWN);
    if (!*words && !script) *words = WC3_ATTACH_FIRST;
    return words;
}

/* A point's name reached all players with the first art that hung on it, which told that somebody somewhere cast such a
 * spell (#2207). Named here once for each kind of unit that may wear the art: most add no words of their own. */
void G_NameSocket(cstring_t name, effectSocket_t kind) {
    char ask[SOCKET_NAME + 1];
    if (!*socket_ask(ask, name, kind, NULL)) return;
    G_NameConfigstring(ask);
    FOR_LOOP(i, g_UnitProfileCount) {
        if (!g_UnitProfile[i].attachmentLinkProps) continue;
        socket_ask(ask, name, kind, g_UnitProfile + i);
        G_NameConfigstring(ask);
    }
}

/* Fix (#3134): "origin" named no point, so art there stood at the unit's own place. Flyers and many buildings have their
 * Origin Ref elsewhere: a Zeppelin's is 73 below, a Lumber Mill's 45 above. */
void G_HangEffect(edict_t *effect, cstring_t name, effectSocket_t kind) {
    char ask[SOCKET_NAME + 1];
    edict_t const *unit = effect->goalentity;
    if (!name || !(unit->svflags & SVF_MONSTER)) return;
    cstring_t const words = socket_ask(ask, name, kind, unit->data.UnitProfile);
    if (!*words) return;
    effect->s.flags |= EF_NAMED_ATTACHMENT;
    effect->s.hover_value = unit->s.number + 1;
    effect->s.name = G_NameConfigstring(ask);
    /* Art over the head sat at the unit's radius x 2.5, too high on short models and inside tall ones (issue #605). It
     * keeps that height for a viewer who has the art but not the unit in the scene. */
    if (strncmp(words, "Overhead", 8) || effect->wait != 0.0f) return;
    effect->wait = unit->s.radius * 2.5f;
    effect->s.origin.z += effect->wait;
}

/* goalentity is the unit of living art, which auras, buffs and sleep look for. While its Death plays after DestroyEffect
 * or the end of a buff no search may take it for living art, and the snapshot fields of its point tell the unit. */
edict_t *G_EffectWearer(edict_t const *effect) {
    uint32_t const number = effect->s.hover_value - 1;
    if (effect->goalentity || !(effect->s.flags & EF_NAMED_ATTACHMENT) || number >= (uint32_t)globals.num_edicts)
        return effect->goalentity;
    edict_t *unit = g_edicts + number;
    return unit->inuse && unit->spawn_time == effect->damage ? unit : NULL;
}
