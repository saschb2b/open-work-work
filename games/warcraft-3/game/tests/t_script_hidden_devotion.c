#ifdef BZ_TESTS
#include "t_utils.h"

#define SHD_AURA MAKEFOURCC('A', 'H', 'a', 'd')
#define SHD_BUFF MAKEFOURCC('B', 'H', 'a', 'd')
#define SHD_SOURCE MAKEFOURCC('H', 'p', 'a', 'l')
#define SHD_RECIPIENT MAKEFOURCC('h', 'f', 'o', 'o')

typedef struct {
    edict_t *source;
    edict_t *recipient;
    slkTestData_t *rows;
    slkTestData_t *old;
} shdFixture_t;

static void shd_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static shdFixture_t shd_setup(void) {
    static char const abilities[] =
        "ID;PWXL;N;EBB;Y2;X6\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Area1\"\n"
        "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K1\nC;Y2;X4;K900\nC;Y2;X5;K1.5\nC;Y2;X6;K\"BHad\"\nE\n";
    reset_entities();
    setup_test_world();
    shdFixture_t fix = { .rows = parse_slk_string(abilities) };
    fix.old = G_SetSLKRows("AbilityData", fix.rows);
    level.time = 100;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit shd_source = null\n"
        "  unit shd_recipient = null\n"
        "endglobals\n"
        "function SHD_HideSource takes nothing returns nothing\n"
        "  call ShowUnit(shd_source, false)\n"
        "endfunction\n"
        "function SHD_ShowSource takes nothing returns nothing\n"
        "  call ShowUnit(shd_source, true)\n"
        "endfunction\n"
        "function SHD_HideRecipient takes nothing returns nothing\n"
        "  call ShowUnit(shd_recipient, false)\n"
        "endfunction\n"
        "function SHD_RemoveSource takes nothing returns nothing\n"
        "  call RemoveUnit(shd_source)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set shd_source = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  set shd_recipient = CreateUnit(Player(0), 'hfoo', 200.0, 0.0, 0.0)\n"
        "endfunction\n"));
    FILTER_EDICTS(unit, unit->inuse) {
        if (unit->class_id == SHD_SOURCE) fix.source = unit;
        if (unit->class_id == SHD_RECIPIENT) fix.recipient = unit;
    }
    T_NOT_NULL(fix.source);
    T_NOT_NULL(fix.recipient);
    if (fix.source) {
        fix.source->unit_state->ranks[0] = MAKE(heroability_t, .code = SHD_AURA, .level = 1);
        S_AuraProviderOwnershipChanged(fix.source);
    }
    return fix;
}

static void shd_tick(edict_t *recipient, uint32_t time, bool active) {
    level.time = time;
    level.framenum++;
    S_UpdateHeroAuraEffects(recipient);
    T_FEQ(S_DevotionArmorBonus(recipient), active ? 1.5f : 0.0f, 0.001f);
    T_EQ(S_UnitHasAuraBuff(recipient, SHD_BUFF), active);
}

static void shd_clear(shdFixture_t const *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

TEST(wc3_script_hidden_devotion, hiding_showing_reloading_and_removing_a_provider) {
    shdFixture_t const fix = shd_setup();
    if (fix.source && fix.recipient) {
        uint32_t const source = fix.source->s.number;
        uint32_t const recipient = fix.recipient->s.number;
        shd_tick(fix.recipient, 700, true);
        shd_call("SHD_HideSource");
        T_ASSERT(fix.source->s.renderfx & RF_HIDDEN);
        shd_tick(fix.recipient, 2200, true);
        shd_tick(fix.recipient, 4200, true);
        cstring_t file = Test_TempPath("script-hidden-devotion.sav");
        T_ASSERT(WriteGame(file));
        shd_call("SHD_ShowSource");
        T_ASSERT(!(fix.source->s.renderfx & RF_HIDDEN));
        T_ASSERT(ReadGame(file));
        T_ASSERT(g_edicts[source].s.renderfx & RF_HIDDEN);
        shd_tick(g_edicts + recipient, 6200, true);
        shd_call("SHD_ShowSource");
        T_ASSERT(!(g_edicts[source].s.renderfx & RF_HIDDEN));
        shd_call("SHD_HideSource");
        shd_call("SHD_RemoveSource");
        G_RunDeferredFrees();
        shd_tick(g_edicts + recipient, 8200, true);
        shd_tick(g_edicts + recipient, 10200, false);
    }
    shd_clear(&fix);
}

TEST(wc3_script_hidden_devotion, hidden_recipients_and_out_of_world_sources_are_ineligible) {
    shdFixture_t const fix = shd_setup();
    if (fix.source && fix.recipient) {
        shd_call("SHD_HideSource");
        shd_tick(fix.recipient, 700, true);
        /* Its last help runs for 4 s; no check of a source outside the world renews it. */
        G_SetUnitFlag(fix.source, UNIT_FLAG_TRAINING, true);
        shd_tick(fix.recipient, 2200, true);
        shd_tick(fix.recipient, 4700, false);
        G_SetUnitFlag(fix.source, UNIT_FLAG_TRAINING, false);
        edict_t *transport = alloc_test_unit(MAKEFOURCC('n', 'z', 'e', 'p'), 0, 0);
        cargo_t *hold = G_AddCargo(transport);
        hold->units[0] = fix.source;
        hold->count = 1;
        shd_tick(fix.recipient, 6200, false);
        hold->count = 0;
        T_ASSERT(unit_addstatus(fix.source, "Binv", 1));
        shd_tick(fix.recipient, 8200, false);
        heroabilitystatus_t *invis = unit_findstatus(fix.source, MAKEFOURCC('B', 'i', 'n', 'v'));
        T_NOT_NULL(invis);
        if (invis) unit_removestatus(fix.source, invis, STATUS_REMOVE_SCRIPT);
        shd_call("SHD_HideSource");
        shd_tick(fix.recipient, 8700, true);
        shd_call("SHD_HideRecipient");
        shd_tick(fix.recipient, 9200, false);
    }
    shd_clear(&fix);
}
#endif
