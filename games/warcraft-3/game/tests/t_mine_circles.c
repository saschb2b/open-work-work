#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"

/* Issue #3087: only a Haunted Gold Mine bound to a Gold Mine took its rune circles along. 1.29.2 takes those of a mine
 * a script made on open ground too, when it is removed and when it dies (input-mine-circles.j). */
static slkTestData_t *mci_rows, *mci_old;

static void mci_install(void) {
    static char const abilities[] =
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
        "C;X7;K\"Rng1\"\n"
        "C;Y2;X1;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K5\nC;X6;K200\n"
        "C;Y3;X1;K\"Agl2\"\nC;X2;K\"Agl2\"\nE\n";
    reset_entities();
    setup_test_world();
    mci_rows = parse_slk_string(abilities);
    mci_old = G_SetSLKRows("AbilityData", mci_rows);
}

static void mci_restore(void) {
    G_SetSLKRows("AbilityData", mci_old);
    free_slk_rows(mci_rows);
}

/* Circles that still stand: a dying one plays its Death and is freed after it. */
static uint32_t mci_circles(void) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == MAKEFOURCC('A','b','g','m') && ent->resources > 0 &&
                  !(ent->svflags & SVF_MONSTER)) count++;
    return count;
}

static edict_t *mci_unit(uint32_t type) {
    edict_t *unit = NULL;
    char src[256];
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "  call CreateUnit(Player(0), '%.4s', 0.0, 0.0, 270.0)\nendfunction\n", (cstring_t)&type);
    T_ASSERT(run_test_jass(src));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == type) unit = ent;
    T_NOT_NULL(unit);
    level.started = level.scriptsStarted = true;
    return unit;
}

static void mci_script(cstring_t call) {
    char src[512];
    snprintf(src, sizeof(src),
             "function main takes nothing returns nothing\n"
             "  local group g = CreateGroup()\n"
             "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
             "  call %s\n"
             "endfunction\n", call);
    T_ASSERT(run_test_jass(src));
}

static void mci_ticks(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

TEST(wc3_mine_circles, a_removed_script_made_mine_takes_its_circles_along) {
    mci_install();
    edict_t *mine = mci_unit(MAKEFOURCC('u','g','o','l'));
    G_RunFrame();
    T_ASSERT(mine && !G_GetMineOverlay(mine)); /* no Gold Mine under it, so no overlay record */
    T_EQ(mci_circles(), 5u);
    mci_script("RemoveUnit(FirstOfGroup(g))");
    G_RunFrame();
    T_EQ(mci_circles(), 0u);
    mci_restore();
}

/* With a Gold Mine under it and without: the circles last for the ruin's UnitData.death and go with its decay. */
TEST(wc3_mine_circles, a_killed_mine_keeps_its_circles_until_its_death_time_is_over) {
    static UnitData_t const data = { .id = MAKEFOURCC('u','g','o','l'), .death = 0.35f,
                                     .deathType = UNIT_DEATH_TYPE_DECAY };
    FOR_LOOP(bound, 2) {
        mci_install();
        level.time = 1000;
        edict_t *mine = mci_unit(MAKEFOURCC('u','g','o','l'));
        if (!mine) return;
        mine->data.UnitData = &data;
        if (bound) {
            static UnitAbilities_t const gold = { .abilList = "Agld" };
            edict_t *base = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
            base->data.UnitAbilities = &gold;
            base->resources = 1000;
            base->health.value = base->health.max_value = 1000;
            T_ASSERT(S_MineOverlayBind(mine, base));
        }
        mci_ticks(1);
        T_EQ(mci_circles(), 5u);
        mci_script("KillUnit(FirstOfGroup(g))");
        T_ASSERT(M_IsDead(mine));
        mci_ticks(3);
        T_EQ(mci_circles(), 5u);
        mci_ticks(1);
        T_ASSERT(mine->inuse); /* the ruin decays for StructureDecayTime */
        T_EQ(mci_circles(), 0u);
        mci_restore();
    }
}

TEST(wc3_mine_circles, a_dying_mine_that_is_removed_takes_its_circles_along) {
    mci_install();
    edict_t *mine = mci_unit(MAKEFOURCC('u','g','o','l'));
    mci_ticks(1);
    if (!mine) return;
    mci_script("KillUnit(FirstOfGroup(g))");
    G_FreeEdict(mine);
    T_EQ(mci_circles(), 0u);
    mci_restore();
}

TEST(wc3_mine_circles, the_circles_come_and_go_with_the_ability) {
    mci_install();
    edict_t *farm = mci_unit(MAKEFOURCC('h','p','e','a'));
    mci_ticks(1);
    if (!farm) return;
    T_EQ(mci_circles(), 0u);
    mci_script("UnitAddAbility(FirstOfGroup(g), 'Abgm')");
    mci_ticks(1);
    T_EQ(mci_circles(), 5u);
    mci_script("UnitRemoveAbility(FirstOfGroup(g), 'Abgm')");
    T_EQ(mci_circles(), 0u);
    mci_ticks(2);
    T_EQ(mci_circles(), 0u);
    mci_restore();
}

/* The first circle lies 200 above the mine's own point, not above the Acolytes' ring 16 up and right of it, and stays
 * there when a script moves the mine. */
TEST(wc3_mine_circles, the_circles_lie_round_the_mines_own_point) {
    mci_install();
    edict_t *mine = mci_unit(MAKEFOURCC('u','g','o','l')), *first = NULL;
    mci_ticks(1);
    if (!mine) return;
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == MAKEFOURCC('A','b','g','m') && ent->resources == 1) first = ent;
    T_NOT_NULL(first);
    if (!first) return;
    vec2_t const at = first->s.origin2;
    T_FEQ(at.x, mine->s.origin2.x, 0.01f);
    T_FEQ(at.y, mine->s.origin2.y + 200.0f, 0.01f);
    mci_script("SetUnitPosition(FirstOfGroup(g), 512.0, 512.0)");
    mci_ticks(1);
    T_ASSERT(mine->s.origin2.x > 400.0f);
    T_EQ(mci_circles(), 5u);
    T_FEQ(first->s.origin2.x, at.x, 0.01f);
    T_FEQ(first->s.origin2.y, at.y, 0.01f);
    mci_restore();
}
#endif
