#ifdef BZ_TESTS

/* What a script's target order on a spell does (issue #3065). 1.29.2, measured with point-order-unit.j,
 * spell-order-forms.j and spell-order-targets.j (tools/parity/probes): a unit the spell takes gets a target order. For
 * any other widget a spell that takes a point gets a point order at the widget's place, and a spell that takes units
 * alone refuses. Both publish their issued event ahead of CHANNEL. The engine refused every point spell at a widget and
 * published the order behind the cast's own events. */

#include "t_utils.h"
#include "../units/script_order.h"

void CM_ProcessPathJobs(uint32_t work_budget);

#define SSA(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SSA_GAP 300.0f    // world units; the widget from the caster, inside every Rng1 below
#define SSA_FAR 900.0f    // world units; a widget the caster has to walk to
#define SSA_FOE 1u        // player number; hostile to player 0

/* Stock-shaped rows: the targs, range and data 1.29.2's AbilityData has for them, without cost or cooldown. */
static char const ssa_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y25;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataD1\"\nC;X11;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AHfs\"\nC;X2;K\"AHfs\"\nC;X3;K1\nC;X4;K\"ground,enemy,neutral,friend,structure,self,tree,debris\"\n"
    "C;X5;K500\nC;X6;K200\nC;X7;K15\nC;X9;K0.33\nC;X10;K1\n"
    "C;X1;Y3;K\"AOsh\"\nC;X2;K\"AOsh\"\nC;X3;K1\nC;X4;K\"ground,structure,enemy,neutral\"\nC;X5;K500\nC;X6;K125\n"
    "C;X7;K75\n"
    "C;X1;Y4;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K\"ground,air,organic,friend,enemy\"\nC;X5;K500\nC;X7;K200\n"
    "C;X1;Y5;K\"ANdc\"\nC;X2;K\"ANdc\"\nC;X3;K1\nC;X4;K\"air,ground,organic,nonhero\"\nC;X5;K500\n"
    "C;X7;K\"commoner\"\n"
    "C;X1;Y6;K\"AUdr\"\nC;X2;K\"AUdr\"\nC;X3;K1\nC;X4;K\"air,ground,player,nonhero,vuln,invu\"\nC;X5;K500\nC;X7;K0.33\n"
    "C;X1;Y7;K\"Adev\"\nC;X2;K\"Adev\"\nC;X3;K1\nC;X4;K\"ground,nonhero,enemy,organic,neutral\"\nC;X5;K500\nC;X7;K5\n"
    "C;X1;Y8;K\"Advc\"\nC;X2;K\"Advc\"\nC;X3;K1\nC;X7;K1\n"
    "C;X1;Y9;K\"Afzy\"\nC;X2;K\"Afzy\"\nC;X3;K1\nC;X4;K\"air,ground,self\"\nC;X5;K500\nC;X7;K0.4\nC;X8;K\"Bfzy\"\n"
    "C;X1;Y10;K\"Arpb\"\nC;X2;K\"Arpb\"\nC;X3;K1\nC;X4;K\"ground,air,friend,self,organic,vuln,invu\"\nC;X5;K250\n"
    "C;X6;K700\nC;X7;K25\nC;X8;K\"Brpb\"\n"
    "C;X1;Y11;K\"Alam\"\nC;X2;K\"Alam\"\nC;X3;K1\nC;X4;K\"structure,player\"\n"
    "C;X1;Y12;K\"Avng\"\nC;X2;K\"Avng\"\nC;X3;K1\nC;X4;K\"air,ground,dead\"\nC;X5;K600\nC;X7;K1\n"
    "C;X1;Y13;K\"ACbf\"\nC;X2;K\"ACbf\"\nC;X3;K1\nC;X4;K\"ground,air\"\nC;X5;K500\nC;X6;K150\nC;X7;K50\n"
    "C;X1;Y14;K\"ANdo\"\nC;X2;K\"ANdo\"\nC;X3;K1\nC;X4;K\"air,ground,nonhero,organic\"\nC;X5;K500\nC;X7;K40\n"
    "C;X8;K\"BNdo,BNdi\"\n"
    "C;X1;Y15;K\"ACls\"\nC;X2;K\"Alsh\"\nC;X3;K1\nC;X4;K\"ground,friend,enemy,neutral\"\nC;X5;K500\nC;X6;K160\n"
    "C;X7;K20\nC;X8;K\"Blsh\"\n"
    "C;X1;Y16;K\"ANse\"\nC;X2;K\"ANse\"\nC;X3;K1\nC;X4;K\"air,ground,friend,invu,vuln,self\"\nC;X6;K1400\n"
    "C;X8;K\"BNss\"\n"
    "C;X1;Y17;K\"AEbl\"\nC;X2;K\"AEbl\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K99999\nC;X7;K1050\n"
    "C;X1;Y18;K\"Asdg\"\nC;X2;K\"Asds\"\nC;X3;K1\nC;X4;K\"ground,structure,debris,enemy,neutral\"\nC;X5;K0\nC;X7;K100\n"
    "C;X1;Y19;K\"AUcs\"\nC;X2;K\"AUcs\"\nC;X3;K1\nC;X4;K\"ground,air\"\nC;X5;K500\nC;X6;K100\nC;X7;K75\n"
    "C;X1;Y20;K\"ACfd\"\nC;X2;K\"ANfd\"\nC;X3;K1\nC;X4;K\"air,ground,nonhero,structure,ancient,nonancient\"\nC;X5;K500\n"
    "C;X7;K0.25\nC;X9;K1\n"
    "C;X1;Y21;K\"ANrc\"\nC;X2;K\"ANrc\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K1000\nC;X6;K900\nC;X7;K\"ANin\"\nC;X9;K2\n"
    "C;X1;Y22;K\"Ashs\"\nC;X2;K\"Ashs\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\nC;X5;K800\nC;X8;K\"Bshs\"\n"
    "C;X1;Y23;K\"Arpl\"\nC;X2;K\"Arpl\"\nC;X3;K1\nC;X4;K\"ground,air,friend,self,organic,vuln,invu\"\nC;X5;K250\n"
    "C;X6;K700\nC;X7;K10\nC;X8;K\"Brpl\"\n"
    "C;X1;Y24;K\"Arpm\"\nC;X2;K\"Arpm\"\nC;X3;K1\nC;X4;K\"ground,air,friend,self,organic,vuln,invu\"\nC;X5;K250\n"
    "C;X6;K700\nC;X8;K\"Brpm\"\nC;X9;K3\n"
    "C;X1;Y25;K\"ACfr\"\nC;X2;K\"AEfn\"\nC;X3;K1\nC;X4;K\"tree\"\nC;X5;K800\nC;X6;K200\nC;X7;K3\nC;X11;K\"efon\"\n"
    "E\n";
static char const ssa_profile[] =
    "[AHfs]\nOrder=flamestrike\n[AOsh]\nOrder=shockwave\n[AHhb]\nOrder=holybolt\n[ANdc]\nOrder=darkconversion\n"
    "[AUdr]\nOrder=darkritual\n[Adev]\nOrder=devour\n[Afzy]\nOrder=frenzy\nOrderOn=frenzyon\n"
    "[Arpb]\nOrder=replenish\nOrderon=replenishon\n[Alam]\nOrder=sacrifice\n"
    "[Avng]\nOrder=Vengeance\nOrderon=Vengeanceon\n[ACbf]\nOrder=breathoffire\n[ANdo]\nOrder=doom\n"
    "[ACls]\nOrder=lightningshield\n[AEbl]\nOrder=blink\n[Asdg]\nOrder=selfdestruct\n"
    "[AUcs]\nOrder=carrionswarm\n[Arpl]\nOrder=replenishlife\n[Arpm]\nOrder=replenishmana\n[ACfr]\nOrder=forceofnature\n";

static UnitData_t const ssa_human = { .race = "human", .castPoint = 0.4f, .castBackSwing = 0.5f };
static UnitData_t const ssa_quick = { .race = "human" }, ssa_commoner = { .race = "commoner" };
static UnitData_t const ssa_creep = { .race = "creeps" };
static UnitBalance_t const ssa_footman = { .level = 2, .maxHealth = 400 };
static UnitBalance_t const ssa_ghoul = { .level = 2, .maxHealth = 400, .type = "undead" };
static UnitBalance_t const ssa_ogre = { .level = 7, .maxHealth = 400 };

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *target; } ssaWorld_t;

static edict_t *ssa_unit(uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(SSA('h', 'f', 'o', 'o'), x, 0.0f);
    unit->spawn_time = G_Time(); unit->s.player = player; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->collision = 16.0f; unit->runtime.acquisition_range = 0.0f;
    unit->health.value = 200.0f; unit->health.max_value = 400.0f;
    unit->mana.value = 100.0f; unit->mana.max_value = 200.0f;
    unit->data.UnitBalance = &ssa_footman; unit->data.UnitData = &ssa_human;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

static ssaWorld_t ssa_begin(UnitAbilities_t const *spells, uint32_t player, float gap) {
    ssaWorld_t w = { .rows = parse_slk_string(ssa_abilities) };
    reset_entities(); setup_test_world(); level.time = 1000;
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ssa_profile));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    level.alliances[0][1] = level.alliances[1][0] = 0;
    w.caster = ssa_unit(0, 0.0f);
    w.caster->data.UnitAbilities = spells;
    w.target = ssa_unit(player, gap);
    return w;
}

static void ssa_end(ssaWorld_t *w) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", w->old), free_slk_rows(w->rows);
}

/* The queue index of the first `type` event of `unit` from `from` on, or UINT32_MAX for none. */
static uint32_t ssa_event(edict_t const *unit, EVENTTYPE type, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == type) return i;
    return UINT32_MAX;
}

/* Orders `order` at `target` by script: 't' for a target order, 'p' for a point order at the target's place, '-' when
 * it is refused, which publishes nothing. '?' for anything else. */
static char ssa_order(edict_t *caster, cstring_t order, edict_t *target) {
    uint32_t const from = level.events.write;
    vec2_t const at = target->s.origin2;
    bool const taken = G_ScriptTargetOrder(caster, G_OrderId(order), target);
    uint32_t const aimed = ssa_event(caster, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from);
    uint32_t const place = ssa_event(caster, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, from);
    uint32_t const chan = ssa_event(caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from);
    vec2_t point;
    if (!taken) return aimed == UINT32_MAX && place == UINT32_MAX && chan == UINT32_MAX ? '-' : '?';
    if (G_GetCurrentOrderId(caster) != G_OrderId(order)) return '?';
    if (MIN(aimed, place) > chan) return '?'; /* the order's event comes first */
    if (aimed != UINT32_MAX) return place == UINT32_MAX && G_GetIssuedOrderTarget(caster) == target ? 't' : '?';
    if (place == UINT32_MAX || G_GetIssuedOrderTarget(caster) || !G_GetIssuedOrderPoint(caster, &point)) return '?';
    return Vector2_distance(&point, &at) < 1.0f ? 'p' : '?';
}

/* One order in a fresh world. `dress` gives the target what the case is about, or is NULL. */
static char ssa_case(cstring_t spells, cstring_t order, uint32_t player, void (*dress)(edict_t *target)) {
    UnitAbilities_t const list = { .abilList = spells };
    ssaWorld_t w = ssa_begin(&list, player, SSA_GAP);
    char how;
    if (dress) dress(w.target);
    how = ssa_order(w.caster, order, w.target);
    ssa_end(&w);
    return how;
}

static char ssa_self_case(cstring_t spells, cstring_t order) {
    UnitAbilities_t const list = { .abilList = spells };
    ssaWorld_t w = ssa_begin(&list, SSA_FOE, SSA_FAR);
    char const how = ssa_order(w.caster, order, w.caster);
    ssa_end(&w);
    return how;
}

static void ssa_invulnerable(edict_t *unit) { G_SetUnitFlag(unit, UNIT_FLAG_INVULNERABLE, true); }
static void ssa_flyer(edict_t *unit) { unit->targtype = TARG_AIR; }
static void ssa_villager(edict_t *unit) { unit->data.UnitData = &ssa_commoner; }
static void ssa_undead(edict_t *unit) { unit->data.UnitBalance = &ssa_ghoul; }
static void ssa_level_seven(edict_t *unit) { unit->data.UnitBalance = &ssa_ogre; }
static void ssa_ogre_lord(edict_t *unit) { unit->data.UnitBalance = &ssa_ogre; unit->data.UnitData = &ssa_creep; }
static void ssa_tree(edict_t *unit) {
    unit->svflags &= ~SVF_MONSTER, unit->targtype = TARG_TREE;
    G_AddDestructable(unit);
}

TEST(wc3_script_spell_aims, a_point_spell_at_a_widget_is_a_point_order) {
    T_EQ(ssa_case("AHfs", "flamestrike", SSA_FOE, NULL), 'p');
    T_EQ(ssa_case("AHfs", "flamestrike", 0, NULL), 'p');
    T_EQ(ssa_case("AHfs", "flamestrike", SSA_FOE, ssa_invulnerable), 'p');
    T_EQ(ssa_case("AHfs", "flamestrike", SSA_FOE, ssa_flyer), 'p');
    T_EQ(ssa_case("AHfs", "flamestrike", SSA_FOE, ssa_tree), 'p');
    T_EQ(ssa_case("AEbl", "blink", SSA_FOE, NULL), 'p');
    T_EQ(ssa_self_case("AHfs", "flamestrike"), 'p');
    /* ANse has no profile order; 1.29.2 takes 852572 in every form and the engine took none. */
    T_EQ(ssa_case("ANse", "spellshieldaoe", 0, NULL), 'p');
    /* ANdp has no profile order either; 1.29.2 casts it on "darkportal" (#3154, summon-spots.j). */
    T_EQ(ssa_case("ANdp", "darkportal", 0, NULL), 'p');
}

/* Shockwave takes units and points: a unit of its list is the target, any other widget gives its place. */
TEST(wc3_script_spell_aims, a_unit_outside_the_list_gives_its_place) {
    T_EQ(ssa_case("AOsh", "shockwave", SSA_FOE, NULL), 't');
    T_EQ(ssa_case("AOsh", "shockwave", SSA_FOE, ssa_invulnerable), 'p');
    T_EQ(ssa_case("AOsh", "shockwave", SSA_FOE, ssa_flyer), 'p');
    T_EQ(ssa_case("AOsh", "shockwave", SSA_FOE, ssa_tree), 'p');
    T_EQ(ssa_case("Asdg", "selfdestruct", SSA_FOE, NULL), 't');
    T_EQ(ssa_case("Asdg", "selfdestruct", 0, NULL), 'p');
    T_EQ(ssa_case("Asdg", "selfdestruct", SSA_FOE, ssa_invulnerable), 'p');
    T_EQ(ssa_case("Asdg", "selfdestruct", SSA_FOE, ssa_flyer), 'p');
    T_EQ(ssa_case("Asdg", "selfdestruct", SSA_FOE, ssa_tree), 'p');
    T_EQ(ssa_self_case("Asdg", "selfdestruct"), 'p');
}

/* A cast whose effect kills its caster is cut: 1.29.2's Kaboom! fires ENDCAST and no FINISH, and no order is left. */
TEST(wc3_script_spell_aims, a_cast_that_kills_its_caster_fires_no_finish) {
    UnitAbilities_t const list = { .abilList = "Asdg" };
    FOR_LOOP(quick, 2) {
        ssaWorld_t w = ssa_begin(&list, SSA_FOE, SSA_GAP);
        uint32_t const from = level.events.write;
        if (quick) w.caster->data.UnitData = &ssa_quick;
        T_ASSERT(G_ScriptTargetOrder(w.caster, G_OrderId("selfdestruct"), w.caster));
        FOR_LOOP(f, 10) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        T_ASSERT(M_IsDead(w.caster));
        T_ASSERT(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_ENDCAST, from) != UINT32_MAX);
        T_EQ(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_FINISH, from), UINT32_MAX);
        ssa_end(&w);
    }
}

/* A spell that needs a target ordered without one: 1.29.2 fires the issued event, stops the unit and casts nothing. */
TEST(wc3_script_spell_aims, an_order_without_a_target_fires_its_event) {
    UnitAbilities_t const list = { .abilList = "AHhb" };
    ssaWorld_t w = ssa_begin(&list, SSA_FOE, SSA_GAP);
    uint32_t const from = level.events.write;
    T_ASSERT(G_ScriptImmediateOrder(w.caster, G_OrderId("holybolt")));
    T_ASSERT(ssa_event(w.caster, EVENT_PLAYER_UNIT_ISSUED_ORDER, from) != UINT32_MAX);
    T_EQ(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from), UINT32_MAX);
    T_EQ(G_GetCurrentOrderId(w.caster), 0);
    ssa_end(&w);
}

/* A spell that takes units alone still refuses one outside its list, and a move or smart never becomes a point. */
TEST(wc3_script_spell_aims, a_unit_spell_still_refuses) {
    T_EQ(ssa_case("AHhb", "holybolt", 0, NULL), 't');
    T_EQ(ssa_case("AHhb", "holybolt", 0, ssa_invulnerable), '-');
    T_EQ(ssa_case("AHhb", "flamestrike", SSA_FOE, NULL), '-');
}

/* The cast stays where the target stood at the order: 1.29.2's Flame Strike and ward landed there while the Footman
 * walked 850 away (point-order-unit.j, rounds 1 and 4). */
TEST(wc3_script_spell_aims, the_cast_does_not_follow_the_unit) {
    UnitAbilities_t const list = { .abilList = "AHfs" };
    ssaWorld_t w = ssa_begin(&list, SSA_FOE, SSA_FAR);
    uint32_t const from = level.events.write;
    uint32_t effect = UINT32_MAX;
    T_EQ(ssa_order(w.caster, "flamestrike", w.target), 'p');
    w.target->s.origin2.y = w.target->s.origin.y = 800.0f;
    gi.LinkEntity(w.target);
    for (int i = 0; i < 60 && effect == UINT32_MAX; i++) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        effect = ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_EFFECT, from);
    }
    T_ASSERT(effect != UINT32_MAX);
    T_ASSERT(w.caster->s.origin2.x > SSA_FAR - 500.0f - 64.0f);
    T_FEQ(w.caster->s.origin2.y, 0.0f, 32.0f);
    ssa_end(&w);
}

/* A cast with nothing to wait for ends inside its order and takes the order with it, at a unit, at a widget's place and
 * at a point. The engine published the order once the cast had ended, and the caster kept it for good. */
TEST(wc3_script_spell_aims, a_cast_over_at_once_ends_its_order) {
    UnitAbilities_t const list = { .abilList = "AOsh" };
    vec2_t const point = { SSA_GAP, 0.0f };
    FOR_LOOP(i, 3) {
        ssaWorld_t w = ssa_begin(&list, SSA_FOE, SSA_GAP);
        uint32_t const from = level.events.write, shock = G_OrderId("shockwave");
        bool held = false;
        w.caster->data.UnitData = &ssa_quick;
        if (i == 1) ssa_invulnerable(w.target);
        T_ASSERT(i == 2 ? G_ScriptPointOrder(w.caster, shock, &point, &held) : G_ScriptTargetOrder(w.caster, shock, w.target));
        uint32_t const own = ssa_event(w.caster, i ? EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER : EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from);
        T_ASSERT(own < ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from));
        T_ASSERT(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_ENDCAST, from) != UINT32_MAX);
        T_EQ(G_GetIssuedOrderId(w.caster), shock);
        T_EQ(G_GetCurrentOrderId(w.caster), 0);
        ssa_end(&w);
    }
}

TEST(wc3_script_spell_aims, a_dead_caster_orders_nothing) {
    UnitAbilities_t const list = { .abilList = "AHfs" };
    ssaWorld_t w = ssa_begin(&list, SSA_FOE, SSA_GAP);
    T_ASSERT(!G_ScriptTargetOrder(w.caster, G_OrderId("flamestrike"), NULL));
    T_ASSERT(!G_ScriptTargetOrder(NULL, G_OrderId("flamestrike"), w.target));
    G_SetHealth(w.caster, 0.0f);
    w.caster->die(w.caster, w.caster);
    T_EQ(ssa_order(w.caster, "flamestrike", w.target), '-');
    ssa_end(&w);
}

/* Dark Conversion takes the races DataA names, Dark Ritual the undead, Devour a creep of any owner up to the level of
 * its DataA and only for a caster with a Devour Cargo to hold it. The engine took any unit, and looked at the level only
 * of Neutral Hostile's. */
TEST(wc3_script_spell_aims, what_a_victim_has_to_be) {
    T_EQ(ssa_case("ANdc", "darkconversion", SSA_FOE, NULL), '-');
    T_EQ(ssa_case("ANdc", "darkconversion", SSA_FOE, ssa_villager), 't');
    T_EQ(ssa_case("ANdc", "darkconversion", 0, ssa_villager), 't');
    T_EQ(ssa_case("AUdr", "darkritual", 0, NULL), '-');
    T_EQ(ssa_case("AUdr", "darkritual", 0, ssa_undead), 't');
    T_EQ(ssa_case("AUdr", "darkritual", SSA_FOE, ssa_undead), '-');
    T_EQ(ssa_case("Adev,Advc", "devour", SSA_FOE, NULL), 't');
    T_EQ(ssa_case("Adev,Advc", "devour", SSA_FOE, ssa_ogre_lord), '-');
    T_EQ(ssa_case("Adev,Advc", "devour", PLAYER_NEUTRAL_AGGRESSIVE, ssa_ogre_lord), '-');
    T_EQ(ssa_case("Adev,Advc", "devour", SSA_FOE, ssa_level_seven), 't'); // the Mountain Giant: no creep
    T_EQ(ssa_case("Adev,Advc", "devour", PLAYER_NEUTRAL_PASSIVE, NULL), 't');
    T_EQ(ssa_case("Adev,Advc", "devour", 0, NULL), '-');
    T_EQ(ssa_case("Adev", "devour", SSA_FOE, NULL), '-');
}

/* Doom asks its list, which names no side: 1.29.2 doomed an own and a neutral Footman. Lightning Shield's creep list
 * names friends and not the caster. */
TEST(wc3_script_spell_aims, the_side_is_the_lists) {
    T_EQ(ssa_case("ANdo", "doom", SSA_FOE, NULL), 't');
    T_EQ(ssa_case("ANdo", "doom", 0, NULL), 't');
    T_EQ(ssa_self_case("ANdo", "doom"), '-');
    T_EQ(ssa_self_case("AUcs", "carrionswarm"), 't');
    T_EQ(ssa_case("ACls", "lightningshield", 0, NULL), 't');
    T_EQ(ssa_self_case("ACls", "lightningshield"), '-');
}

/* Breath of Frost answers "breathoffrost", not the "breathoffire" its profile names; at a unit it breathes at the unit's
 * place, a point order, as its cone does (#3095). Finger of Death, whose profiles name no order, answers "fingerofdeath"
 * (finger-of-death.j, #3177), at a unit of its own side and at itself too. The Acolyte refuses the "sacrifice" its profile
 * names (its own is "requestsacrifice", #3075), and the Avatar's Vengeance takes no script order in any form. Rain of
 * Chaos and the Wand of Shadowsight, whose profiles name none either, answer their own name (order-names.j, #3261). */
TEST(wc3_script_spell_aims, orders_1_29_2_binds_otherwise) {
    UnitAbilities_t const lists[] = { { .abilList = "Alam" }, { .abilList = "Avng" } };
    cstring_t const orders[] = { "sacrifice", "Vengeance" };
    T_EQ(ssa_case("ACfd", "fingerofdeath", SSA_FOE, NULL), 't');
    T_EQ(ssa_case("ACfd", "fingerofdeath", 0, NULL), 't');
    T_EQ(ssa_self_case("ACfd", "fingerofdeath"), 't');
    T_EQ(ssa_case("ANrc", "rainofchaos", SSA_FOE, NULL), 'p');
    T_EQ(ssa_case("Ashs", "shadowsight", SSA_FOE, NULL), 't');
    T_EQ(ssa_case("ACbf", "breathoffrost", SSA_FOE, NULL), 'p');
    T_EQ(ssa_case("ACbf", "breathoffire", SSA_FOE, NULL), '-');
    FOR_LOOP(i, 2) {
        ssaWorld_t w = ssa_begin(&lists[i], 0, SSA_GAP);
        T_ASSERT(!G_ScriptImmediateOrder(w.caster, G_OrderId(orders[i])));
        ssa_end(&w);
    }
}

/* Frenzy and Replenish take no target: the order without one casts. The engine asked for a unit. */
TEST(wc3_script_spell_aims, frenzy_and_replenish_take_no_target) {
    UnitAbilities_t const lists[] = { { .abilList = "Afzy" }, { .abilList = "Arpb" } };
    cstring_t const orders[] = { "frenzy", "replenish" };
    T_EQ(ssa_self_case("Afzy", "frenzy"), '-');
    T_EQ(ssa_case("Arpb", "replenish", 0, NULL), '-');
    FOR_LOOP(i, 2) {
        ssaWorld_t w = ssa_begin(&lists[i], 0, SSA_GAP);
        uint32_t const from = level.events.write;
        T_ASSERT(G_ScriptImmediateOrder(w.caster, G_OrderId(orders[i])));
        T_ASSERT(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from) != UINT32_MAX);
        FOR_LOOP(f, 30) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (i) T_FEQ(w.target->health.value, 225.0f, 1.0f);
        else T_ASSERT(unit_findstatus(w.caster, SSA('B', 'f', 'z', 'y')) != NULL);
        ssa_end(&w);
    }
}

/* The three Replenish spells take effect inside their order, whatever the caster's cast point, and hold its backswing
 * (spell-order-targets.j row 32, heal-steps.j). They waited out the cast point. */
TEST(wc3_script_spell_aims, replenish_takes_effect_inside_its_order) {
    UnitAbilities_t const lists[] = { { .abilList = "Arpb" }, { .abilList = "Arpl" }, { .abilList = "Arpm" } };
    cstring_t const orders[] = { "replenish", "replenishlife", "replenishmana" };
    FOR_LOOP(i, 3) {
        ssaWorld_t w = ssa_begin(&lists[i], 0, SSA_GAP);
        uint32_t const from = level.events.write;
        T_ASSERT(G_ScriptImmediateOrder(w.caster, G_OrderId(orders[i])));
        T_ASSERT(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_EFFECT, from) != UINT32_MAX);
        T_EQ(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_FINISH, from), UINT32_MAX);
        T_EQ(G_GetCurrentOrderId(w.caster), G_OrderId(orders[i]));
        FOR_LOOP(f, 6) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        T_ASSERT(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_FINISH, from) != UINT32_MAX);
        ssa_end(&w);
    }
}

/* Force of Nature at a place without a tree: 1.29.2 answers true and raises the point order, CHANNEL, FINISH and ENDCAST
 * inside the call, no CAST and no EFFECT, and no order is left (point-order-unit.j round 22). It was refused. */
TEST(wc3_script_spell_aims, force_of_nature_without_a_tree_casts_nothing) {
    UnitAbilities_t const list = { .abilList = "ACfr" };
    vec2_t const point = { SSA_GAP, 0.0f };
    FOR_LOOP(i, 2) {
        ssaWorld_t w = ssa_begin(&list, SSA_FOE, SSA_GAP);
        uint32_t const from = level.events.write, force = G_OrderId("forceofnature");
        float const mana = w.caster->mana.value;
        bool held = false;
        T_ASSERT(i ? G_ScriptPointOrder(w.caster, force, &point, &held) : G_ScriptTargetOrder(w.caster, force, w.target));
        uint32_t const order = ssa_event(w.caster, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, from);
        uint32_t const chan = ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from);
        uint32_t const done = ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_FINISH, from);
        T_ASSERT(order < chan && chan < done && done < ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_ENDCAST, from));
        T_ASSERT(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_ENDCAST, from) != UINT32_MAX);
        T_EQ(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_CAST, from), UINT32_MAX);
        T_EQ(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_EFFECT, from), UINT32_MAX);
        T_EQ(G_GetCurrentOrderId(w.caster), 0);
        T_FEQ(w.caster->mana.value, mana, 0.01f);
        ssa_end(&w);
    }
}

/* Kaboom! at a place a unit stands on: 1.29.2's Goblin gives up beside it, alive, its order over within 2.2 s of a walk
 * of 300 (spell-order-rest.j rows 0, 1 and 8). It kept the order and stood there for good. */
TEST(wc3_script_spell_aims, kaboom_gives_up_at_an_occupied_place) {
    UnitAbilities_t const list = { .abilList = "Asdg" };
    ssaWorld_t w = ssa_begin(&list, 0, SSA_GAP);
    uint32_t const from = level.events.write, blast = G_OrderId("selfdestruct");
    uint32_t frames = 0;
    w.caster->collision = 32.0f, w.target->collision = 31.0f;
    w.caster->s.model = w.target->s.model = 1; /* a unit without a model blocks nobody (IS_HOLLOW) */
    gi.LinkEntity(w.caster), gi.LinkEntity(w.target);
    T_EQ(ssa_order(w.caster, "selfdestruct", w.target), 'p');
    for (; frames < 40 && G_GetCurrentOrderId(w.caster) == blast; frames++) {
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536); /* the walk round the unit needs its path */
    }
    T_ASSERT(frames < 30);
    T_ASSERT(!M_IsDead(w.caster));
    T_EQ(G_GetCurrentOrderId(w.caster), 0);
    T_EQ(ssa_event(w.caster, EVENT_PLAYER_UNIT_SPELL_CHANNEL, from), UINT32_MAX);
    T_ASSERT(Vector2_distance(&w.caster->s.origin2, &w.target->s.origin2) < 100.0f);
    ssa_end(&w);
}

#endif
