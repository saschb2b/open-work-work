#include "s_skills.h"

#define MIRROR_IMAGE_RADIUS 128.0f // world units; the circle 1.29.2 spread the images and the hero on (mirror2/3.j)
#define MIRROR_IMAGE_SHIFT_X -32.0f // world units; its centre lay this far west of where the hero stood, any facing
#define MIRROR_IMAGE_SHIFT_Y -64.0f // world units; and this far south of it
#define MIRROR_IMAGE_CELL 32.0f // world units; one pathing cell: each spot sat on the nearest cell centre

/* One illusion to make: whom it copies, who made it and which ability row authors its life and damage factors.
 * Mirror Image and Item Illusions (Wand of Illusion) fill it from their own Data columns. */
typedef struct {
    edict_t *of;     /* unit copied: class, Hero state, life, mana, colour and facing */
    edict_t *caster; /* summoner: the illusion's owner and player, and the summon events' trigger unit */
    uint32_t code;   /* casting rawcode (alias included): Dur, BuffID and the status's procedure */
    uint32_t level;  /* casting rank */
    vec2_t loc;      /* where it appears */
    bool steps_aside; /* loc is not its own spot: the free-spot search moves it off (the wand) */
    float dealt;     /* factor on its attack damage: 0 deals none (stock), 1 deals normal damage */
    float taken;     /* factor on damage it takes: 2 takes double (stock) */
    float life;      /* its life when the unit copied is dead by then */
} illusionParams_t;

/* Read a boolean MiscGame.txt flag (0/absent -> false, non-zero -> true). */
static bool illusion_misc_flag(cstring_t key) {
    cstring_t const value = Stb_IniCacheFind(&game.config.misc, "Misc", key);
    return value && atoi(value) != 0;
}

/* Copy held passive modifiers of one channel from the mirrored unit to the illusion. */
static void illusion_copy_passives(edict_t *image, edict_t const *of, wc3_status_modifier_type_t type) {
    FOR_LOOP(i, of && of->unit_state ? of->unit_state->passive_count : 0)
        if (of->unit_state->passive[i].mod.type == (uint32_t)type)
            unit_addpassivemodifier(image, of->unit_state->passive + i);
}

/* MiscGame.txt `IllusionsGet*Bonus`: whether an illusion copies held attack, defense, attack-speed and move-speed
 * bonuses from the unit it mirrors (1 in retail melee MiscGame.txt, 0 in Custom_V1, overridable by war3mapMisc.txt). */
static void illusion_copy_bonuses(edict_t *image, edict_t const *of) {
    if (!image || !image->unit_state || !of || !of->unit_state) return;
    if (illusion_misc_flag("IllusionsGetAttackBonus")) {
        image->unit_state->attack1.temporaryDamageBonus = of->unit_state->attack1.temporaryDamageBonus;
        image->unit_state->attack2.temporaryDamageBonus = of->unit_state->attack2.temporaryDamageBonus;
        illusion_copy_passives(image, of, WC3_STATUS_MOD_ATTACK_DAMAGE_FLAT);
        illusion_copy_passives(image, of, WC3_STATUS_MOD_ATTACK_DAMAGE_PERCENT);
    }
    if (illusion_misc_flag("IllusionsGetDefenseBonus")) {
        G_ApplyTemporaryArmorBonus(image, of->unit_state->temporary_armor_bonus);
        illusion_copy_passives(image, of, WC3_STATUS_MOD_ARMOR_FLAT);
    }
    if (illusion_misc_flag("IllusionsGetAttackSpeedBonus"))
        illusion_copy_passives(image, of, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT);
    if (illusion_misc_flag("IllusionsGetMoveSpeedBonus")) {
        illusion_copy_passives(image, of, WC3_STATUS_MOD_MOVE_SPEED_FLAT);
        illusion_copy_passives(image, of, WC3_STATUS_MOD_MOVE_SPEED_PERCENT);
    }
}

/* The wand's illusion moves off the point ahead of the unit it copies even when that point is free (summon-spots.j,
 * wand-*): it takes the first free spot of the rings clear of the point's own cells. */
static void illusion_step_aside(edict_t *image, vec2_t const *at) {
    vec2_t spot;
    if (G_FindUnitSpotBeside(image, at, &spot)) S_PlaceSummon(image, &spot);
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
    if (p->steps_aside) illusion_step_aside(image, &p->loc);
    image->owner = p->caster;
    image->aiflags |= AI_ILLUSION;
    /* The spawn switched the type's default autocast on, as for any unit; an illusion has none unless Misc says so. */
    if (!illusion_misc_flag("IllusionsGetAutocast")) G_SetUnitAutocast(image, image->unit_state->autocast, false);
    image->unit_state->hero = p->of->unit_state->hero;
    image->unit_state->hero.suspend_xp = true;
    memcpy(image->unit_state->ranks, p->of->unit_state->ranks, sizeof(image->unit_state->ranks));
    /* Derive the illusion's armor and base attack from the copied hero level/attributes before copying vitals. */
    if (G_UnitIsHero(image)) G_RecomputeHeroStats(image);
    illusion_copy_bonuses(image, p->of);
    S_AuraProviderOwnershipChanged(image);
    image->health = p->of->health;
    if (M_IsDead(p->of)) G_SetHealth(image, p->life);
    image->mana = p->of->mana;
    image->unit_color = p->of->unit_color;
    image->s.effect_flags = (image->s.effect_flags & ~EFX_TEAM_COLOR_MASK) | (p->of->s.effect_flags & EFX_TEAM_COLOR_MASK);
    image->s.angle = image->facing = p->of->facing;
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

/* Remove earlier Mirror Images cast by the same hero before spawning a fresh set (retail 1.29.2). */
static void mirror_image_kill_previous(edict_t const *caster, uint32_t code) {
    uint32_t const base = G_AbilityCode(code);
    FILTER_EDICTS(u, u->inuse && !M_IsDead(u) && (u->aiflags & AI_ILLUSION) && u->owner == caster &&
                  u->unit_state) {
        FOR_LOOP(i, MAX_UNIT_STATUSES) {
            heroabilitystatus_t const *st = u->unit_state->statuses + i;
            if (st->level && G_AbilityCode(st->source_ability) == base) {
                heroabilitystatus_t *life = unit_findstatus(u, MAKEFOURCC('B','T','L','F'));
                if (life) {
                    life->timestamp = MAX(1u, G_Time());
                    life->data = 0;
                    unit_status_invalidate_update_mask(u);
                } else if (u->die) {
                    u->die(u, NULL);
                }
                break;
            }
        }
    }
}

/* The cell centre nearest V on one axis, cells counted from the world's edge MIN; a tie goes towards TOWARD, where the
 * hero stood (1.29.2 put a spot due 64 north of the hero at 48, one 192 south at -176 and one 32 west at -16). The
 * circle's cosf and sinf miss a tie by about 1e-5, hence the tolerance. */
static float mirror_image_snap(float v, float min, float toward) {
    float const half = MIRROR_IMAGE_CELL / 2;
    float const c = min + (floorf((v - min) / MIRROR_IMAGE_CELL - 0.5f) + 0.5f) * MIRROR_IMAGE_CELL, d = v - c;
    if (fabsf(d - half) < 0.01f) return toward > v ? c + MIRROR_IMAGE_CELL : c;
    return d < half ? c : c + MIRROR_IMAGE_CELL;
}

/* Spot I of the N an image or the hero lands on. 1.29.2 (build/retail/mirror2.j and mirror3.j: Blademasters facing 0,
 * 90 and 180, four casts each, 4 and 8 spots) spread them evenly on a circle from its top; the hero took any one. */
static vec2_t mirror_image_spot(vec2_t const *at, uint32_t i, uint32_t n) {
    vec2_t const min = CM_GetWorldBounds().min;
    float const angle = (float)M_PI / 2 + 2.0f * (float)M_PI * (float)i / (float)n;
    vec2_t const p = { at->x + MIRROR_IMAGE_SHIFT_X + cosf(angle) * MIRROR_IMAGE_RADIUS,
                       at->y + MIRROR_IMAGE_SHIFT_Y + sinf(angle) * MIRROR_IMAGE_RADIUS };
    return MAKE(vec2_t, mirror_image_snap(p.x, min.x, at->x), mirror_image_snap(p.y, min.y, at->y));
}

static float mirror_image_speed(uint32_t code) {
    cstring_t const text = S_SpellString(code, "Missilespeed", 0);
    return text ? (float)atof(text) : 0.0f;
}

/* An image lands on the free spot nearest its own, found when it lands: what landed before it (the other images, the
 * Blademaster) is in the way by then, as it was not when the missiles left. It has the Blademaster's life at that moment,
 * or, when a script killed it meanwhile, `life`, what it had at the cast (mirror-hidden.j; ours made no image then). */
static void mirror_image_land(edict_t *hero, uint32_t code, vec2_t const *loc, float life) {
    uint32_t const level = S_SpellLevel(hero, code);
    vec2_t spot;
    G_FindUnitUnstuckPosition(hero, loc, &spot);
    illusion_spawn(&MAKE(illusionParams_t, .of = hero, .caster = hero, .code = code, .level = level, .loc = spot, .dealt = S_SpellData(code, level, 2), .taken = S_SpellData(code, level, 3), .life = life));
}

/* What the player sees of a Blademaster changes as it vanishes and as it lands: its card, panel and Hero button. */
static void mirror_image_redraw(edict_t *hero) {
    G_InvalidateUnitShortcutsForUnit(hero);
    G_InvalidateUnitCommands(hero);
    G_InvalidateUnitInfoPanel(hero);
}

/* The Blademaster takes its spot. One the cast hid comes back as 1.29.2's did: shown, free to act, and issued `stop`,
 * which the player's ISSUED_ORDER triggers see, which drops any queued order and which is over once they ran
 * (G_IssuedOrderEventRan). Fix (#3293): it was over ahead of them, so they read 0 for 1.29.2's 851972.
 * Fix (#3342): one that a script killed meanwhile lands as a body, without the order. It stayed hidden and paused, a
 * Hero revived from it too. */
static void mirror_image_show(edict_t *hero, vec2_t const *loc) {
    bool const hidden = hero->s.renderfx & RF_HIDDEN, dead = M_IsDead(hero);
    vec2_t spot;
    if (dead && G_HeroAwaitsRevival(hero)) return; /* its body is gone already */
    G_FindUnitUnstuckPosition(hero, loc, &spot);
    hero->s.origin2 = spot, hero->s.origin.x = spot.x, hero->s.origin.y = spot.y;
    hero->s.origin.z = CM_GetHeightAtPoint(spot.x, spot.y);
    gi.LinkEntity(hero);
    if (!hidden) return;
    hero->s.renderfx &= ~RF_HIDDEN;
    mirror_image_redraw(hero);
    if (dead) return;
    G_ClearUnitOrderQueue(hero);
    G_PublishIssuedImmediateOrder(hero, G_OrderId("stop"), hero->s.player, "stop");
    /* Fix (#1483): then a SUMMON with no summoned unit, which 1.29.2's player-unit SUMMON triggers saw every time. */
    G_PublishEventWithSource(hero, EVENT_PLAYER_UNIT_SUMMON, NULL);
}

/* The hide's own pause is over; one of a script lasts on. */
static void mirror_image_unpause(edict_t *hero) {
    G_SetUnitFlag(hero, UNIT_FLAG_PAUSED,
                  G_UnitHasFlag(hero, UNIT_FLAG_SCRIPT_PAUSED) || (hero->unit_state && hero->unit_state->pause_count));
}

/* A missile reached its spot (channel origin): its image lands, or the Blademaster (goalentity) comes back. */
static void mirror_image_arrive(edict_t *self) {
    edict_t *hero = S_SpellChannelOwner(self);
    vec2_t const spot = G_GetChannel(self)->origin;
    if (hero && self->goalentity) mirror_image_unpause(hero), mirror_image_show(hero, &spot);
    else if (hero) mirror_image_land(hero, self->class_id, &spot, (float)self->damage);
    G_FreeEdict(self);
}

static umove_t mirror_image_missile_move = { .animation = "stand", .endfunc = mirror_image_arrive };

/* A Mirror Image missile waits out DataD (freetime), then flies from the hero to its spot at the profile's
 * Missilespeed with its Missileart, as a fixed-point projectile (SV_Physics_Toss), and lands on arrival. 1.29.2
 * (mirror.j; stock DataD 0.5, Missilespeed 1000): spots 51 to 152 away landed 0.51 to 0.69 s after the effect, the
 * hero 177 away 0.68 to 0.70 s after it. */
void mirror_image_think(edict_t *self) {
    edict_t *hero = S_SpellChannelOwner(self);
    float const speed = mirror_image_speed(self->class_id);
    cstring_t const art = G_AbilityEffectArt(self->class_id, WC3_EFFECT_MISSILE, 0);
    vec2_t const spot = G_GetChannel(self)->origin;
    if (hero && G_Time() < self->freetime) return;
    if (!hero || speed <= 0.0f) {
        mirror_image_arrive(self);
        return;
    }
    self->think = NULL;
    self->s.origin = hero->s.origin, self->s.origin2 = hero->s.origin2, self->s.player = hero->s.player;
    self->s.angle = self->facing = atan2f(spot.y - hero->s.origin2.y, spot.x - hero->s.origin2.x);
    self->s.model = art && *art ? G_RegisterModel(art) : 0;
    self->svflags &= ~SVF_NOCLIENT;
    self->velocity = speed / 1000.0f, self->movetype = MOVETYPE_FLYMISSILE;
    self->aiflags |= AI_PROJECTILE_FIXED_TARGET;
    self->currentmove = &mirror_image_missile_move;
    G_InheritUnitTeamColor(self, hero);
    G_StartProjectilePresentation(self);
    /* This frame's physics ran before this think (G_RunEntity): the missile takes its first step now, else it idles a
     * frame and lands a frame after 1.29.2, which landed the spot 72 away at DataD itself. It may land and free here. */
    SV_Physics_Toss(self);
}

/* Send one missile out to `loc`: one with nothing to wait for (no DataD, no Missilespeed) lands now. True when it
 * flies. */
static bool mirror_image_send(edict_t *hero, uint32_t code, uint32_t level, vec2_t const *loc, bool self) {
    float const delay = MAX(0.0f, S_SpellData(code, level, 4));
    bool const waits = delay > 0.0f || mirror_image_speed(code) > 0.0f;
    edict_t *missile = waits ? S_SpellIdentityThinker(hero, code, self ? hero : NULL) : NULL;
    if (!missile) {
        if (self) mirror_image_show(hero, loc);
        else mirror_image_land(hero, code, loc, hero->health.value);
        return false;
    }
    missile->damage = (uint32_t)MAX(1.0f, hero->health.value); /* mirror_image_land's life; the missile hits nobody */
    G_GetChannel(missile)->origin = *loc;
    missile->freetime = G_Time() + (uint32_t)(delay * 1000.0f + 0.5f);
    missile->svflags |= SVF_NOCLIENT, missile->think = mirror_image_think;
    return true;
}

/* The Blademaster vanishes at the effect until its own missile lands: its order ends (1.29.2's GetUnitCurrentOrder read
 * none from then, and the cast fired ENDCAST alone), and hidden and paused it neither acts nor is a target. The order
 * lasts through that ENDCAST, which the cast's end ends (spell_cast_resolve_none, #3293). */
static void mirror_image_hide(edict_t *hero) {
    unit_stand_channel(hero);
    G_SetUnitFlag(hero, UNIT_FLAG_PAUSED, true);
    hero->s.renderfx |= RF_HIDDEN;
    mirror_image_redraw(hero);
}

/* Whether `unit` is a Blademaster that Mirror Image hides. Fix (#3342): in 1.29.2 it stays selected, takes no order, is
 * invulnerable and regenerates nothing till it lands (input-mirror-select.j, mirror-hidden.j; illusions.md); ours left
 * the selection for good, walked where it was sent, and was hurt. Its own missile under way tells it from a unit hidden
 * by a script or in a transport; the cheap questions come first, as units ask this every frame. */
bool S_MirrorImageHides(edict_t const *unit) {
    if (!unit || !(unit->s.renderfx & RF_HIDDEN) || !G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) ||
        !S_ResolveAbilityAlias((edict_t *)unit, MAKEFOURCC('A','O','m','i')).alias) return false;
    FILTER_EDICTS(e, e->inuse && e->goalentity == unit && S_SpellChannelOwner(e) == unit &&
                  (e->think == mirror_image_think || e->currentmove == &mirror_image_missile_move)) return true;
    return false;
}

/* A stop that a unit locked against orders takes (S_SpellOrdersLocked) changes nothing. The hidden Blademaster's raises
 * its event all the same, a script's and that of a group its player stops (1.29.2). */
bool S_MirrorImageTakesStop(edict_t *unit) {
    if (S_MirrorImageHides(unit)) G_PublishIssuedImmediateOrder(unit, G_OrderId("stop"), unit->s.player, "stop");
    return true;
}

/* Fix (#1376): the images and the Blademaster land DataD after the effect and their missiles' flight, the Blademaster
 * hidden till then; the engine made the images at the effect, moved the hero at once and held the castbsw. */
BZ_ABILITY_PROC(CAbilityMirrorImage) {
    uint32_t level, total, hero_slot;
    vec2_t at, spot;
    if (msg == A_STATUS_REMOVE && illusion_dispelled(ent, call)) return true;
    if (msg != A_EXECUTE || !call || !call->item) return CAbilitySimpleSpell(ent, msg, call);
    level = S_SpellLevel(ent, call->item->code);
    total = MIN(15u, MAX(1u, (uint32_t)MAX(0.0f, S_SpellData(call->item->code, level, 1)))) + 1u;
    /* Retail 1.29.2: Mirror Image dispels dispellable buffs/debuffs, replaces previous images,
     * and puts the real hero on a random one of the spots (mirror_image_spot). */
    S_DispelUnitMagic(ent);
    mirror_image_kill_previous(ent, call->item->code);
    at = ent->s.origin2, hero_slot = (uint32_t)(G_Rand() % total);
    FOR_LOOP(i, total) {
        spot = mirror_image_spot(&at, i, total);
        if (i != hero_slot) mirror_image_send(ent, call->item->code, level, &spot, false);
    }
    spot = mirror_image_spot(&at, hero_slot, total);
    if (mirror_image_send(ent, call->item->code, level, &spot, true)) mirror_image_hide(ent);
    return true;
}

/* Item Illusions (Wand of Illusion, AIil): one illusion of the targeted unit beside it, the caster's. DataA is its
 * damage dealt and DataB its damage taken; the shared cast processor checks targs (stock: friend, self). */
BZ_ABILITY_PROC(CAbilityItemIllusion) {
    spellTarget_t const *st = call ? call->target : NULL;
    uint32_t level;
    vec2_t loc;
    if (msg == A_STATUS_REMOVE && illusion_dispelled(ent, call)) return true;
    if (msg != A_EXECUTE || !call || !call->item || !st || st->type != SPELL_TARGET_UNIT || !st->entity)
        return CAbilitySimpleSpell(ent, msg, call);
    level = S_SpellLevel(ent, call->item->code);
    loc = S_SummonPoint(st->entity, call->item->code, level);
    return illusion_spawn(&MAKE(illusionParams_t, .of = st->entity, .caster = ent, .code = call->item->code, .level = level, .loc = loc, .steps_aside = true, .dealt = S_SpellData(call->item->code, level, 1), .taken = S_SpellData(call->item->code, level, 2))) != NULL;
}
