/* r_reforged.h - Reforged's models in place of classic ones, and their animations by the classic file's times. */
#ifndef R_REFORGED_H
#define R_REFORGED_H

#include "renderer/r_local.h"
#include "mdx/r_mdx.h"

/* The names of the heroes' models, from the classic unit table. On the main thread, before the first model. */
void R_LoadHeroNames(void);
void R_FreeHeroNames(void);
/* The group whose setting decides on the model of this name. Any thread. */
reforgedGroup_t R_ReforgedGroupOf(cstring_t name);
/* The name that asks for the stand-in of `name`; false while its group is off or when there is none of its kind. */
bool R_ReforgedModelName(cstring_t name, string_t out, uint32_t out_size);
/* Gives a Reforged model the times of the classic file it stands for. Any thread. */
void R_RetimeModel(mdxModel_t *model, void const *classic, uint32_t size);
uint32_t R_RetimeFrame(mdxModel_t const *model, uint32_t frame, uint32_t lap);
uint32_t R_ReforgedCarryFrame(mdxModel_t const *model, mdxSequence_t const *seq, uint32_t frame, cstring_t word);
/* Before anything reads a frame of the scene. Each entity is translated once (renderEntity_t.own_frames). */
void R_RetimeEntities(viewDef_t *viewdef);

#endif
