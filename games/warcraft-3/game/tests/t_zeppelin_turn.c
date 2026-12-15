#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "t_zeppelin_fixture.h"

/* Start the probe's load order with the Zeppelin facing south and the passenger east. */
static edict_t *zt_start(zloFix_t *fix, float east) {
    zlo_setup(fix);
    level.time = 1000;
    edict_t *zep = zlo_zeppelin();
    edict_t *foot = zlo_unit(MAKEFOURCC('h','f','o','o'), east, 0, NULL, 31);
    zep->aiflags |= AI_FLYING;
    zep->facing = DEG2RAD(270.0f);
    zep->unitinfo.TurnSpeed = 0.5f;
    zep->unitinfo.PropWindow = DEG2RAD(61.0f);
    T_ASSERT(G_IssueUnitTargetOrder(zep, "load", foot, false, 0));
    return zep;
}

/* zeppelin-load.j z0 (#2180): ordered east at 1.00, the Zeppelin turns at 1.02 and 1.05,
 * starts flying at 1.08 and covers five units by 1.10. */
TEST(wc3_zeppelin_turn, load_waits_for_the_turn_before_flying) {
    zloFix_t fix;
    edict_t *zep = zt_start(&fix, 350);
    G_RunEntities();
    T_FEQ(Vector2_len(&zep->s.origin2), 0.0f, 0.01f);
    level.time += FRAMETIME;
    G_RunEntities();
    T_FEQ(zep->s.origin2.x, 5.4f, 0.5f);
    level.time += FRAMETIME;
    G_RunEntities();
    T_FEQ(zep->s.origin2.x, 32.4f, 0.5f);
    zlo_done(&fix);
}

/* The last step into Load's 159 reach must obey the same flight budget as a longer approach. */
TEST(wc3_zeppelin_turn, a_short_approach_cannot_skip_the_turn) {
    zloFix_t fix;
    edict_t *zep = zt_start(&fix, 175);
    G_RunEntities();
    level.time += FRAMETIME;
    G_RunEntities();
    T_FEQ(zep->s.origin2.x, 5.4f, 0.5f);
    T_EQ(G_GetCurrentOrderId(zep), G_OrderId("load"));
    level.time += FRAMETIME;
    G_RunEntities();
    T_EQ(G_GetCurrentOrderId(zep), 0u);
    zlo_done(&fix);
}
#endif
