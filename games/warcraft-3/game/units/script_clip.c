/*
 * script_clip.c - the clips a map's script gives its units (SetUnitAnimation and its siblings), as 1.29.2 plays them
 * (#3206, docs/games/warcraft-3/unit-animation-properties.md#clips-from-a-script).
 *
 * The clip is chosen by the script's words and the Required Animation Names the unit's type is authored with. Tags added
 * since, by the script or an ability, do not count: a burrowed Crypt Fiend told to "stand" stands above the ground. The
 * clip then stays until something else needs the unit's body: a looping one goes on, a one-shot one holds its last frame.
 * The unit's own state comes back with its next move or the next change of its tags.
 *
 * Only a unit that stands keeps such a clip (UNIT_FLAG_SCRIPT_CLIP, saved), and so does a building under construction. A
 * unit that works or fights shows it until its move ends, and one that walks does not take it. A pause or a stun makes
 * a walking, fighting or working unit a standing one.
 */
#include "g_local.h"
#include "skills/s_skills.h"
#include "units/script_clip.h"

#define CLIP_QUEUE_SIZE 256  // bytes; every name a unit has queued, as text. Maps queue one or two
#define CLIP_QUEUE_BREAK '\n' // parts the names of a queue; no clip's name holds one

/* The idle and the ready stand, and Hold Position's two. An ability's own stand has its procedure and is not replaced. */
static bool clip_stands(umove_t const *move) {
    return move && !move->proc && move->endfunc == unit_stand && !strncasecmp(move->animation, "stand", 5);
}

static bool clip_stopped(edict_t const *unit) {
    return G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) || unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED);
}

/* Whether the unit stands, so that a script's clip stays on it. */
static bool clip_stays(edict_t const *unit) {
    umove_t const *move = unit->currentmove;
    return !M_IsDead(unit) && (clip_stands(move) || G_GetConstruction(unit) || (move && move->travel && clip_stopped(unit)));
}

/* Whether a script's clip outlives a change of moves: stop, hold position and the end of a fight keep it. */
bool G_KeepsScriptClip(edict_t const *unit, umove_t const *next) {
    return G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_CLIP) && clip_stands(unit->currentmove) && clip_stands(next);
}

/* A paused or stunned unit stands and goes on moving in place, also one that was stopped on its way or at its work; its
 * walk comes back with its next step. Ours froze them all in the pose they had. Returns whether its clip advances. */
bool G_StoppedUnitStands(edict_t *unit) {
    if (!M_IsDead(unit)) S_WorkStartsOver(unit);
    if (!clip_stays(unit)) return false;
    if (unit->currentmove->travel && !G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_CLIP) && !G_AnimationHasPrimary(unit->animation, "stand"))
        G_SetUnitAnimation(unit, "stand");
    return true;
}

/* The first of the clips a script's words stand for. */
static animation_t const *clip_named(edict_t const *unit, cstring_t name) {
    cstring_t const authored = unit->data.UnitProfile ? unit->data.UnitProfile->animProps : NULL;
    return G_ScriptAnimation(unit->s.model, name, authored);
}

/* A unit that walks keeps its walk, and one that could walk does not take that clip from a script by name. */
static bool clip_taken(edict_t const *unit, animation_t const *clip, bool named) {
    if (!clip || (unit->currentmove && unit->currentmove->travel && !clip_stopped(unit))) return false;
    return !named || !G_AnimationHasPrimary(clip, "walk") || !unit->data.UnitBalance || unit->data.UnitBalance->speed <= 0;
}

static void clip_play(edict_t *unit, cstring_t request, animation_t const *clip) {
    bool const stays = clip_stays(unit);
    unit->animation_request = G_InternAnimationName(stays ? request : clip->name);
    unit->animation = clip;
    unit->s.frame = clip->interval[0];
    G_SetUnitFlag(unit, UNIT_FLAG_SCRIPT_CLIP, stays);
    G_SetMovementLoopSound(unit, G_AnimationHasPrimary(clip, "walk"));
}

/* `draw` is the script's RARITY_RARE or RARITY_FREQUENT, which holds for every loop of the clip. The first variant stood
 * for FREQUENT, also where a model's first is not its likeliest, and RARE drew among all of them. */
void G_ScriptSetClip(edict_t *unit, cstring_t name, clipDraw_t draw) {
    animation_t const *clip;
    char marked[CLIP_QUEUE_SIZE];
    if (!name || !*name) return;
    /* A corpse shows the clip until its next stage of decay. Which of its tags count in 1.29.2 is not measured. */
    if (M_IsDead(unit)) {
        G_SetUnitAnimation(unit, name);
        return;
    }
    if (!clip_taken(unit, clip = clip_named(unit, name), true)) return;
    unit->queued_animation = "";
    snprintf(marked, sizeof(marked), "%c%s", draw, name);
    clip_play(unit, draw == CLIP_ANY ? name : marked, G_DrawVariant(unit, clip, draw));
}

void G_ScriptSetClipIndex(edict_t *unit, int32_t index) {
    animation_t const *clip = index < 0 ? NULL : G_ModelAnimation(unit->s.model, (uint32_t)index);
    char request[16];
    if (M_IsDead(unit) || !clip_taken(unit, clip, false)) return;
    snprintf(request, sizeof(request), "%c%d", CLIP_INDEX, index);
    unit->queued_animation = "";
    clip_play(unit, request, clip);
}

/* The clips queued behind the one that plays, each started when the one before it ends. */
void G_ScriptQueueClip(edict_t *unit, cstring_t name) {
    char queue[CLIP_QUEUE_SIZE];
    cstring_t const before = unit->queued_animation ? unit->queued_animation : "";
    if (!name || !*name || !clip_stays(unit)) return;
    if ((size_t)snprintf(queue, sizeof(queue), "%s%s%s", before, *before ? "\n" : "", name) >= sizeof(queue)) {
        fprintf(stderr, "WC3 QueueUnitAnimation: %.4s has too many clips queued, \"%s\" is dropped\n",
                (cstring_t)&unit->class_id, name);
        return;
    }
    unit->queued_animation = G_InternAnimationName(queue);
}

/* The clip of a loaded unit or doodad, whose model pointer is not saved: of the request's variants the one it was in. */
animation_t const *G_SavedUnitClip(edict_t *unit) {
    cstring_t const name = unit->animation_request;
    if (G_ClipDraw(name) == CLIP_INDEX) return G_ModelAnimation(unit->s.model, (uint32_t)atoi(name + 1));
    return G_VariantAtFrame(unit, G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_CLIP) ? clip_named(unit, name) : G_GetUnitAnimation(unit, name));
}

/* Starts the next queued clip the unit takes. */
static bool clip_next(edict_t *unit) {
    while (unit->queued_animation && *unit->queued_animation) {
        char name[CLIP_QUEUE_SIZE];
        cstring_t const rest = strchr(unit->queued_animation, CLIP_QUEUE_BREAK);
        animation_t const *clip;
        strlcpy(name, unit->queued_animation, sizeof(name));
        if (rest) name[rest - unit->queued_animation] = '\0';
        unit->queued_animation = rest ? G_InternAnimationName(rest + 1) : "";
        if (!clip_taken(unit, clip = clip_named(unit, name), true)) continue;
        clip_play(unit, name, G_DrawVariant(unit, clip, CLIP_ANY));
        return true;
    }
    return false;
}

/* The clip of a standing unit ran out: true when what follows is decided here, not by the move's own end. Its end used to
 * put the unit's stand back, so a clip from a script never played twice and a one-shot one never held. A stopped unit goes
 * on with its clip too, without the end of its move, which takes up orders. */
bool G_StandingClipEnds(edict_t *unit) {
    animation_t const *clip = unit->animation;
    if (!clip_stays(unit)) {
        /* Its pause ended before its walk took the clip over. */
        if (G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_CLIP)) G_SetUnitAnimation(unit, unit->currentmove->animation);
        return false;
    }
    if (clip_next(unit)) return true;
    if (!G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_CLIP) && !clip_stopped(unit)) return false;
    if ((clip->flags & 1) && clip->interval[1] > clip->interval[0]) unit->s.frame = clip->interval[1] - 1;
    else G_RestartClip(unit);
    return true;
}

/* The words of `properties` stand apart by spaces alone: 1.29.2 knows no tag in "upgrade,first" and changes nothing. A
 * script's clip ends here, also when the unit had the tags already: it shows its own state again. */
void G_ScriptAddAnimationProperties(edict_t *unit, cstring_t properties, bool add) {
    char words[WC3_ANIMATION_PROPERTIES_SIZE], tags[WC3_ANIMATION_PROPERTIES_SIZE] = "";
    if (!properties) return;
    strlcpy(words, properties, sizeof(words));
    for (char *word = strtok(words, " "); word; word = strtok(NULL, " "))
        if (!strchr(word, ',')) strlcat(tags, word, sizeof(tags)), strlcat(tags, " ", sizeof(tags));
    G_AddUnitAnimationProperties(unit, tags, add);
    if (*tags && G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_CLIP)) G_SetUnitAnimation(unit, unit->currentmove->animation);
}
