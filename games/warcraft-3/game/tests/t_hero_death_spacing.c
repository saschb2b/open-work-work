#ifdef BZ_TESTS
#include "t_utils.h"
#include "../units/hero_death.h"

/* The last two lines of the 1.29.2 control coincide only when the scripted copy has two spaces. */
TEST(wc3_hero_death_message, only_the_death_notice_adds_a_space_after_the_name) {
    setup_test_world();
    gameClient_t *reader = game.clients;
    reader->ps.number = reader->ps.color = 0;
    reader->ps.race = kPlayerRaceHuman;
    reader->connected = true;
    reader->ps.stats[PLAYERSTATE_OBSERVER] = 0;
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    hero->s.player = 0;
    G_InitUnitState(hero);
    G_RenameUnit(hero, &hero->unit_state->proper_name, "Ballador the Bright");
    G_RenameUnit(hero, &hero->unit_state->name, "Paladin");
    hero->unit_state->hero.level = 1;
    cstring_t normal = "|cffff0303Ballador the Bright|r the Paladin (level 1) has fallen.";
    UI_ShowText(G_GetPlayerEntityByNumber(0), NULL, normal, 30);
    T_STREQ(reader->message.lines[0].text, normal);
    G_HeroDeathMessage(hero);
    T_STREQ(reader->message.lines[0].text, "|cffff0303Ballador the Bright|r  the Paladin (level 1) has fallen.");
}
#endif
