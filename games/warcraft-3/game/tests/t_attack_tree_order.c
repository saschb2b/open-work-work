#ifdef BZ_TESTS
/*
 * t_attack_tree_order.c - only a weapon whose targets list "tree" attacks one (#3008). Measured in 1.29.2
 * (attack-tree-order.j, input-order-targets.txt): a Footman, an Archer and a Glaive Thrower without Impaling Bolt take
 * an attack order at a tree as an attack-move to it, and so does a Mortar Team with the tree inside its minimum range.
 * A Peasant and a Ghoul cut it with their second attack. Ours had every armed unit chop trees down with its first one.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define ATT_TREE_TREE 64u    // UnitWeapons target flags
#define ATT_TREE_GROUND 2u

static UnitWeapons_t att_tree_one = { .attacksEnabled = 1 }, att_tree_both = { .attacksEnabled = 3 },
                     att_tree_siege = { .attacksEnabled = 1, .minimumAttackRange = 250 };

static void att_tree_noop_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void att_tree_noop_unicast(edict_t *ent) { (void)ent; }

static void att_tree_setup(void) {
    reset_entities();
    setup_test_world();
    G_SetFormationOn(-1, true);
    edict_t *clent = &g_edicts[0];
    clent->inuse = true, clent->client->connected = true, clent->client->ps.number = 0;
    memset(&clent->client->menu, 0, sizeof(clent->client->menu));
}

/* A selected unit of Player 0 whose first attack reaches `first` and whose second, if any, `second`. */
static edict_t *att_tree_unit(float x, UnitWeapons_t const *weapons, uint32_t first, uint32_t second) {
    edict_t *ent = alloc_test_unit(FS_SLKKey("hfoo"), x, 0.0f);
    ent->s.player = 0, ent->svflags |= SVF_MONSTER, ent->movetype = MOVETYPE_STEP, ent->targtype = TARG_GROUND;
    ent->stand = unit_stand, ent->think = monster_think, ent->unitinfo.MoveSpeed = 270;
    ent->data.UnitWeapons = weapons;
    ent->unit_state->attack1.type = ATK_NORMAL, ent->unit_state->attack1.weapon = WPN_NORMAL;
    ent->unit_state->attack1.targetsAllowed = first;
    ent->unit_state->attack2.type = second ? ATK_NORMAL : ATK_NONE, ent->unit_state->attack2.weapon = WPN_NORMAL;
    ent->unit_state->attack2.targetsAllowed = second;
    unit_stand(ent);
    gi.LinkEntity(ent);
    G_SelectEntity(g_edicts[0].client, ent);
    return ent;
}

static edict_t *att_tree_tree(float x) {
    static DestructableData_t const data = { .file = "Doodads/Terrain/LordaeronTree/LordaeronTree0.mdx" };
    edict_t *tree = G_Spawn();
    tree->class_id = FS_SLKKey("LTlt"), tree->data.DestructableData = &data;
    G_AddDestructable(tree);
    tree->health.value = tree->health.max_value = 50, tree->targtype = TARG_TREE;
    tree->s.origin.x = x, tree->s.origin.y = 0.0f;
    gi.LinkEntity(tree);
    return tree;
}

/* The attack orders the unit was given since `first`: at `target`, or at the point (x, y) without one. */
static uint32_t att_tree_heard(uint32_t first, edict_t const *unit, edict_t const *target, float x, float y) {
    uint32_t heard = 0;
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != unit || (uint32_t)event->value != G_OrderId("attack")) continue;
        if (target) heard += event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && event->source == target;
        else heard += event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER && event->has_point &&
                 event->point.x == x && event->point.y == y;
    }
    return heard;
}

TEST(wc3_attack_tree_order, a_weapon_without_tree_takes_it_as_an_attack_move) {
    att_tree_setup();
    edict_t *foot = att_tree_unit(0, &att_tree_one, ATT_TREE_GROUND, 0), *tree = att_tree_tree(400);
    uint32_t const first = level.events.write;
    T_ASSERT(G_IssueUnitTargetOrder(foot, "attack", tree, false, 0));
    T_EQ(att_tree_heard(first, foot, NULL, 400, 0), 1u);
    T_EQ(att_tree_heard(first, foot, tree, 0, 0), 0u);
    T_ASSERT(foot->goalentity != tree && foot->orders->attackmove_waypoint != NULL);
    T_EQ(G_ScriptCurrentOrderId(foot), G_OrderId("attack"));
}

TEST(wc3_attack_tree_order, the_attack_that_lists_tree_cuts_it) {
    att_tree_setup();
    edict_t *peasant = att_tree_unit(0, &att_tree_both, ATT_TREE_GROUND, ATT_TREE_TREE), *tree = att_tree_tree(400);
    uint32_t const first = level.events.write;
    T_ASSERT(G_IssueUnitTargetOrder(peasant, "attack", tree, false, 0));
    T_EQ(att_tree_heard(first, peasant, tree, 0, 0), 1u);
    T_ASSERT(peasant->goalentity == tree);
    T_ASSERT(S_AttackWeapon(peasant, tree) == &peasant->unit_state->attack2);
    /* weapsOn without the second attack leaves the first, which cuts no trees */
    peasant->data.UnitWeapons = &att_tree_one;
    T_ASSERT(!S_AttackCanTarget(peasant, tree));
}

/* The minimum range of 250 runs from the Mortar Team's collision edge to the middle of the tree (attack-tree-group.j:
 * a point order at 276, the tree itself from 284 on); ours measured to the 4x4-cell trunk, so from 346 on only. */
TEST(wc3_attack_tree_order, a_tree_inside_the_minimum_range_is_an_attack_move) {
    static float const at[] = { 130, 276, 284, 336, 600 };
    pathTex_t *trunk = gi.MemAlloc(sizeof(*trunk) + 16 * sizeof(color32_t));
    memset(trunk, 0, sizeof(*trunk) + 16 * sizeof(color32_t));
    trunk->width = trunk->height = 4;
    FOR_LOOP(i, 16) trunk->map[i] = (color32_t){ 0, 0, 255, 255 };
    FOR_LOOP(i, sizeof(at) / sizeof(*at)) {
        att_tree_setup();
        edict_t *mortar = att_tree_unit(0, &att_tree_siege, ATT_TREE_GROUND | ATT_TREE_TREE, 0);
        edict_t *tree = att_tree_tree(at[i]);
        uint32_t const first = level.events.write;
        mortar->collision = 32.0f, tree->pathtex = trunk;
        T_ASSERT(G_IssueUnitTargetOrder(mortar, "attack", tree, false, 0));
        T_EQ(att_tree_heard(first, mortar, tree, 0, 0), i >= 2);
        T_EQ(att_tree_heard(first, mortar, NULL, at[i], 0), i < 2);
        tree->pathtex = NULL;
    }
    gi.MemFree(trunk);
}

/* The Attack button on a tree 400 away with the ground at (390, 20) under the cursor. With a Peasant beside him the
 * Footman attack-moves to the tree: 1.29.2's takes the Peasant's target order and then stands there with it for good
 * (input-order-targets.txt, s41), which is left out. */
TEST(wc3_attack_tree_order, the_attack_button_sends_those_without_tree_to_the_click) {
    FOR_LOOP(mixed, 2) {
        att_tree_setup();
        edict_t *clent = &g_edicts[0], *foot = att_tree_unit(0, &att_tree_one, ATT_TREE_GROUND, 0);
        edict_t *tree = att_tree_tree(400);
        edict_t *peasant = mixed ? att_tree_unit(64, &att_tree_both, ATT_TREE_GROUND, ATT_TREE_TREE) : NULL;
        void (*old_write)(pfWriteType_t, void const *) = gi.Write;
        void (*old_unicast)(edict_t *) = gi.unicast;
        uint32_t const first = level.events.write;
        char number[16];
        snprintf(number, sizeof(number), "%u", (unsigned)tree->s.number);
        gi.Write = att_tree_noop_write, gi.unicast = att_tree_noop_unicast;
        G_ClientCommand(clent, 2, (cstring_t[]){ "button", "CmdAttack" });
        G_ClientCommand(clent, 5, (cstring_t[]){ "select", number, "at", "390", "20" });
        gi.Write = old_write, gi.unicast = old_unicast;
        T_EQ(att_tree_heard(first, foot, NULL, mixed ? 400 : 390, mixed ? 0 : 20), 1u);
        T_ASSERT(foot->goalentity != tree);
        if (peasant) T_EQ(att_tree_heard(first, peasant, tree, 0, 0), 1u);
        T_NULL(clent->client->menu.on_entity_selected);
    }
}
#endif
