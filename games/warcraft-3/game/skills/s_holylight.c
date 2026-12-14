#include "s_skills.h"

/* Holy Light has unique target validation: friendlies are healed, undead
 * enemies take half-damage.  All other messages inherit CAbilitySimpleSpell. */
BZ_ABILITY_PROC(CAbilityHolyBolt) {
    switch (msg) {
    case A_VALIDATE: {
        spellTarget_t const *st = call ? call->target : NULL;
        edict_t *target = st ? st->entity : NULL;

        if (!st || target == ent) return false;
        if (!S_SpellIsAliveTarget(target)) return false;
        /* targs' "invu" serves the heal; 1.29.2 refused Holy Light on an invulnerable undead enemy (spell-immunity.md),
         * which was taken before issue #725. */
        /* 1.29.2 names a click's refusal to its player, the call's entity (#1211, spell-target-refusals.md): the wrong
         * side or kind, a full friend, an invulnerable undead enemy (#1259). */
        if (S_SpellIsEnemy(ent, target) != G_UnitIsUndead(target))
            return G_ShowCommandErrorKey(call->entity, "Holybolttarget", NULL), false;
        if (S_SpellIsEnemy(ent, target) && S_UnitInvulnerable(target))
            return G_ShowCommandErrorKey(call->entity, "Notinvulnerable", NULL), false;
        if (S_SpellIsEnemy(ent, target)) return true;
        if (!S_SpellIsFriend(ent, target)) return false;
        if (target->health.value >= target->health.max_value)
            return G_ShowCommandErrorKey(call->entity, "UnitHPmaxed", NULL), false;
        return true;
    }
    case A_EXECUTE: {
        abilityitem_t const *spell = call ? call->item : NULL;
        spellTarget_t const *st = call ? call->target : NULL;
        edict_t *target = st ? st->entity : NULL;
        uint32_t level;
        float amount;

        if (!spell || !st) return false;
        level = S_SpellLevel(ent, spell->code);
        amount = S_SpellData(spell->code, level, 1);
        G_SpawnAbilityEffectTarget(spell->code, WC3_EFFECT_TARGET, 0, target, NULL, true);
        if (S_SpellIsFriend(ent, target))
            S_SpellHeal(target, amount);
        else
            S_SpellDamage(target, ent, (int)(amount * 0.5f));
        return true;
    }
    default:
        return CAbilitySimpleSpell(ent, msg, call);
    }
}
