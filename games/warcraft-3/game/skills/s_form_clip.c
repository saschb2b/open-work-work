/* The clip between two forms that share one model: a Gargoyle and its statue, a Phoenix and its egg. */
#include "s_form_clip.h"

/* The model's clips between its forms have no tag: the other form's "alternate" is lifted to select them and is back at
 * once for whatever comes next (raven_play_morph). */
void S_PlayFormClip(edict_t *unit, umove_t *move, bool alternate) {
    animation_t const *clip;
    G_AddUnitAnimationProperties(unit, "alternate", false);
    unit_setmove(unit, move);
    clip = unit->animation;
    G_AddUnitAnimationProperties(unit, "alternate", alternate);
    if (!clip) {
        unit_stand(unit); /* a custom model may have none */
        return;
    }
    unit->animation = clip;
    unit->s.frame = clip->interval[0];
}
