#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "games/warcraft-3/common/w3_campaign.h"

/* war3campaign.w3f as World Editor 1.29.2 writes it, assembled field by field so the layout is pinned by the bytes,
 * not by the codec's own writer: a two-button campaign with variable difficulty and expansion maps. */
static uint8_t const w3n_info_bytes[] = {
    1, 0, 0, 0,                                  /* version */
    3, 0, 0, 0,                                  /* times saved */
    0xAB, 0x17, 0, 0,                            /* editor 6059 */
    'D', 'u', 'o', 0,                            /* name */
    'H', 'a', 'r', 'd', 0,                       /* difficulty */
    'O', 'W', 'W', 0,                            /* author */
    'T', 'w', 'o', ' ', 'm', 'a', 'p', 's', 0,   /* description */
    3, 0, 0, 0,                                  /* flags: variable difficulty, expansion maps */
    0xFF, 0xFF, 0xFF, 0xFF,                      /* background -1 */
    0,                                           /* custom background */
    'm', '.', 'b', 'l', 'p', 0,                  /* minimap */
    2, 0, 0, 0,                                  /* ambient sound preset 2 */
    0,                                           /* imported sound */
    1, 0, 0, 0,                                  /* fog style 1 */
    0, 0, 0x80, 0x3F, 0, 0, 0x20, 0x41,          /* fog start 1, end 10 */
    0, 0, 0, 0x3F,                               /* density 0.5 */
    10, 20, 30, 255,                             /* fog colour */
    1, 0, 0, 0,                                  /* race: orc */
    2, 0, 0, 0,                                  /* buttons */
    1, 0, 0, 0, 'I', 0, 'O', 'n', 'e', 0, 'A', '.', 'w', '3', 'x', 0,
    0, 0, 0, 0, 'I', 'I', 0, 'T', 'w', 'o', 0, 'B', '.', 'w', '3', 'x', 0,
    2, 0, 0, 0,                                  /* map files */
    0, 'A', '.', 'w', '3', 'x', 0,
    0, 'B', '.', 'w', '3', 'x', 0,
};

TEST(wc3_w3n_info, reads_every_field_of_a_world_editor_campaign_info_file) {
    char err[160] = "";
    w3nInfo_t *info = W3N_DecodeInfo(w3n_info_bytes, sizeof(w3n_info_bytes), err, sizeof(err));
    T_NOT_NULL(info);
    if (!info) return;
    T_EQ(info->saves, 3);
    T_EQ(info->editor, 6059);
    T_STREQ(info->name, "Duo");
    T_STREQ(info->difficulty, "Hard");
    T_STREQ(info->author, "OWW");
    T_STREQ(info->description, "Two maps");
    T_EQ(info->flags, W3N_VARIABLE_DIFFICULTY | W3N_EXPANSION_MAPS);
    T_EQ(info->background, -1);
    T_STREQ(info->minimap, "m.blp");
    T_EQ(info->ambient, 2);
    T_EQ(info->fog, 1);
    T_EQ(info->fogz[1], 10.0f);
    T_EQ(info->density, 0.5f);
    T_EQ(info->fogcolor[2], 30);
    T_EQ(info->race, 1);
    T_EQ(ARRAY_COUNT(info->buttons), 2);
    if (ARRAY_COUNT(info->buttons) == 2) {
        T_EQ(info->buttons[0].visible, 1);
        T_EQ(info->buttons[1].visible, 0);
        T_STREQ(info->buttons[1].chapter, "II");
        T_STREQ(info->buttons[1].title, "Two");
        T_STREQ(info->buttons[1].path, "B.w3x");
    }
    T_EQ(ARRAY_COUNT(info->maps), 2);
    if (ARRAY_COUNT(info->maps) == 2) T_STREQ(info->maps[1].path, "B.w3x");
    T_EQ(ARRAY_COUNT(info->tail), 0);
    W3N_FreeInfo(info);
}

TEST(wc3_w3n_info, writes_back_the_bytes_it_read) {
    char err[160] = "";
    w3nInfo_t *info = W3N_DecodeInfo(w3n_info_bytes, sizeof(w3n_info_bytes), err, sizeof(err));
    uint8_t *out = NULL;
    uint32_t size = 0;
    T_NOT_NULL(info);
    T_ASSERT(info && W3N_EncodeInfo(info, &out, &size, err, sizeof(err)));
    T_EQ(size, sizeof(w3n_info_bytes));
    T_ASSERT(out && size == sizeof(w3n_info_bytes) && !memcmp(out, w3n_info_bytes, size));
    free(out);
    W3N_FreeInfo(info);
}

TEST(wc3_w3n_info, refuses_another_version_and_a_cut_file) {
    uint8_t bytes[sizeof(w3n_info_bytes)];
    char err[160] = "";
    memcpy(bytes, w3n_info_bytes, sizeof(bytes));
    bytes[0] = 2; /* Reforged's later layouts are not version 1 */
    T_NULL(W3N_DecodeInfo(bytes, sizeof(bytes), err, sizeof(err)));
    T_ASSERT(err[0] != '\0');
    err[0] = '\0';
    T_NULL(W3N_DecodeInfo(w3n_info_bytes, sizeof(w3n_info_bytes) - 3, err, sizeof(err)));
    T_ASSERT(err[0] != '\0');
}
#endif
