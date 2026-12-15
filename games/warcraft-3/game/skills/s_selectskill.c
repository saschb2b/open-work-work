#include "s_skills.h"

/* Both research clicks and submenu commands used to replace the card after every rank. Learning
 * dirties the card, so let its existing refresh draw the next ranks until the last point is spent. */
void S_SelectHeroSkill(edict_t *clent, uint32_t code) {
    gameClient_t *client = clent->client;
    edict_t *hero = G_GetMainSelectedUnit(client);
    G_HeroLearnSkill(hero, code);
    if (client->menu.cmdbutton == S_SelectHeroSkill && G_UnitIsHero(hero) && hero->unit_state->hero.skillpoints)
        return;
    Get_Commands_f(clent);
}

void ui_selectskill(gameClient_t *client) {
    edict_t *ent = G_GetMainSelectedUnit(client);
    cstring_t abils;

    if (!ent || !G_UnitIsHero(ent) || !ent->data.UnitAbilities) {
        return;
    }
    abils = ent->data.UnitAbilities->heroAbilList;
    if (!abils) {
        return;
    }
    PARSE_LIST(abils, abil, parse_segment) {
        uint32_t abilcode = 0;
        uint32_t next_level = 0;
        uint32_t required_level = 0;
        heroSkillState_t state;
        gameCommandButton_t button;

        if (strlen(abil) != 4) {
            continue;
        }
        memcpy(&abilcode, abil, sizeof(abilcode));
        state = G_HeroSkillState(ent, abilcode, &next_level, &required_level);
        /* Player-wide availability suppresses learning as well as later use. */
        if (state == HERO_SKILL_ABSENT || state == HERO_SKILL_DISABLED || state == HERO_SKILL_MAXED) {
            continue;
        }
        if (!G_BuildCommandButton(ent, abil, true, next_level, &button)) {
            continue;
        }
        button.number = next_level;
        /* Researchbuttonpos defaults to 0,0 when the ability omits it. */
        if (button.x == 255 || button.y == 255) button.x = button.y = 0;
        if (state != HERO_SKILL_AVAILABLE) {
            button.disabled = 1;
        }
        if (state == HERO_SKILL_LEVEL_LOCKED) {
            char line[64];
            snprintf(line, sizeof(line), "|cffffcc00Requires: Level %u|r", (unsigned)required_level);
            UI_AppendTooltipRequirement(&button, line, false);
        }
        UI_WriteCommandButtonFrame(&button);
    }
    UI_AddCommandButton(STR_CmdCancel);
    UI_WriteTooltipFrame();
}

BZ_COMMAND_PROC(AbilitySelectSkill) {
    UI_WRITE_LAYER(clent, ui_selectskill, LAYER_COMMANDBAR);
    clent->client->menu.cmdbutton = S_SelectHeroSkill;
    clent->client->menu.refresh = AbilitySelectSkill_Command;
}
