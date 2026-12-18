/* test_renderer_attachment_frame.inc — MDX child attachment frame mapping for BirthLink/BirthAttachment
 * models (#2784). Retail 1.29.2 maps Tree of Life's "Birth Alternate" (66667..126667) into NEBirth.mdx's
 * "Birth" (0..60000) and Entangled Gold Mine's "Stand Work" into EntangleWisp.mdx's "stand" (33..700).
 * Included from test_renderer_game.c. */

TEST(renderer_game, attachment_frame_maps_birth_alternate_and_stand_work_into_child_sequences) {
    mdxSequence_t tree_seqs[] = {
        { .name = "Stand Upgrade First Second", .interval = { 333, 2333 }, .flags = 0 },
        { .name = "Birth Alternate", .interval = { 66667, 126667 }, .flags = 1 },
    };
    mdxSequence_t ne_birth_seqs[] = {
        { .name = "Birth", .interval = { 0, 60000 }, .flags = 1 },
    };
    mdxSequence_t ziggurat_seqs[] = {
        { .name = "Birth", .interval = { 33, 60000 }, .flags = 1 },
        { .name = "Stand", .interval = { 66667, 70000 }, .flags = 0 },
    };
    mdxSequence_t u_birth_seqs[] = {
        { .name = "Birth", .interval = { 3333, 63333 }, .flags = 1 },
    };
    mdxSequence_t mine_seqs[] = {
        { .name = "Birth", .interval = { 0, 60000 }, .flags = 1 },
        { .name = "Stand Work", .interval = { 62000, 66000 }, .flags = 0 },
    };
    mdxSequence_t wisp_seqs[] = {
        { .name = "stand", .interval = { 33, 700 }, .flags = 0 },
    };
    mdxModel_t tree = { .sequences = tree_seqs, .num_sequences = 2 };
    mdxModel_t ne_birth = { .sequences = ne_birth_seqs, .num_sequences = 1 };
    mdxModel_t ziggurat = { .sequences = ziggurat_seqs, .num_sequences = 2 };
    mdxModel_t u_birth = { .sequences = u_birth_seqs, .num_sequences = 1 };
    mdxModel_t mine = { .sequences = mine_seqs, .num_sequences = 2 };
    mdxModel_t wisp = { .sequences = wisp_seqs, .num_sequences = 1 };

    /* Tree of Life "Birth Alternate" (66667..126667) maps proportionally into NEBirth "Birth" (0..60000). */
    T_EQ(R_W3AttachmentFrame(&tree, &ne_birth, 66667), 0u);
    T_EQ(R_W3AttachmentFrame(&tree, &ne_birth, 72667), 6000u);
    T_EQ(R_W3AttachmentFrame(&tree, &ne_birth, 96667), 30000u);
    T_EQ(R_W3AttachmentFrame(&tree, &ne_birth, 120667), 54000u);

    /* Undead Ziggurat "Birth" (33..60000) maps proportionally into UBirth "Birth" (3333..63333). */
    T_EQ(R_W3AttachmentFrame(&ziggurat, &u_birth, 33), 3333u);
    T_EQ(R_W3AttachmentFrame(&ziggurat, &u_birth, 30016), 33332u);

    /* Entangled Gold Mine "Stand Work" (62000..66000) wraps cleanly into EntangleWisp "stand" (33..700). */
    {
        uint32_t const f0 = R_W3AttachmentFrame(&mine, &wisp, 62000);
        uint32_t const f1 = R_W3AttachmentFrame(&mine, &wisp, 62300);
        uint32_t const f2 = R_W3AttachmentFrame(&mine, &wisp, 63000);
        T_EQ(f0, 33u);
        T_EQ(f1, 333u);
        T_ASSERT(f2 >= 33u && f2 < 700u);
    }
}
