#ifdef BZ_TESTS
/*
 * The command card of a unit that a net, Entangling Roots or the pause of a Purge holds, and the abilities it does not
 * use then (#2139). 1.29.2 darkens its work, Call to Arms and its other form, and under roots Attack too; Avatar stays,
 * and Blink is refused with its button bright (tools/parity/probes/input-held-cards.j, input-held-clicks.j,
 * docs/games/warcraft-3/bound-units.md). Ours left every button bright, and the unit took another form and blinked.
 */
#include "t_bind_fixture.h"

static char const bd_profile[] =
    "[Ahar]\nArt=BTNGatherGold.blp\nButtonpos=3,1\n[Ahrp]\nArt=BTNRepair.blp\nButtonpos=1,1\n"
    "[Ahrl]\nArt=BTNGatherGold.blp\nButtonpos=3,1\n"
    "[Amil]\nArt=BTNCallToArms.blp\nButtonpos=1,2\n[Abrf]\nArt=BTNBearForm.blp\nButtonpos=3,2\nOrder=bearform\n"
    "[AHav]\nArt=BTNAvatar.blp\nButtonpos=3,2\nOrder=avatar\n[AEbl]\nArt=BTNBlink.blp\nButtonpos=1,2\nOrder=blink\n";
static UnitWeapons_t const bd_weapons = { .attacksEnabled = 1, .attack1 = { .damageDice = 1 } };
static uint32_t const bd_holds[] = { 0, BO_NET, BO_ROOTS, BO_PURGE }; /* the first is none */

static bool bd_barred(uint32_t hold) { return hold == BO_NET || hold == BO_ROOTS; }

/* A unit with `list` under `hold`. */
static edict_t *bd_begin(uint32_t class_id, UnitAbilities_t const *list, uint32_t hold) {
    static UnitProfile_t const profile = { .builds = "hhou" };
    edict_t *unit = bo_begin(class_id);
    T_ASSERT(G_TestPushAbilityConfig(bd_profile));
    unit->data.UnitAbilities = list, unit->data.UnitWeapons = &bd_weapons, unit->data.UnitProfile = &profile;
    unit->unit_state->attack1 = bo_blow;
    if (hold) bo_hold(unit, hold);
    return unit;
}

static void bd_end(void) {
    G_TestPopAbilityConfig();
    bo_end();
}

/* Is the button dark? */
static bool bd_dark(edict_t *unit, cstring_t command) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(unit, buttons, 12);
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, command)) return buttons[i].disabled;
    fprintf(stderr, "bind card: %.4s has no button %s\n", (cstring_t)&unit->class_id, command);
    T_ASSERT(!"the unit has the button");
    return false;
}

TEST(wc3_bind_card, a_held_workers_buttons_are_dark) {
    static UnitAbilities_t const list = { .abilList = "Ahar,Ahrp,Amil" };
    static cstring_t const work[] = { "Ahar", "Ahrp", "Amil", STR_CmdBuild };
    static cstring_t const ways[] = { STR_CmdMove, STR_CmdStop, STR_CmdHoldPos };
    FOR_LOOP(i, sizeof(bd_holds) / sizeof(*bd_holds)) {
        edict_t *unit = bd_begin(MAKEFOURCC('h','p','e','a'), &list, bd_holds[i]);
        FOR_LOOP(k, sizeof(work) / sizeof(*work)) T_EQ(bd_dark(unit, work[k]), bd_barred(bd_holds[i]));
        FOR_LOOP(k, sizeof(ways) / sizeof(*ways)) T_ASSERT(!bd_dark(unit, ways[k]));
        T_EQ(bd_dark(unit, STR_CmdAttack), bd_holds[i] == BO_ROOTS);
        bd_end();
    }
}

/* A Ghoul gathers by an ability of its own, as a Shredder does. */
TEST(wc3_bind_card, a_held_ghoul_does_not_gather) {
    static UnitAbilities_t const list = { .abilList = "Ahrl" };
    FOR_LOOP(i, sizeof(bd_holds) / sizeof(*bd_holds)) {
        edict_t *unit = bd_begin(MAKEFOURCC('u','g','h','o'), &list, bd_holds[i]);
        T_EQ(bd_dark(unit, "Ahrl"), bd_barred(bd_holds[i]));
        bd_end();
    }
}

/* The card is drawn again as the hold begins and as it ends. */
TEST(wc3_bind_card, the_buttons_light_up_with_the_holds_end) {
    static UnitAbilities_t const list = { .abilList = "Ahar" };
    FOR_LOOP(i, 2) {
        gameClient_t *client = game.clients;
        edict_t *unit = bd_begin(MAKEFOURCC('h','p','e','a'), &list, 0);
        g_edicts[0].inuse = true, g_edicts[0].client = client;
        client->connected = true, client->ps.number = 0;
        G_SelectEntity(client, unit);
        client->commands_dirty = false;
        bo_hold(unit, i ? BO_ROOTS : BO_NET);
        T_ASSERT(client->commands_dirty);
        bo_run(unit, BO_HELD - 5);
        T_ASSERT(bd_dark(unit, "Ahar"));
        client->commands_dirty = false;
        bo_run(unit, 10);
        T_ASSERT(client->commands_dirty);
        T_ASSERT(!bd_dark(unit, "Ahar"));
        bd_end();
    }
}

TEST(wc3_bind_card, a_held_druid_stays_in_its_form) {
    static UnitAbilities_t const list = { .abilList = "Abrf" };
    uint32_t const form = MAKEFOURCC('A','b','r','f');
    FOR_LOOP(i, sizeof(bd_holds) / sizeof(*bd_holds)) {
        edict_t *unit = bd_begin(MAKEFOURCC('e','d','o','c'), &list, bd_holds[i]);
        T_EQ(bd_dark(unit, "Abrf"), bd_barred(bd_holds[i]));
        T_EQ(S_CastNoTargetSpell(unit, form), !bd_barred(bd_holds[i]));
        bd_end();
    }
}

/* Avatar is no other form. */
TEST(wc3_bind_card, a_held_mountain_king_takes_avatar) {
    static UnitAbilities_t const list = { .abilList = "" };
    uint32_t const avatar = MAKEFOURCC('A','H','a','v');
    FOR_LOOP(i, sizeof(bd_holds) / sizeof(*bd_holds)) {
        edict_t *unit = bd_begin(MAKEFOURCC('H','m','k','g'), &list, bd_holds[i]);
        unit->unit_state->ranks[0] = MAKE(heroability_t, .code = avatar, .level = 1);
        T_ASSERT(!bd_dark(unit, "AHav"));
        T_ASSERT(S_CastNoTargetSpell(unit, avatar));
        bd_end();
    }
}

/* Nor in Purge's pause. */
TEST(wc3_bind_card, a_held_warden_does_not_blink) {
    static UnitAbilities_t const list = { .abilList = "" };
    uint32_t const blink = MAKEFOURCC('A','E','b','l');
    vec2_t const there = { 400.0f, 0.0f };
    FOR_LOOP(i, sizeof(bd_holds) / sizeof(*bd_holds)) {
        edict_t *unit = bd_begin(MAKEFOURCC('E','w','a','r'), &list, bd_holds[i]);
        unit->unit_state->ranks[0] = MAKE(heroability_t, .code = blink, .level = 1);
        T_ASSERT(!bd_dark(unit, "AEbl"));
        T_EQ(S_CastPointTargetSpell(unit, blink, &there), !bd_holds[i]);
        bd_end();
    }
}

/* The Town Hall's bell passes a held Peasant by. */
TEST(wc3_bind_card, a_held_peasant_is_not_called_to_arms) {
    static UnitAbilities_t const list = { .abilList = "Amil" }, bell = { .abilList = "Amic" };
    FOR_LOOP(i, sizeof(bd_holds) / sizeof(*bd_holds)) {
        edict_t *unit = bd_begin(MAKEFOURCC('h','p','e','a'), &list, bd_holds[i]);
        edict_t *hall = bo_unit(MAKEFOURCC('h','t','o','w'), 0, 600.0f, 0.0f);
        hall->data.UnitAbilities = &bell, hall->think = NULL;
        T_EQ(S_MilitiaTargetOrder(unit, "militia", hall), !bd_barred(bd_holds[i]));
        bd_end();
    }
}
#endif
