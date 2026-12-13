/* t_formation_attack_move.c — a player's attack-move keeps formation as a move does (1.29.2, issue #792,
 * docs/games/warcraft-3/formation-movement.md): 3 Footmen, 3 Riflemen and a Knight given one attack-move walked at the
 * group's 270 a second with formation on and stood in the move's slots; with it off the Knight ran at its own 350. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void unit_stand(edict_t *self);
void unit_die(edict_t *self, edict_t *attacker);

#define FA_FOOTMAN_SPEED 270 // world units per second; hfoo's UnitBalance spd
#define FA_PEASANT_SPEED 190 // world units per second; hpea's, the group's slowest

/* A unit of player 0 that walks and stops, as t_formation.c's. */
static edict_t *fa_unit(uint32_t class_id, float x, float speed) {
    edict_t *ent = alloc_test_unit(class_id, x, 0.0f);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ent->s.player = 0;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->unitinfo.MoveSpeed = speed;
    ent->targtype = TARG_GROUND;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static void fa_noop_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void fa_noop_unicast(edict_t *ent) { (void)ent; }

/* Two Footmen and a Peasant selected, a Footman focused; formation back at its default. */
static edict_t *fa_setup(edict_t *units[3]) {
    edict_t *clent = &g_edicts[0];
    setup_test_world();
    G_SetFormationOn(-1, true);
    clent->inuse = true;
    clent->client->connected = true;
    clent->client->ps.number = 0;
    units[0] = fa_unit(MAKEFOURCC('h','f','o','o'), 0.0f, FA_FOOTMAN_SPEED);
    units[1] = fa_unit(MAKEFOURCC('h','f','o','o'), 64.0f, FA_FOOTMAN_SPEED);
    units[2] = fa_unit(MAKEFOURCC('h','p','e','a'), 128.0f, FA_PEASANT_SPEED);
    FOR_LOOP(i, 3) G_SelectEntity(clent->client, units[i]);
    T_ASSERT(G_FocusSelectedUnit(clent->client, units[0]));
    return clent;
}

/* Dispatches one client command line, as the server hands it to the game. */
static void fa_command(edict_t *clent, cstring_t text) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    char buffer[128], *tok;
    cstring_t argv[8];
    uint32_t argc = 0;
    strlcpy(buffer, text, sizeof(buffer));
    for (tok = strtok(buffer, " "); tok && argc < 8; tok = strtok(NULL, " ")) argv[argc++] = tok;
    gi.Write = fa_noop_write, gi.unicast = fa_noop_unicast;
    G_ClientCommand(clent, argc, argv);
    gi.Write = old_write, gi.unicast = old_unicast;
}

/* The Attack button, then a click on the ground: "point X Y", with the words the client adds (queue, formation). */
static void fa_attack_move(edict_t *clent, edict_t *focus, cstring_t point) {
    abilityCall_t call = { .entity = clent };
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gi.Write = fa_noop_write, gi.unicast = fa_noop_unicast;
    T_ASSERT(CAbilityAttack(focus, A_COMMAND, &call));
    gi.Write = old_write, gi.unicast = old_unicast;
    fa_command(clent, point);
}

/* Whether the unit attack-moves toward its point. */
static bool fa_attack_moving(edict_t const *ent) {
    return ent->orders->attackmove_waypoint && ent->goalentity == ent->orders->attackmove_waypoint;
}

/* Whether a unit walks this frame at the group's pace: the Peasant's, whatever its own. */
static bool fa_at_group_pace(edict_t *ent) {
    return fabsf(unit_movedistance(ent) - 10.0f * FA_PEASANT_SPEED / FRAMETIME) < 0.01f;
}

TEST(wc3_formation_attack_move, an_attack_move_keeps_formation_by_default) {
    edict_t *units[3], *clent = fa_setup(units);

    fa_attack_move(clent, units[0], "point 0 900");
    FOR_LOOP(i, 3) {
        T_ASSERT(fa_attack_moving(units[i]));
        T_ASSERT(units[i]->movement->group_move_id != 0);
        T_FEQ(units[i]->movement->group_speed, FA_PEASANT_SPEED, 1.0f);
        T_ASSERT(fa_at_group_pace(units[i]));
    }
    T_EQ(units[0]->movement->group_move_id, units[2]->movement->group_move_id);
}

/* 1.29.2 with the minimap button off: the attack-moving Knight ran 1395 units in 5 s, the Footmen about 1340. */
TEST(wc3_formation_attack_move, with_formation_off_each_unit_attack_moves_at_its_own_speed) {
    edict_t *units[3], *clent = fa_setup(units);

    fa_command(clent, "formation");
    fa_attack_move(clent, units[0], "point 0 900");
    FOR_LOOP(i, 3) {
        T_ASSERT(fa_attack_moving(units[i]));
        T_EQ(units[i]->movement->group_move_id, 0);
        T_FEQ(units[i]->movement->group_speed, 0.0f, 0.001f);
    }
    T_FEQ(unit_movedistance(units[0]), 10.0f * FA_FOOTMAN_SPEED / FRAMETIME, 0.01f);
    G_SetFormationOn(-1, true);
}

/* Alt on the attack-move flips the preference for that order, as on a move. */
TEST(wc3_formation_attack_move, the_word_flips_formation_for_one_attack_move) {
    edict_t *units[3], *clent = fa_setup(units);

    fa_attack_move(clent, units[0], "point 0 900 formation");
    FOR_LOOP(i, 3) T_EQ(units[i]->movement->group_move_id, 0);
    fa_attack_move(clent, units[0], "point 0 600");
    FOR_LOOP(i, 3) T_ASSERT(units[i]->movement->group_move_id != 0);
}

/* 1.29.2's attack-moving group ended in the move's places: the Footmen's front row at the same three points. */
TEST(wc3_formation_attack_move, an_attack_move_stands_the_group_in_the_moves_slots) {
    edict_t *units[3], *clent = fa_setup(units);
    vec2_t slots[3];

    fa_attack_move(clent, units[0], "point 0 900");
    FOR_LOOP(i, 3) slots[i] = units[i]->goalentity->s.origin2;
    fa_command(clent, "smartpoint 0 900"); /* no frame has run: the same units from the same places */
    FOR_LOOP(i, 3) {
        T_FEQ(units[i]->goalentity->s.origin2.x, slots[i].x, 0.5f);
        T_FEQ(units[i]->goalentity->s.origin2.y, slots[i].y, 0.5f);
    }
    T_ASSERT(Vector2_distance(&slots[0], &slots[1]) > units[0]->collision * 2);
}

/* A queued attack-move leg keeps the group it was ordered with once it starts. */
TEST(wc3_formation_attack_move, a_queued_attack_move_keeps_its_group) {
    edict_t *units[3], *clent = fa_setup(units);

    fa_command(clent, "smartpoint 0 300");
    fa_attack_move(clent, units[0], "point 0 900 queue");
    FOR_LOOP(i, 3) {
        T_ASSERT(!fa_attack_moving(units[i]));
        T_ASSERT(G_UnitStartNextQueuedOrder(units[i]));
    }
    /* Checked once all three are on the leg: a member alone on its group's leg walks at its own speed. */
    FOR_LOOP(i, 3) {
        T_ASSERT(fa_attack_moving(units[i]));
        T_ASSERT(units[i]->movement->group_move_id != 0);
        T_ASSERT(fa_at_group_pace(units[i]));
    }
    T_EQ(units[0]->movement->group_move_id, units[1]->movement->group_move_id);
}
#endif
