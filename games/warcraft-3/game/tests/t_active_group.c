#ifdef BZ_TESTS
/* #3330: which of the selected units owns the card and the portrait, and what that card frames, measured in 1.29.2 with
 * tools/parity/probes/input-ally-panel.j, stages s20 to s25. A unit added alone, by a script or a Shift-click, leaves the
 * active one active, where ours went to the first of the panel's order; and two Footmen of which one holds have Stop and
 * Hold Position framed, where ours asked the active one alone.
 * See docs/games/warcraft-3/selection-and-control.md, "Focused Unit In A Multi-Selection". */
#include "t_utils.h"
#include "../hud/hud_subgroup_commands.h"
#include "../player/script_selection.h"

#define AGP_FAR 900.0f // world units; the way of a unit that is to walk for a while
#define AGP_FRAMES 20u // frames; 2 s, more than a unit needs to turn on the one that hit it

static UnitBalance_t const agp_walks = { .speed = 270 };
/* The panel's order is Paladin, Footman, Peasant, as in 1.29.2. */
static UnitData_t const agp_hero = { .priority = 9 }, agp_soldier = { .priority = 6 }, agp_worker = { .priority = 1 };
static struct {
    gameClient_t *client;
    edict_t *foot[2], *paladin, *peasant;
} agp;

static edict_t *agp_unit(uint32_t class_id, UnitData_t const *data) {
    static float x;
    edict_t *unit = make_combat_unit(class_id, 500, x += 64.0f, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = 0, unit->s.model = 1;
    unit->data.UnitData = data;
    if (!G_UnitIsHero(unit)) unit->data.UnitBalance = &agp_walks;
    if (x > AGP_FAR / 2) x = 0;
    return unit;
}

static void agp_begin(void) {
    reset_entities();
    setup_test_world();
    agp.client = &game.clients[0];
    agp.client->ps.number = 0, agp.client->connected = true;
    g_edicts[0].client = agp.client;
    G_ResetSelectionFocus(agp.client);
    agp.foot[0] = agp_unit(FS_SLKKey("hfoo"), &agp_soldier);
    agp.foot[1] = agp_unit(FS_SLKKey("hfoo"), &agp_soldier);
    agp.paladin = agp_unit(FS_SLKKey("Hpal"), &agp_hero);
    agp.peasant = agp_unit(FS_SLKKey("hpea"), &agp_worker);
}

static void agp_end(void) {
    g_edicts[0].client = NULL;
    reset_entities();
    setup_test_world();
}

static void agp_select(edict_t *unit, bool selected) { G_ScriptSelectUnit(&agp.client->ps, unit, selected); }
static edict_t *agp_main(void) { return G_GetMainSelectedUnit(agp.client); }

/* "select N [N ...] [box] [queue]", as the client's click and marquee send it; queue is Shift. */
static void agp_send(edict_t *a, edict_t *b, bool box, bool shift) {
    char number[2][12];
    cstring_t argv[5] = { "select", number[0] };
    uint32_t argc = 2;
    snprintf(number[0], sizeof(number[0]), "%u", (unsigned)a->s.number);
    if (b) snprintf(number[1], sizeof(number[1]), "%u", (unsigned)b->s.number), argv[argc++] = number[1];
    if (box) argv[argc++] = "box";
    if (shift) argv[argc++] = "queue";
    globals.ClientCommand(&g_edicts[0], argc, argv);
}

TEST(wc3_active_group, a_unit_a_script_adds_leaves_the_first_one_active) {
    edict_t *ordered[3];
    agp_begin();
    agp_select(agp.foot[0], true);
    agp_select(agp.paladin, true);
    agp_select(agp.peasant, true);
    T_EQ(G_GetOrderedSelectedUnits(agp.client, ordered, 3), 3);
    T_ASSERT(ordered[0] == agp.paladin && ordered[1] == agp.foot[0] && ordered[2] == agp.peasant);
    T_EQ(agp_main(), agp.foot[0]);
    agp_select(agp.foot[0], false); /* the panel's first takes over, and keeps it when the Footman comes back */
    agp_select(agp.foot[0], true);
    T_EQ(agp_main(), agp.paladin);
    G_ScriptClearSelection(&agp.client->ps);
    agp_select(agp.peasant, true);
    agp_select(agp.paladin, true);
    T_EQ(agp_main(), agp.peasant);
    /* Of one type the lowest handle acts, whatever the order (#743). */
    G_ScriptClearSelection(&agp.client->ps);
    agp_select(agp.foot[1], true);
    agp_select(agp.paladin, true);
    agp_select(agp.foot[0], true);
    T_EQ(agp_main(), agp.foot[0]);
    agp_end();
}

TEST(wc3_active_group, a_shift_click_leaves_the_active_unit_and_a_box_takes_the_panels_first) {
    agp_begin();
    agp_send(agp.foot[1], NULL, false, false);
    agp_send(agp.paladin, NULL, false, true);
    T_EQ(agp_main(), agp.foot[1]);
    agp_send(agp.peasant, NULL, false, true);
    T_EQ(agp_main(), agp.foot[1]);
    agp_send(agp.foot[0], NULL, false, true);
    T_EQ(agp_main(), agp.foot[0]);
    agp_send(agp.peasant, NULL, false, true); /* another one clicked away changes nothing */
    T_EQ(agp_main(), agp.foot[0]);
    agp_send(agp.foot[0], NULL, false, true);
    agp_send(agp.foot[1], NULL, false, true); /* the active one clicked away: the panel's first */
    T_EQ(agp_main(), agp.paladin);
    agp_send(agp.peasant, NULL, false, false);
    agp_send(agp.foot[0], agp.paladin, true, true);
    T_ASSERT(G_IsEntitySelected(agp.client, agp.peasant));
    T_EQ(agp_main(), agp.paladin);
    agp_end();
}

/* The card's button, with nothing left to the client: it knows the move of one selected unit, not of the group's. */
static bool agp_framed(cstring_t command) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetSelectedCommandButtons(agp.client, agp_main(), buttons, 12);
    FOR_LOOP(i, count) {
        T_EQ(buttons[i].active, UINT8_MAX);
        if (!strcmp(buttons[i].command, command)) return buttons[i].engaged;
    }
    T_ASSERT(!"the button is on the card");
    return false;
}

TEST(wc3_active_group, the_card_frames_what_any_unit_of_the_group_does) {
    vec2_t const far = { AGP_FAR, AGP_FAR };
    agp_begin();
    agp_select(agp.foot[0], true);
    agp_select(agp.foot[1], true);
    T_ASSERT(agp_framed(STR_CmdStop) && !agp_framed(STR_CmdHoldPos) && !agp_framed(STR_CmdMove));
    T_ASSERT(unit_issueimmediateorder(agp.foot[1], "holdposition"));
    T_ASSERT(agp_framed(STR_CmdStop) && agp_framed(STR_CmdHoldPos) && !agp_framed(STR_CmdMove));
    T_ASSERT(unit_issueorder(agp.foot[1], "move", &far));
    T_ASSERT(agp_framed(STR_CmdStop) && !agp_framed(STR_CmdHoldPos) && agp_framed(STR_CmdMove));
    /* A unit of another group has no say, though the client would light its button. */
    T_ASSERT(unit_issueimmediateorder(agp.foot[1], "stop"));
    agp_select(agp.paladin, true);
    T_ASSERT(unit_issueorder(agp.paladin, "move", &far));
    T_EQ(agp_main(), agp.foot[0]);
    T_ASSERT(agp_framed(STR_CmdStop) && !agp_framed(STR_CmdMove));
    agp_end();
}

static void agp_arm(edict_t *unit) {
    static UnitWeapons_t const sword = { .attacksEnabled = 1, .attack1 = { .damageDice = 1 } };
    unit->data.UnitWeapons = &sword;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->targtype = TARG_GROUND;
    unit->runtime.acquisition_range = 500;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 5,
        .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .range = 90.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
}

/* A patrol's fight begins without an order and without a stand, so nothing redrew the card of its group. */
TEST(wc3_active_group, a_new_move_of_any_unit_redraws_the_card) {
    vec2_t const far = { AGP_FAR, 0 };
    bool fights = false;
    agp_begin();
    T_ASSERT(G_TestPushAbilityConfig("[CmdPatrol]\nArt=BTNPatrol.blp\n")); /* a button without a picture is left out */
    edict_t *enemy = make_combat_unit(FS_SLKKey("hfoo"), 500, -AGP_FAR / 2, 0);
    enemy->svflags |= SVF_MONSTER;
    enemy->s.player = PLAYER_NEUTRAL_AGGRESSIVE, enemy->s.model = 1;
    agp_arm(agp.foot[0]), agp_arm(agp.foot[1]), agp_arm(enemy);
    G_PauseUnit(enemy, true);
    agp_select(agp.foot[0], true);
    agp_select(agp.foot[1], true);
    T_ASSERT(unit_issueorder(agp.foot[1], "patrol", &far));
    T_ASSERT(agp_framed(STR_CmdStop) && agp_framed(STR_CmdPatrol) && !agp_framed(STR_CmdAttack));
    agp.client->commands_dirty = false;
    T_Damage(agp.foot[1], enemy, 5.0f);
    FOR_LOOP(i, AGP_FRAMES) {
        if ((fights = agp.foot[1]->currentmove->proc == CAbilityAttack)) break;
        T_ASSERT(!agp.client->commands_dirty); /* it patrols on: the card is as it was */
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    T_ASSERT(fights && agp.client->commands_dirty);
    T_ASSERT(agp_framed(STR_CmdAttack) && !agp_framed(STR_CmdPatrol));
    G_TestPopAbilityConfig();
    agp_end();
}
#endif
