#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/hud_local.h"

static bool msp_seen, msp_lit;

static void msp_capture(pfWriteType_t type, void const *value) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = value;
    if (!frame->onclick || strcmp(frame->onclick, "button Amil")) return;
    msp_seen = true;
    msp_lit = frame->flagsvalue & UIFLAG_ABILITY_ENGAGED;
}

TEST(wc3_militia_spawn, alternate_form_starts_once_and_back_to_work_is_unlit) {
    static UnitAbilities_t const skills = { .abilList = "Amil" };
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\nC;X6;K\"Dur1\"\n"
        "C;Y2;X1;K\"Amil\"\nC;X2;K\"Amil\"\nC;X3;K1\nC;X4;K\"hpea\"\nC;X5;K\"hmil\"\nC;X6;K12\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(
        "[Amil]\nArt=BTNCallToArms.blp\nButtonpos=1,2\nUnart=BTNBacktoWork.blp\nUnbuttonpos=2,2\n"));
    edict_t *unit = alloc_test_unit(FS_SLKKey("hmil"), 0, 0);
    edict_t *worker = alloc_test_unit(FS_SLKKey("hpea"), 200, 0);
    unit->data.UnitAbilities = worker->data.UnitAbilities = &skills;
    S_UnitAbilityEvent(worker, A_UNIT_INIT);
    T_NULL(unit_findtimedbarstatus(worker));
    S_UnitAbilityEvent(unit, A_UNIT_INIT);
    heroabilitystatus_t const *bar = unit_findtimedbarstatus(unit);
    T_NOT_NULL(bar);
    if (bar) {
        T_EQ(bar->code, FS_SLKKey("Bmil"));
        T_EQ(bar->duration_ms, 12000);
        level.time += 6000;
        S_UnitAbilityEvent(unit, A_UNIT_INIT);
        T_FEQ(unit_statusremainingfraction(bar), 0.5f, 0.001f);
    }
    gameCommandButton_t button;
    T_ASSERT(G_BuildCommandButton(unit, "Amil", false, 0, &button));
    T_ASSERT(button.engaged);
    __typeof__(gi.Write) write = gi.Write;
    gi.Write = msp_capture;
    msp_seen = msp_lit = false;
    UI_WriteStart(LAYER_COMMANDBAR);
    UI_WriteCommandButtonFrame(&button);
    UI_WriteEnd(G_GetPlayerEntityByNumber(0));
    gi.Write = write;
    T_ASSERT(msp_seen && !msp_lit);
    G_TestPopAbilityConfig();
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
}
#endif
