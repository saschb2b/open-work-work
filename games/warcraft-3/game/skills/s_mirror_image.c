#include "s_skills.h"

/* One illusion to make: whom it copies, who made it and which ability row authors its life and damage factors.
 * Mirror Image and Item Illusions (Wand of Illusion) fill it from their own Data columns. */
typedef struct {
    edict_t *of;     /* unit copied: class, Hero state, life, mana, colour and facing */
    edict_t *caster; /* summoner: the illusion's owner and player, and the summon events' trigger unit */
    uint32_t code;   /* casting rawcode (alias included): Dur, BuffID and the status's procedure */
    uint32_t level;  /* casting rank */
    vec2_t loc;      /* where it appears */
    float dealt;     /* factor on its attack damage: 0 deals none (stock), 1 deals normal damage */
    float taken;     /* factor on damage it takes: 2 takes double (stock) */
} illusionParams_t;

/* MiscGame.txt `IllusionsGetAutocast`: whether an illusion starts with its type's default autocast. 1.29.2 ships 0
 * in both the Reign of Chaos and The Frozen Throne sections, which is also what a table without the key means. */
static bool illusions_get_autocast(void) {
    cstring_t const value = Stb_IniCacheFind(&game.config.misc, "Misc", "IllusionsGetAutocast");
    return value && atoi(value);
}

/* The illusion carries the ability's BuffID. Its damage factors live on that status, so they last as long as the
 * illusion, and the status's procedure is the casting ability's, so a dispel ends the illusion (illusion_dispelled).
 * Timed life (BTLF) stays the clock it dies by, as for other summons. An illusion takes no food, gains no
 * experience and gives no bounty (m_unit.c reads AI_ILLUSION); it holds no items, so it has none to drop. */
static edict_t *illusion_spawn(illusionParams_t const *p) {
    float const duration = S_SpellDuration(p->code, p->level, false);
    cstring_t const buff = S_SpellBuffId(p->code, p->level);
    heroabilitystatus_t *status;
    edict_t *image = SP_SpawnAtLocation(p->of->class_id, p->caster->s.player, &p->loc);
    if (!image) return NULL;
    image->owner = p->caster;
    image->aiflags |= AI_ILLUSION;
    /* The spawn switched the type's default autocast on, as for any unit; an illusion has none unless Misc says so. */
    if (!illusions_get_autocast()) G_SetUnitAutocast(image, image->unit_state->autocast, false);
    image->unit_state->hero = p->of->unit_state->hero;
    image->unit_state->hero.suspend_xp = true;
    memcpy(image->unit_state->ranks, p->of->unit_state->ranks, sizeof(image->unit_state->ranks));
    S_AuraProviderOwnershipChanged(image);
    image->health = p->of->health;
    image->mana = p->of->mana;
    image->unit_color = p->of->unit_color;
    image->s.effect_flags = (image->s.effect_flags & ~EFX_TEAM_COLOR_MASK) | (p->of->s.effect_flags & EFX_TEAM_COLOR_MASK);
    image->s.angle = p->of->s.angle;
    if (image->stand) image->stand(image);
    if (duration > 0.0f) S_SpellApplyTimedLife(image, 1, duration);
    status = buff && strlen(buff) >= 4 ? S_SpellApplyTimedStatusFromAbility(image, p->code, p->level, buff, duration) : NULL;
    if (status) {
        unit_status_setmodifier(status, 0, &MAKE(wc3_status_modifier_t, .type = WC3_STATUS_MOD_DAMAGE_DEALT_PERCENT, .value = p->dealt - 1.0f));
        unit_status_setmodifier(status, 1, &MAKE(wc3_status_modifier_t, .type = WC3_STATUS_MOD_DAMAGE_TAKEN_PERCENT, .value = p->taken - 1.0f));
    } else
        fprintf(stderr, "illusion_spawn: %.4s level %u has no BuffID, its illusion deals and takes normal damage\n", (cstring_t)&p->code, p->level);
    /* Summon triggers are how campaign scripts discover the newly-created image: the summoner is the trigger unit
     * and GetSummonedUnit resolves the event source. */
    G_PublishSummonEvents(p->caster, image);
    return image;
}

/* A dispel of the illusion's buff destroys the illusion, whoever owns it. It ends the timed life now rather than
 * killing here: the dispel is still inside the status removal, and BTLF's expiry is the one death path summons
 * take (the next status update, within the frame's entity run). */
static bool illusion_dispelled(edict_t *ent, abilityCall_t const *call) {
    heroabilitystatus_t *life;
    if (!call || !call->status.slot || call->status.reason != STATUS_REMOVE_DISPEL || !(ent->aiflags & AI_ILLUSION))
        return false;
    if ((life = unit_findstatus(ent, MAKEFOURCC('B','T','L','F'))))
        life->timestamp = MAX(1u, G_Time()), life->data = 0, unit_status_invalidate_update_mask(ent);
    return true;
}

static void mirror_image_spawn(edict_t *caster, abilityitem_t const *spell, uint32_t index, uint32_t count) {
    uint32_t const level = S_SpellLevel(caster, spell->code);
    float angle = count ? (2.0f * (float)M_PI * (float)index) / (float)count : 0.0f;
    float const reach = MAX(64.0f, caster->collision + 32.0f);
    vec2_t loc = { caster->s.origin2.x + cosf(angle) * reach, caster->s.origin2.y + sinf(angle) * reach };
    SP_FindEmptySpaceAround(caster, caster->class_id, &loc, &angle);
    /* AOmi: DataB is the images' damage dealt and DataC their damage taken. */
    illusion_spawn(&MAKE(illusionParams_t, .of = caster, .caster = caster, .code = spell->code, .level = level, .loc = loc, .dealt = S_SpellData(spell->code, level, 2), .taken = S_SpellData(spell->code, level, 3)));
}

BZ_ABILITY_PROC(CAbilityMirrorImage) {
    uint32_t level, count;
    if (msg == A_STATUS_REMOVE && illusion_dispelled(ent, call)) return true;
    if (msg != A_EXECUTE || !call || !call->item) return CAbilitySimpleSpell(ent, msg, call);
    level = S_SpellLevel(ent, call->item->code);
    count = MAX(1u, (uint32_t)MAX(0.0f, S_SpellData(call->item->code, level, 1)));
    FOR_LOOP(i, count)
        mirror_image_spawn(ent, call->item, i, count);
    return true;
}

/* Item Illusions (Wand of Illusion, AIil): one illusion of the targeted unit beside it, the caster's. DataA is its
 * damage dealt and DataB its damage taken; the shared cast processor checks targs (stock: friend, self). */
BZ_ABILITY_PROC(CAbilityItemIllusion) {
    spellTarget_t const *st = call ? call->target : NULL;
    uint32_t level;
    vec2_t loc;
    float angle;
    if (msg == A_STATUS_REMOVE && illusion_dispelled(ent, call)) return true;
    if (msg != A_EXECUTE || !call || !call->item || !st || st->type != SPELL_TARGET_UNIT || !st->entity)
        return CAbilitySimpleSpell(ent, msg, call);
    level = S_SpellLevel(ent, call->item->code);
    loc = st->entity->s.origin2, angle = st->entity->s.angle;
    SP_FindEmptySpaceAround(st->entity, st->entity->class_id, &loc, &angle);
    return illusion_spawn(&MAKE(illusionParams_t, .of = st->entity, .caster = ent, .code = call->item->code, .level = level, .loc = loc, .dealt = S_SpellData(call->item->code, level, 1), .taken = S_SpellData(call->item->code, level, 2))) != NULL;
}
