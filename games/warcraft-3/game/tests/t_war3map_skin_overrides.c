#ifdef BZ_TESTS
/* Reforged 1.32+ war3mapSkin.w3* object override merging:
 * visual/text fields (unam, umdl, uico, anam, aart, atp1, abpx, ...) split into
 * war3mapSkin.w3u / .w3a / .w3t / .w3h / .w3q / .w3b / .w3d merge onto the
 * matching war3map.w3* entries and append skin-only entries. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "common/mpq.h"

void reset_entities(void);
void setup_test_world(void);

static void skin_put_u32(uint8_t **p, uint32_t v) { memcpy(*p, &v, 4); *p += 4; }
static void skin_put_str(uint8_t **p, cstring_t s) { size_t n = strlen(s) + 1; memcpy(*p, s, n); *p += n; }

static void skin_put_mod_int(uint8_t **p, bool extended, uint32_t field, uint32_t lvl, uint32_t ptr, uint32_t val) {
    skin_put_u32(p, field);
    skin_put_u32(p, mod_int);
    if (extended) { skin_put_u32(p, lvl); skin_put_u32(p, ptr); }
    skin_put_u32(p, val);
    skin_put_u32(p, 0);
}

static void skin_put_mod_str(uint8_t **p, bool extended, uint32_t field, uint32_t lvl, uint32_t ptr, cstring_t val) {
    skin_put_u32(p, field);
    skin_put_u32(p, mod_string);
    if (extended) { skin_put_u32(p, lvl); skin_put_u32(p, ptr); }
    skin_put_str(p, val);
    skin_put_u32(p, 0);
}

static void skin_put_obj_hdr(uint8_t **p, uint32_t orig, uint32_t custom, uint32_t mods) {
    skin_put_u32(p, orig);
    skin_put_u32(p, custom);
    skin_put_u32(p, 1); /* v3: 1 set */
    skin_put_u32(p, 0); /* set flag */
    skin_put_u32(p, mods);
}

TEST(wc3_war3map_skin, merges_skin_modifications_into_matching_and_skin_only_objects) {
    cstring_t path = Test_TempPath("war3map-skin-overrides.mpq");
    handle_t archive = NULL;
    uint8_t buf[512], *p;

    reset_entities();
    setup_test_world();
    if (!SFileCreateArchive(path, 0, 16, &archive)) { T_ASSERT(false); return; }

    /* war3map.w3u: custom e000 (from earc) with uhpm=1500. */
    p = buf;
    skin_put_u32(&p, 3); skin_put_u32(&p, 0); skin_put_u32(&p, 1);
    skin_put_obj_hdr(&p, MAKEFOURCC('e','a','r','c'), MAKEFOURCC('e','0','0','0'), 1);
    skin_put_mod_int(&p, false, MAKEFOURCC('u','h','p','m'), 0, 0, 1500);
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3u", buf, (uint32_t)(p - buf)));

    /* war3mapSkin.w3u: skin-only original hfoo (unam="Guard") + custom e000 (unam="Survivor Tower"). */
    p = buf;
    skin_put_u32(&p, 3); skin_put_u32(&p, 1);
    skin_put_obj_hdr(&p, MAKEFOURCC('h','f','o','o'), 0, 1);
    skin_put_mod_str(&p, false, MAKEFOURCC('u','n','a','m'), 0, 0, "Guard");
    skin_put_u32(&p, 1);
    skin_put_obj_hdr(&p, MAKEFOURCC('e','a','r','c'), MAKEFOURCC('e','0','0','0'), 1);
    skin_put_mod_str(&p, false, MAKEFOURCC('u','n','a','m'), 0, 0, "Survivor Tower");
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3mapSkin.w3u", buf, (uint32_t)(p - buf)));

    /* war3map.w3a: custom A001 (from AHhb) with amcs=25. */
    p = buf;
    skin_put_u32(&p, 3); skin_put_u32(&p, 0); skin_put_u32(&p, 1);
    skin_put_obj_hdr(&p, MAKEFOURCC('A','H','h','b'), MAKEFOURCC('A','0','0','1'), 1);
    skin_put_mod_int(&p, true, MAKEFOURCC('a','m','c','s'), 1, 0, 25);
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3a", buf, (uint32_t)(p - buf)));

    /* war3mapSkin.w3a: skin-only original Alit (amat="") + custom A001 (anam="Arcane Bolt", abpx=2). */
    p = buf;
    skin_put_u32(&p, 3); skin_put_u32(&p, 1);
    skin_put_obj_hdr(&p, MAKEFOURCC('A','l','i','t'), 0, 1);
    skin_put_mod_str(&p, true, MAKEFOURCC('a','m','a','t'), 0, 0, "");
    skin_put_u32(&p, 1);
    skin_put_obj_hdr(&p, MAKEFOURCC('A','H','h','b'), MAKEFOURCC('A','0','0','1'), 2);
    skin_put_mod_str(&p, true, MAKEFOURCC('a','n','a','m'), 0, 0, "Arcane Bolt");
    skin_put_mod_int(&p, true, MAKEFOURCC('a','b','p','x'), 0, 0, 2);
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3mapSkin.w3a", buf, (uint32_t)(p - buf)));

    T_ASSERT(SFileCloseArchive(archive));
    if (!SFileOpenArchive(path, 0, 0, &archive)) { T_ASSERT(false); return; }
    CM_ReadUnits(archive);
    CM_ReadAbilities(archive);
    SFileCloseArchive(archive);

    /* Units: 1 skin-only original (hfoo) + 1 merged custom (e000 with both uhpm and unam). */
    T_EQ(world.info.num_originalUnits, 1u);
    T_EQ(world.info.num_userCreatedUnits, 1u);
    if (world.info.num_userCreatedUnits == 1u)
        T_EQ(world.info.userCreatedUnits[0].numbeOfModifications, 2u);

    /* Abilities: 1 skin-only original (Alit) + 1 merged custom (A001 with amcs, anam, abpx). */
    T_EQ(world.info.num_originalAbilities, 1u);
    T_EQ(world.info.num_userCreatedAbilities, 1u);
    if (world.info.num_userCreatedAbilities == 1u)
        T_EQ(world.info.userCreatedAbilities[0].numbeOfModifications, 3u);

    /* Consumer layer sees both gameplay and skin edits on e000 and hfoo. */
    G_SetMapUnitOverrides(&world.info);
    T_FEQ(G_UnitBalance(MAKEFOURCC('e','0','0','0'))->baseHealth, 1500.0f, 0.01f);
    T_STREQ(G_UnitProfile(MAKEFOURCC('e','0','0','0'))->name, "Survivor Tower");
    T_STREQ(G_UnitProfile(MAKEFOURCC('h','f','o','o'))->name, "Guard");
    G_SetMapUnitOverrides(NULL);
    {
        uint32_t *counts[4] = {
            &world.info.num_originalUnits, &world.info.num_userCreatedUnits,
            &world.info.num_originalAbilities, &world.info.num_userCreatedAbilities,
        };
        unitData_t **lists[4] = {
            &world.info.originalUnits, &world.info.userCreatedUnits,
            &world.info.originalAbilities, &world.info.userCreatedAbilities,
        };
        FOR_LOOP(k, 4) {
            FOR_LOOP(i, *counts[k]) {
                FOR_LOOP(j, (*lists[k])[i].numbeOfModifications)
                    gi.MemFree((*lists[k])[i].modifications[j].data);
                gi.MemFree((*lists[k])[i].modifications);
            }
            gi.MemFree(*lists[k]);
            *lists[k] = NULL;
            *counts[k] = 0;
        }
    }
}
#endif
