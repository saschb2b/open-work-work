#include "units/corpse_decay.h"
#include "skills/s_skills.h"
#include "units/death_timing.h"
#include "units/hero_death.h"

/* WC3 corpse lifetime: DecayTime (flesh, 2s) + BoneDecayTime (bone, 88s) = 90s
 * after the death animation, then the corpse is removed (MiscData.txt). */
static void unit_decay_flesh_think(edict_t *self);
static void unit_begin_bone_decay(edict_t *self);
static float unit_decay_flesh_duration(edict_t const *self);
static float unit_decay_bone_duration(edict_t const *self);
static float unit_dissipate_duration(edict_t const *self);
umove_t unit_move_death = { "death", NULL, unit_begin_decay };
/* Simulation owns corpse lifetime. Presentation stretches the selected Decay
 * sequence across the matching gameplay phase, just as Warsmash does. */
static umove_t unit_move_decay_flesh = { "decay flesh", unit_decay_flesh_think, NULL, NULL, unit_decay_flesh_duration };
static umove_t unit_move_decay_bones = { "decay bone", unit_decay_think, NULL, NULL, unit_decay_bone_duration };
static umove_t unit_move_dissipate = { "dissipate", unit_decay_think, NULL, NULL, unit_dissipate_duration };
umove_t unit_move_decay_remove = { "death", unit_decay_think, NULL };

static void hero_become_revivable(edict_t *self) {
    gameClient_t *owner;

    if (!self || !self->inuse || !G_UnitIsHero(self) ||
        (self->aiflags & AI_ILLUSION) || !(self->svflags & SVF_DEADMONSTER)) return;
    revival_t *revival = G_AddRevival(self);
    revival->awaiting = true;
    revival->reviving = false;
    self->s.renderfx |= RF_HIDDEN;
    G_PublishEvent(self, EVENT_PLAYER_HERO_REVIVABLE);
    G_PublishEvent(self, EVENT_UNIT_HERO_REVIVABLE);
    owner = G_GetPlayerClientByNumber(self->s.player);
    if (owner && owner->ps.number == self->s.player) G_InvalidateCommands(owner);
}

static float unit_decay_wait(float seconds) {
    /* unit_runwait() deliberately ignores zero, so a zero-authored phase must
     * still advance on the next simulation frame rather than becoming immortal. */
    return MAX(seconds, FRAMETIME / 1000.0f);
}

/* A corpse that began to decay under iocainepowder keeps 1/16 of each phase to its end, the code turned off or not
 * (1.29.2: a footman gone 5.6 s after its death animation in place of 90 s; corpses already decaying kept theirs). */
static float unit_corpse_wait(edict_t const *self, float seconds) {
    return unit_decay_wait(self->aiflags & AI_CORPSE_FAST_DECAY ? seconds / CHAT_CHEAT_RATE : seconds);
}

static float unit_decay_flesh_duration(edict_t const *self) { return unit_corpse_wait(self, game.constants.decayTime); }

static float unit_decay_bone_duration(edict_t const *self) {
    if (G_UnitIsStructure(self))
        return unit_corpse_wait(self, game.constants.structureDecayTime);
    return unit_corpse_wait(self, game.constants.boneDecayTime);
}

static float unit_dissipate_duration(edict_t const *self) {
    (void)self;
    return unit_decay_wait(game.constants.dissipateTime);
}

bool G_UnitIsDissipating(edict_t const *self) {
    return self && self->inuse && self->currentmove == &unit_move_dissipate && G_UnitIsHero(self) &&
        !(self->aiflags & AI_ILLUSION);
}

float G_UnitDissipatePresentationAlpha(edict_t const *self) {
    float duration;

    if (!G_UnitIsDissipating(self)) return 1.0f;
    duration = unit_dissipate_duration(self);
    if (duration <= 0.0f) return 0.0f;
    return MIN(1.0f, MAX(0.0f, self->wait / duration));
}

static void unit_set_decay_move(edict_t *self, umove_t *move) {
    unit_setmove(self, move);
    /* If the model has no usable Decay family, hide and hold its frame while
     * the authoritative corpse timer runs (measured in 1.29.2, #2803/#2798). */
    if (self->animation) self->aiflags &= ~AI_HOLD_FRAME;
    else { self->aiflags |= AI_HOLD_FRAME; if (G_ModelHasAnimations(self->s.model)) self->s.renderfx |= RF_HIDDEN; }
}

static void unit_begin_bone_decay(edict_t *self) {
    unit_set_decay_move(self, &unit_move_decay_bones);
    self->wait = unit_decay_bone_duration(self);
}

/* Retail cargo preserves corpses indefinitely while stored, but dropping a
 * corpse restarts the bone-decay countdown rather than resuming the old
 * remainder.  Keep this phase-specific: the exact flesh-phase cargo behavior
 * is not established by the available retail evidence. */
void G_RestartCorpseBoneDecayAfterCargo(edict_t *corpse) {
    if (!corpse || !corpse->inuse || corpse->currentmove != &unit_move_decay_bones ||
        G_UnitIsHero(corpse) || G_UnitIsStructure(corpse)) return;
    corpse->wait = unit_decay_bone_duration(corpse);
}

static void unit_decay_flesh_think(edict_t *self) {
    /* An active corpse consumer owns the remains.  Freeze ordinary decay until
     * that reservation is released or, for Cannibalize, the corpse is consumed. */
    if (self->aiflags & (AI_CORPSE_RESERVED | AI_CORPSE_IN_CARGO)) return;
    unit_runwait(self, unit_begin_bone_decay);
}

/* Death animation finished.  UnitData.deathType is authoritative: bit 1 says
 * the remains decay at all.  Ordinary corpses then use the map's separate
 * flesh and bone constants; structures use StructureDecayTime; Heroes retain
 * their distinct dissipation/revival lifecycle. */
void unit_begin_decay(edict_t *self) {
    /* A channeled Tornado's summoned elemental is pure wind. Let the model's
     * real Death clip finish, then retire it without a raisable corpse or the
     * generic 90-second flesh/bone decay path. */
    if (self && self->summon_ability &&
        G_AbilityCode(self->summon_ability) == MAKEFOURCC('A','N','t','o')) {
        G_FreeEdict(self);
        return;
    }
    UnitData_t const *data = self && self->data.UnitData ? self->data.UnitData :
        (self ? G_UnitData(self->class_id) : NULL);
    bool const hero = G_UnitIsHero(self) && !(self->aiflags & AI_ILLUSION);
    bool const no_decay = !hero &&
        ((self->aiflags & AI_CORPSE_NO_DECAY) || !data || !(data->deathType & UNIT_DEATH_TYPE_DECAY));

    if (hero) {
        G_HeroDeathMessage(self); /* 1.29.2 printed Herodeath here, at the death time's end; Open Work Work printed none */
        unit_set_decay_move(self, &unit_move_dissipate);
        self->wait = unit_decay_wait(game.constants.dissipateTime);
        return;
    }
    if (no_decay) {
        bool const authored_death = G_UnitHasAuthoredDeath(self);
        unit_setmove(self, &unit_move_decay_remove);
        self->aiflags |= AI_HOLD_FRAME;
        self->wait = FRAMETIME / 1000.0f;
        if (authored_death) unit_decay_think(self);
        return;
    }
    /* Set or cleared at each decay: a unit raised from its corpse dies again with the code as it is then. A Hero's
     * dissipation under the code was not measured and keeps its time. */
    SET_FLAG(self->aiflags, AI_CORPSE_FAST_DECAY, G_PlayerChatCheat(self->s.player, CHAT_CHEAT_DECAY));
    if (G_UnitIsStructure(self) || !(data->deathType & UNIT_DEATH_TYPE_RAISE)) {
        unit_begin_bone_decay(self);
        return;
    }
    unit_set_decay_move(self, &unit_move_decay_flesh);
    self->wait = unit_decay_flesh_duration(self);
}

/* Ordinary corpses are removed. Heroes instead finish their dissipation timer,
 * become hidden/awaiting-revive, and keep the same authoritative edict. */
void unit_decay_think(edict_t *self) {
    if (self->aiflags & (AI_CORPSE_RESERVED | AI_CORPSE_IN_CARGO)) return;
    if (G_UnitIsHero(self) && !(self->aiflags & AI_ILLUSION)) {
        if (!G_HeroAwaitsRevival(self)) unit_runwait(self, hero_become_revivable);
        return;
    }
    unit_runwait(self, G_FreeEdict);
}
