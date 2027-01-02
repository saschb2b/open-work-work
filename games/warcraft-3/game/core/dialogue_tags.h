#ifndef DIALOGUE_TAGS_H
#define DIALOGUE_TAGS_H

#include "common/shared.h"

/* `text` without the cues for a speaker's face that Reforged writes into its dialogue, as
 * [Angry type=tt v1=1.0]How dare you![/Angry]. A text without such a cue stays as it is. */
void G_StripFaceCues(cstring_t text, string_t out, uint32_t out_size);

#endif
