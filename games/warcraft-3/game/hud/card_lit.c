/*
 * card_lit.c — the green frame of a command card: 1.29.2 lays it round the button of what the unit does now. And the
 * dark buttons of a spell that is still on and of what a net or roots keep the unit from.
 *
 * Ours laid the frame round every ability that was switched on, every form's way back and every autocast, and round Move
 * or Stop for a unit that walked up to its spell or channelled it (#3310). Measured with
 * tools/parity/probes/input-lit-buttons.j; docs/games/warcraft-3/command-card-layout.md, "The lit button".
 */

#include "hud/card_lit.h"
#include "../skills/s_skills.h"

/* Has the unit Move on its card? If not, 1.29.2 never lights its Stop either, though a tower's or a Burrow's cancels an
 * attack (#3307): ours lit it on all of them but the Arcane Tower (#2424). */
bool G_CardUnitMoves(edict_t const *ent) {
    return ent->data.UnitBalance->speed > 0 && !(ent->aiflags & AI_IMMOBILE);
}

/* Does the unit do what the button stands for, by its order or its stand? */
static bool unit_engaged(edict_t *ent, uint32_t code, ability_t const *ability) {
    uint32_t const spell = S_UnitOrderedSpell(ent);
    bool const holds = ent->orders && ent->orders->holding_position, hides = S_ShadowMeldHideOrdered(ent);
    /* Hold Position and Hide outlast their orders, Hold after combat has returned the unit to idle as well. */
    if (ability->proc == CAbilityHoldPosition) return holds;
    if (ability->proc == CAbilityShadowMeld || ability->proc == CAbilityShadowMeldAkama) return hides;
    /* Stop stands for the idle unit, which a channel's caster is not, though it stands. A Blademaster in his
     * Bladestorm is one (#3343). */
    if (ability->proc == CAbilityStop)
        return G_CardUnitMoves(ent) && !holds && !hides && !spell && ent->currentmove &&
               (ent->currentmove->think == ai_stand || S_UnitWhirlsIdly(ent));
    /* Fix (#3314): a gold trip runs by the moves of the mine's ability, which no button names, so Gather stayed plain. */
    if (ability->proc == CAbilityHarvest) return G_GetCurrentOrderId(ent) == G_OrderId("harvest");
    return spell && spell == code;
}

/* Does the unit's running move belong to the button's ability? Move, Attack, Patrol and Repair have moves of their own.
 * The way to a spell's target is the spell's, though it runs by the move of Move. */
static bool unit_runs(edict_t *ent, ability_t const *ability) {
    return ent->currentmove && ent->currentmove->proc == ability->proc &&
           !(ability->proc == CAbilityMove && S_UnitOrderedSpell(ent));
}

/* Sets the button's engaged, and its active where the client must not light it: what runs by a move of its own the client
 * lights by itself, as that button's active is the running move's ability. */
void G_LightCommandButton(edict_t *ent, uint32_t code, ability_t const *ability, gameCommandButton_t *button) {
    button->active = (uint8_t)GetAbilityIndex(ability ? ability->proc : NULL);
    button->engaged = 0;
    if (!ability || button->research) return;
    button->engaged = unit_engaged(ent, code, ability);
    if (ability->proc == CAbilityMove && S_UnitOrderedSpell(ent)) button->active = UINT8_MAX;
}

/* Fix (#3330): with several units selected the card frames what any unit of the active group does: Stop and Hold Position
 * for two Footmen of which one holds (input-ally-panel.j, s25), Gather and Stop for two Peasants of which one is in the
 * mine (input-mine-select.j). Ours asked the active one alone, and the client lit Move or Attack by the first of all
 * selected units it knows, whatever its type, so for more than one unit the server says it all. */
void G_LightGroupButtons(edict_t *const *units, uint32_t count, gameCommandButton_t *buttons, uint8_t button_count) {
    FOR_LOOP(i, button_count) {
        gameCommandButton_t *const button = buttons + i;
        ability_t const *const ability = button->research ? NULL : FindAbilityForCommand(button->command);
        uint32_t const code = strlen(button->command) == 4 ? FS_SLKKey(button->command) : 0;
        button->active = UINT8_MAX;
        if (!ability) continue;
        FOR_LOOP(n, count) if (unit_engaged(units[n], code, ability) || unit_runs(units[n], ability)) button->engaged = 1;
    }
}

/* Fix (#3343): Bladestorm's button is off the card while the Blademaster whirls (input-own-buff.j, stage 11: 5 s into
 * it, the cooldown reset at 2 s). Ours kept it, bright. Returns how many buttons are left. */
uint8_t G_HideRunningSpells(edict_t *ent, gameCommandButton_t *buttons, uint8_t count) {
    uint8_t left = 0;
    if (!S_UnitWhirls(ent)) return count;
    FOR_LOOP(i, count) {
        cstring_t const command = buttons[i].command;
        abilityitem_t const item = strlen(command) == 4 ? S_AbilityItem(FS_SLKKey(command)) : MAKE(abilityitem_t, 0);
        if (!buttons[i].research && item.ability && item.ability->proc == CAbilityWhirlwind) continue;
        buttons[left++] = buttons[i];
    }
    memset(buttons + left, 0, sizeof(*buttons) * (count - left));
    return left;
}

/* Fix (#3315): 1.29.2 darkens Wind Walk, Divine Shield, Avatar and Chemical Rage while they are on, when it takes no
 * other cast of them (input-own-buff.j). Ours left them bright, and a click did nothing. */
void G_DarkenRunningSpells(edict_t *ent, gameCommandButton_t *buttons, uint8_t count) {
    FOR_LOOP(i, count) {
        if (buttons[i].research || buttons[i].indicator || strlen(buttons[i].command) != 4) continue;
        abilityitem_t const item = S_AbilityItem(FS_SLKKey(buttons[i].command));
        abilityCall_t const call = { .item = &item };
        if (item.ability && S_AbilityMessage(ent, A_SPELL_RUNNING, &call)) buttons[i].disabled = 1;
    }
}

/* Fix (#2139): under a net and Entangling Roots 1.29.2 darkens Build and what S_BindBarsAbility names, and under roots
 * Attack too (input-held-cards.j). Blink stays bright, and its click is refused with a message. Ours left all bright. */
void G_DarkenHeldWork(edict_t *ent, gameCommandButton_t *buttons, uint8_t count) {
    if (!S_BindBarsWork(ent)) return;
    FOR_LOOP(i, count) {
        cstring_t const command = buttons[i].command;
        abilityitem_t const item = strlen(command) == 4 ? S_AbilityItem(FS_SLKKey(command)) : MAKE(abilityitem_t, 0);
        if (buttons[i].research || buttons[i].indicator) continue;
        if (!strcmp(command, STR_CmdBuild) || (S_UnitIsEntanglingRooted(ent) && !strcmp(command, STR_CmdAttack)) ||
            (item.ability && item.ability->proc != CAbilityBlink && S_BindBarsAbility(ent, item.code)))
            buttons[i].disabled = 1;
    }
}
