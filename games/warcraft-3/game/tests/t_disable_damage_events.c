#ifdef BZ_TESTS
#include "t_utils.h"

bool check_jass(cstring_t func);

/* Original hero-effects rounds, shortened to a one-second disable. */
static char const dde_rows[] =
    "ID;PWXL;N;E\nB;X10;Y5;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Dur1\"\nC;X5;K\"Rng1\"\n"
    "C;X6;K\"Area1\"\nC;X7;K\"DataA1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataB1\"\nC;X10;K\"levels\"\n"
    "C;Y2;X1;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K\"ground,enemy\"\nC;X4;K1\nC;X5;K800\nC;X7;K100\nC;X10;K1\n"
    "C;Y3;X1;K\"AOws\"\nC;X2;K\"AOws\"\nC;X3;K\"ground\"\nC;X4;K1\nC;X6;K250\nC;X7;K30\nC;X10;K1\n"
    "C;Y4;X1;K\"AHbn\"\nC;X2;K\"AHbn\"\nC;X3;K\"ground,enemy\"\nC;X4;K1\nC;X5;K800\nC;X8;K\"BHbn\"\nC;X10;K1\n"
    "C;Y5;X1;K\"AOhx\"\nC;X2;K\"AOhx\"\nC;X3;K\"ground,enemy\"\nC;X4;K1\nC;X5;K800\nC;X7;K99\n"
    "C;X8;K\"BOhx\"\nC;X9;K\"hfoo\"\nC;X10;K1\nE\n";

static char const dde_script[] =
    "globals\n unit caster\n unit victim\n integer hits = 0\n integer zeros = 0\n integer stuns = 0\n boolean valid = true\n"
    "endglobals\n"
    /* #3368 (stun-events.j): a stun's order 851973 at its caster, before a Storm Bolt's damage and after a War Stomp's */
    "function RecordStun takes nothing returns nothing\n"
    " set valid = valid and GetTriggerUnit() == victim and GetOrderTargetUnit() == caster and hits == 1\n"
    " set valid = valid and GetIssuedOrderId() == 851973 and GetUnitCurrentOrder(victim) == 851973\n"
    " set stuns = stuns + 1\nendfunction\n"
    "function RecordDisable takes nothing returns nothing\n"
    " set valid = valid and GetEventDamageSource() == caster and GetTriggerUnit() == victim\n"
    " if GetEventDamage() == 0.0 then\n"
    "  set zeros = zeros + 1\n"
    "  set valid = valid and GetUnitAbilityLevel(victim, 'BPSE') == 0 and GetUnitAbilityLevel(victim, 'BHbn') == 0\n"
    "  set valid = valid and GetUnitAbilityLevel(victim, 'BOhx') == 0\n"
    " elseif GetEventDamage() == 100.0 then\n"
    "  set valid = valid and zeros == 1 and GetUnitAbilityLevel(victim, 'BPSE') == 1\n"
    " else\n"
    "  set valid = valid and GetEventDamage() == 30.0 and zeros == 0 and GetUnitAbilityLevel(victim, 'BPSE') == 0\n"
    " endif\n set hits = hits + 1\nendfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " local trigger o = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(o, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    " call TriggerAddAction(o, function RecordStun)\n"
    " set caster = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
    " set victim = CreateUnit(Player(1), 'hfoo', 100, 0, 0)\n"
    " call SetUnitUserData(caster, 11)\n call SetUnitUserData(victim, 12)\n"
    " call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DAMAGED)\n"
    " call TriggerAddAction(t, function RecordDisable)\nendfunction\n"
    "function Bolt takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 2 and zeros == 1 and stuns == 1, \"bolt\")\nendfunction\n"
    "function Stomp takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 1 and zeros == 0 and stuns == 1, \"stomp\")\nendfunction\n"
    "function Disable takes nothing returns nothing\n call BJassAssert(valid and hits == 1 and zeros == 1, \"disable\")\nendfunction\n"
    "function Expired takes nothing returns nothing\n call BJassAssert(valid and zeros == 2, \"expiry\")\nendfunction\n"
    "function OneZero takes nothing returns nothing\n call BJassAssert(valid and zeros == 1, \"one zero\")\nendfunction\n";

/* An enemy's spell on the Footman: its buff, the check once it has hit, and whether he was on a walk. */
typedef struct { cstring_t name, buff, check; bool walks; } ddeCast_t;

static void dde_cast(ddeCast_t cast) {
    static UnitAbilities_t const abilities = { .abilList = "AHtb,AOws,AHbn,AOhx" };
    cstring_t const name = cast.name, buff = cast.buff, check = cast.check;
    edict_t *caster = NULL, *target = NULL;
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(dde_rows), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(dde_script));
    FILTER_EDICTS(unit, unit->inuse && unit->user_data == 11) caster = unit;
    FILTER_EDICTS(unit, unit->inuse && unit->user_data == 12) target = unit;
    T_ASSERT(caster && target);
    if (caster && target) {
        caster->data.UnitAbilities = &abilities;
        caster->mana.value = caster->mana.max_value = 500;
        target->targtype = TARG_GROUND;
        target->unit_state->defense_type = 0;
        target->health.value = target->health.max_value = 500;
        if (cast.walks) T_ASSERT(G_IssuePointOrderById(target, G_OrderId("move"), &MAKE(vec2_t, 500.0f, 0.0f)));
        bool const stomp = !strcmp(name, "AOws");
        /* Only a unit that is left without an order has the closing zero (stun-events.j, #3368). */
        cstring_t const end = stomp || cast.walks ? "OneZero" : "Expired";
        T_ASSERT(stomp ? S_CastNoTargetSpell(caster, FS_SLKKey(name)) :
                         S_CastUnitTargetSpell(caster, FS_SLKKey(name), target));
        FILTER_EDICTS(ent, ent->inuse && ent->owner == caster && ent->movetype == MOVETYPE_FLYMISSILE)
            ent->currentmove->endfunc(ent);
        T_ASSERT(S_UnitHasStatus(target, FS_SLKKey(buff)));
        T_ASSERT(check_jass(check));
        level.time += 1000;
        unit_updatestatuses(target);
        T_ASSERT(!S_UnitHasStatus(target, FS_SLKKey(buff)));
        T_ASSERT(check_jass(end));
        unit_updatestatuses(target);
        T_ASSERT(check_jass(end));
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_disable_events, storm_bolt) { dde_cast(MAKE(ddeCast_t, "AHtb", "Bstu", "Bolt")); }
TEST(wc3_disable_events, storm_bolt_at_a_walker) { dde_cast(MAKE(ddeCast_t, "AHtb", "Bstu", "Bolt", .walks = true)); }
TEST(wc3_disable_events, war_stomp) { dde_cast(MAKE(ddeCast_t, "AOws", "Bstu", "Stomp")); }
TEST(wc3_disable_events, banish) { dde_cast(MAKE(ddeCast_t, "AHbn", "BHbn", "Disable")); }
TEST(wc3_disable_events, hex) { dde_cast(MAKE(ddeCast_t, "AOhx", "BOhx", "Disable")); }

/* The stuns of Cluster Rockets and Inferno close with a zero as well (stun-events.j, scenes 17 and 18). */
TEST(wc3_disable_events, rockets_and_inferno_close_their_stun) {
    static cstring_t const codes[] = { "ANcs", "AUin", "ANin" };
    reset_entities();
    setup_test_world();
    edict_t *caster = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    FOR_LOOP(i, sizeof(codes) / sizeof(*codes)) {
        heroabilitystatus_t stun = { .level = 1 };
        S_DisableSource(&stun, caster, FS_SLKKey(codes[i]));
        T_ASSERT(S_StatusExpirySource(&stun) == caster);
    }
    reset_entities();
}

TEST(wc3_disable_events, script_removal_and_recycled_source_do_not_notify) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(dde_script));
    edict_t *caster = NULL, *target = NULL;
    FILTER_EDICTS(unit, unit->inuse && unit->user_data == 11) caster = unit;
    FILTER_EDICTS(unit, unit->inuse && unit->user_data == 12) target = unit;
    T_ASSERT(caster && target);
    if (caster && target) {
        T_ASSERT(S_DisableEvent(target, caster));
        heroabilitystatus_t *stun = S_SpellApplyStun(target, caster, FS_SLKKey("AHtb"), 1);
        T_NOT_NULL(stun);
        unit_removestatus(target, stun, STATUS_REMOVE_SCRIPT);
        T_ASSERT(check_jass("Disable"));
        T_NOT_NULL(S_SpellApplyStun(target, caster, FS_SLKKey("AHtb"), 1));
        caster->spawn_time++;
        level.time += 1000;
        unit_updatestatuses(target);
        T_ASSERT(check_jass("Disable"));
    }
    reset_entities();
}
#endif
