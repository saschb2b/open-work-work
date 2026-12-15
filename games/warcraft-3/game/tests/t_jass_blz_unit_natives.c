#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_blz_unit_natives, selectable_and_local_z_for_stock_units) {
    setup_test_world();
    /* A raised flat patch distinguishes ground elevation from local fly height. */
    war3mapVertex_t *vertices = world.map->vertices;
    vertices[0] = vertices[1] = vertices[world.map->width] = vertices[world.map->width + 1] =
        (war3mapVertex_t){ .accurate_height = 8468, .level = 2 };
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit foot = CreateUnit(Player(0), 'hfoo', 32.0, 32.0, 0.0)\n"
        "  local unit farm = CreateUnit(Player(0), 'hhou', 400.0, 100.0, 0.0)\n"
        "  local unit gryphon = CreateUnit(Player(0), 'hgry', 64.0, 64.0, 0.0)\n"
        "  call BJassAssert(BlzIsUnitSelectable(foot), \"Footman is selectable\")\n"
        "  call BJassAssert(BlzIsUnitSelectable(farm), \"Farm is selectable\")\n"
        "  call ShowUnit(foot, false)\n"
        "  call BJassAssert(BlzIsUnitSelectable(foot), \"hidden Footman still returns true\")\n"
        "  call ShowUnit(foot, true)\n"
        "  call UnitAddAbility(foot, 'Aloc')\n"
        "  call BJassAssert(BlzIsUnitSelectable(foot), \"Locust leaves the native flag true\")\n"
        "  call PauseUnit(foot, true)\n"
        "  call BJassAssert(BlzIsUnitSelectable(foot), \"paused Footman still returns true\")\n"
        "  call BJassAssert(not BlzIsUnitSelectable(null), \"null is not selectable\")\n"
        "  call BJassAssert(BlzGetUnitZ(foot) > 0.0, \"the fixture has elevated ground\")\n"
        "  call BJassAssert(BlzGetLocalUnitZ(foot) == 0.0, \"ground unit local Z is zero\")\n"
        /* The fixture provides the Gryphon type without its authored moveHeight. */
        "  call SetUnitFlyHeight(gryphon, 240.0, 0.0)\n"
        "  call BJassAssert(BlzGetLocalUnitZ(gryphon) == 240.0, \"Gryphon local Z is its fly height\")\n"
        "  call SetUnitFlyHeight(gryphon, 123.0, 0.0)\n"
        "  call BJassAssert(BlzGetLocalUnitZ(gryphon) == 123.0, \"local height follows a fly height change\")\n"
        "  call BJassAssert(BlzGetLocalUnitZ(null) == 0.0, \"null local height is zero\")\n"
        "  call KillUnit(foot)\n"
        "  call BJassAssert(BlzIsUnitSelectable(foot), \"the retained corpse handle still returns true\")\n"
        "endfunction\n"));
}

static void bu_run_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        G_RunEntities();
        G_RunEvents();
        jass_runevents(level.vm);
    }
}

static bool bu_jass_ok(void) {
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "Blz unit natives JASS assertion: %s\n", jass_rterror_message(level.vm));
    return false;
}

TEST(wc3_jass_blz_unit_natives, cancel_timed_life_expires_live_and_paused_timers) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    level.time = FRAMETIME;
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit canceled = null\n"
        "  unit held = null\n"
        "  unit expires = null\n"
        "  unit permanent = null\n"
        "  integer deaths = 0\n"
        "  integer sequence = 0\n"
        "endglobals\n"
        "function on_death takes nothing returns nothing\n"
        "  local unit u = GetTriggerUnit()\n"
        "  call BJassAssert(IsUnitType(u, UNIT_TYPE_DEAD), \"death sees dead state\")\n"
        "  call BJassAssert(GetUnitState(u, UNIT_STATE_LIFE) == 0.0, \"death sees zero HP\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(u) == 0, \"death sees no active order\")\n"
        "  set deaths = deaths + 1\n"
        "  if u == canceled then\n"
        "    set sequence = sequence * 10 + 1\n"
        "  endif\n"
        "endfunction\n"
        "function on_unit_death takes nothing returns nothing\n"
        "  set sequence = sequence * 10 + 2\n"
        "endfunction\n"
        "function later takes nothing returns nothing\n"
        "  call BJassAssert(IsUnitType(expires, UNIT_TYPE_DEAD), \"normal expiry still kills\")\n"
        "  call BJassAssert(not IsUnitType(permanent, UNIT_TYPE_DEAD), \"unit without a timer survives\")\n"
        "  call BJassAssert(deaths == 3, \"no repeated death at the canceled deadlines\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local trigger u = CreateTrigger()\n"
        "  set canceled = CreateUnit(Player(0), 'hfoo', 100.0, 100.0, 0.0)\n"
        "  set held = CreateUnit(Player(0), 'hfoo', 240.0, 100.0, 0.0)\n"
        "  set expires = CreateUnit(Player(0), 'hpea', 100.0, 240.0, 0.0)\n"
        "  set permanent = CreateUnit(Player(0), 'hfoo', 240.0, 240.0, 0.0)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddAction(t, function on_death)\n"
        "  call TriggerRegisterUnitEvent(u, canceled, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(u, function on_unit_death)\n"
        "  call UnitApplyTimedLife(canceled, 'BTLF', 0.8)\n"
        "  call UnitApplyTimedLife(held, 'BTLF', 0.8)\n"
        "  call UnitApplyTimedLife(expires, 'BTLF', 0.8)\n"
        "  call UnitPauseTimedLife(held, true)\n"
        "  call BJassAssert(IssuePointOrder(canceled, \"move\", 560.0, 100.0), \"move was active before cancellation\")\n"
        "  call BlzUnitCancelTimedLife(canceled)\n"
        "  call BJassAssert(deaths == 1 and IsUnitType(canceled, UNIT_TYPE_DEAD), \"cancellation kills inside the native\")\n"
        "  call BJassAssert(sequence == 12, \"player death then unit death inside cancellation\")\n"
        "  call BJassAssert(IsUnitType(canceled, UNIT_TYPE_SUMMONED), \"death preserves the summoned type\")\n"
        "  call BlzUnitCancelTimedLife(held)\n"
        "  call BJassAssert(deaths == 2 and IsUnitType(held, UNIT_TYPE_DEAD), \"paused timed life still cancels\")\n"
        "  call BlzUnitCancelTimedLife(canceled)\n"
        "  call UnitAddType(permanent, UNIT_TYPE_SUMMONED)\n"
        "  call BlzUnitCancelTimedLife(permanent)\n"
        "  call BlzUnitCancelTimedLife(null)\n"
        "  call BJassAssert(deaths == 2 and not IsUnitType(expires, UNIT_TYPE_DEAD), \"no other unit died before expiry\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    bu_run_frames(12);
    jass_callbyname(level.vm, "later", true);
    jass_runevents(level.vm);
    T_ASSERT(bu_jass_ok());
}

static char const bu_attack_script[] =
    "globals\n"
    "  unit array attackers\n"
    "  unit array victims\n"
    "  integer array swings\n"
    "  integer array hits\n"
    "  unit mover = null\n"
    "  unit chaser = null\n"
    "  unit point = null\n"
    "  unit far_target = null\n"
    "endglobals\n"
    "function swing takes nothing returns nothing\n"
    "  local unit u = GetAttacker()\n"
    "  local integer i = 0\n"
    "  if u == attackers[1] then\n"
    "    set i = 1\n"
    "  elseif u == attackers[2] then\n"
    "    set i = 2\n"
    "  elseif u != attackers[0] then\n"
    "    return\n"
    "  endif\n"
    "  set swings[i] = swings[i] + 1\n"
    "  if i < 2 and swings[i] == 1 then\n"
    "    call BJassAssert(GetUnitCurrentOrder(u) == OrderId(\"attack\"), \"direct order active at swing\")\n"
    "    call BlzUnitInterruptAttack(u)\n"
    "    call BJassAssert(GetUnitCurrentOrder(u) == 0, \"interrupt clears direct swing order immediately\")\n"
    "  endif\n"
    "endfunction\n"
    "function hit takes nothing returns nothing\n"
    "  local unit u = GetEventDamageSource()\n"
    "  local integer i = 0\n"
    "  if u == attackers[1] then\n"
    "    set i = 1\n"
    "  elseif u == attackers[2] then\n"
    "    set i = 2\n"
    "  elseif u != attackers[0] then\n"
    "    return\n"
    "  endif\n"
    "  call BJassAssert(i == 2 or swings[i] > 1, \"the canceled swing deals no damage\")\n"
    "  set hits[i] = hits[i] + 1\n"
    "endfunction\n"
    "function pair takes integer i, real x, real y returns nothing\n"
    "  local trigger start = CreateTrigger()\n"
    "  local trigger impact = CreateTrigger()\n"
    "  set attackers[i] = CreateUnit(Player(0), 'hfoo', 100.0, y, 0.0)\n"
    "  set victims[i] = CreateUnit(Player(1), 'hfoo', x, y, 180.0)\n"
    "  call PauseUnit(victims[i], true)\n"
    "  call TriggerRegisterUnitEvent(start, victims[i], EVENT_UNIT_ATTACKED)\n"
    "  call TriggerAddAction(start, function swing)\n"
    "  call TriggerRegisterUnitEvent(impact, victims[i], EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(impact, function hit)\n"
    "endfunction\n"
    "function verify_attacks takes nothing returns nothing\n"
    "  call BJassAssert(swings[0] >= 2 and hits[0] >= 1, \"melee acquires again before the canceled cooldown would end\")\n"
    "  call BJassAssert(swings[1] >= 2 and hits[1] >= 1, \"ranged acquires again before the canceled cooldown would end\")\n"
    "  call BJassAssert(swings[2] == 1 and hits[2] == 1, \"the control swing follows normal cadence\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(attackers[2]) == OrderId(\"attack\"), \"control is recovering from the hit\")\n"
    "  call BlzUnitInterruptAttack(attackers[2])\n"
    "  call BJassAssert(GetUnitCurrentOrder(attackers[2]) == OrderId(\"attack\"), \"interruption during recovery leaves order\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set far_target = CreateUnit(Player(1), 'hfoo', 750.0, 615.0, 0.0)\n"
    "  call PauseUnit(far_target, true)\n"
    "  call pair(0, 160.0, -350.0)\n"
    "  call pair(1, 350.0, 60.0)\n"
    "  call pair(2, 160.0, 475.0)\n"
    "  set mover = CreateUnit(Player(0), 'hfoo', -400.0, -150.0, 0.0)\n"
    "  set chaser = CreateUnit(Player(0), 'hfoo', 250.0, 615.0, 0.0)\n"
    "  set point = CreateUnit(Player(0), 'hfoo', -400.0, 320.0, 0.0)\n"
    "endfunction\n"
    "function begin_orders takes nothing returns nothing\n"
    "  call BJassAssert(IssuePointOrder(mover, \"move\", -700.0, -150.0), \"move accepted\")\n"
    "  call BlzUnitInterruptAttack(mover)\n"
    "  call BJassAssert(GetUnitCurrentOrder(mover) == OrderId(\"move\"), \"unrelated move continues\")\n"
    "  call BJassAssert(IssuePointOrder(point, \"attack\", -750.0, 320.0), \"attack-move accepted\")\n"
    "  call BlzUnitInterruptAttack(point)\n"
    "  call BJassAssert(GetUnitCurrentOrder(point) == OrderId(\"attack\"), \"point attack-move continues\")\n"
    "  call BJassAssert(IssueTargetOrder(chaser, \"attack\", far_target), \"chase accepted\")\n"
    "  call BlzUnitInterruptAttack(chaser)\n"
    "  call BJassAssert(GetUnitCurrentOrder(chaser) == 0, \"direct chase is canceled\")\n"
    "  call BlzUnitInterruptAttack(null)\n"
    "  call BJassAssert(IssueTargetOrder(attackers[0], \"attack\", victims[0]), \"melee order accepted\")\n"
    "  call BJassAssert(IssueTargetOrder(attackers[1], \"attack\", victims[1]), \"ranged order accepted\")\n"
    "  call BJassAssert(IssueTargetOrder(attackers[2], \"attack\", victims[2]), \"control order accepted\")\n"
    "endfunction\n";

/* Stock Footman and Rifleman damage points and cooldowns, on the fixture's Footman model. */
static void bu_arm_attackers(void) {
    static UnitWeapons_t const bu_weapons = { .attacksEnabled = 1 };
    FILTER_EDICTS(ent, ent->inuse && ent->unit_state) {
        ent->targtype = TARG_GROUND;
        if (ent->s.player != 0) continue;
        bool const ranged = ent->s.origin2.y == 60.0f;
        ent->data.UnitWeapons = &bu_weapons;
        ent->unit_state->attack1 = (unitAttack_t){
            .type = ATK_NORMAL, .weapon = ranged ? WPN_MISSILE : WPN_NORMAL,
            .range = ranged ? 400.0f : 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
            .damageBase = 20, .damagePoint = ranged ? 0.17f : 0.5f,
            .cooldown = ranged ? 1.5f : 1.35f, .projectile.speed = 900,
        };
        ent->runtime.acquisition_range = ranged ? 400.0f : 110.0f;
    }
}

TEST(wc3_jass_blz_unit_natives, interrupt_cuts_chase_and_windup_but_preserves_other_orders) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    level.time = FRAMETIME;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(run_test_jass_reforged(bu_attack_script));
    if (jass_rterror_pending(level.vm)) return;
    bu_arm_attackers();
    float const reaction_delay = game.constants.reactionDelay;
    game.constants.reactionDelay = 0.0f;
    jass_callbyname(level.vm, "begin_orders", true);
    jass_runevents(level.vm);
    game.constants.reactionDelay = reaction_delay;
    bool const ok = bu_jass_ok();
    T_ASSERT(ok);
    if (!ok) return;
    bu_run_frames(12);
    jass_callbyname(level.vm, "verify_attacks", true);
    jass_runevents(level.vm);
    T_ASSERT(bu_jass_ok());
}
#endif
