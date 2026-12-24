#ifdef BZ_TESTS
/*
 * t_sound_bus.c — which volume bus a game sound plays on.
 *
 * The Sound options give speech and interface sounds volumes of their own: the game marks a sound with the policy
 * flag SOUND_VOICE or SOUND_INTERFACE. The catalog a sound's label comes from decides it: UI\SoundInfo\
 * DialogSounds.slk (every campaign transmission and cinematic line, set on the map's sound by
 * SetSoundParamsFromLabel) is speech, UISounds.slk (clicks, errors, "Not enough gold", quest and alert sounds) is the
 * interface. Covered: a UI sound the game plays for its player, a map's dialogue made with CreateSound and
 * SetSoundParamsFromLabel and one made with CreateSoundFromLabel, and a sound of neither catalog, which stays on the
 * effects bus.
 */
#include "test.h"
#include "t_utils.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

#define SB_INDEX 91 // sound index the stand-in registry gives the interface file; dialogue 92, others 93

typedef struct { uint32_t calls; uint16_t flags; int index; } busCapture_t;
static busCapture_t sb_seen;

static int sb_sound_index(cstring_t path) {
    return strstr(path, "Interface") ? SB_INDEX : strstr(path, "Dialogue") ? SB_INDEX + 1 : SB_INDEX + 2;
}
static int sb_sound_alias(cstring_t path, cstring_t alias) { (void)alias; return sb_sound_index(path); }
static void sb_policy(vec3_t const *origin, edict_t *ent, int channel, int index, float volume, float atten,
                      float ofs, soundPolicy_t const *policy) {
    (void)origin; (void)ent; (void)channel; (void)volume; (void)atten; (void)ofs;
    sb_seen = (busCapture_t){ sb_seen.calls + 1, policy->flags, index };
}
static void sb_plain(edict_t *ent, int channel, int index, float volume, float atten, float ofs) {
    (void)ent; (void)channel; (void)volume; (void)atten; (void)ofs;
    sb_seen = (busCapture_t){ sb_seen.calls + 1, 0, index };
}
static void sb_positioned(vec3_t const *origin, edict_t *ent, int channel, int index, float volume, float atten,
                          float ofs) {
    (void)origin;
    sb_plain(ent, channel, index, volume, atten, ofs);
}

typedef struct { slkTestData_t *ui, *uiold, *dlg, *dlgold, *amb, *ambold; gameTestMedia_t media; } busFix_t;

/* One row in each catalog, shaped as retail's: DialogSounds has no Channel and '|' between its flags. The other
 * catalogs part them by commas, one of retail's rows with a blank behind it. UISounds has two more: one with the number
 * 0 for its flags, as many of retail's rows there, and one with a misspelled word. */
static void sb_setup(busFix_t *fix) {
    static char const ui[] =
        "ID;PWXL;N;E\n"
        "B;X6;Y4;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y1;X5;K\"Channel\"\nC;Y1;X6;K\"Flags\"\n"
        "C;Y2;X1;K\"TestClick\"\nC;Y2;X2;K\"Click.wav\"\nC;Y2;X3;K\"Sound\\Interface\\\"\nC;Y2;X4;K127\nC;Y2;X5;K\"8\"\n"
        "C;Y2;X6;K\"WANT3D, ChannelFullPreempt,NODUPLICATES\"\n"
        "C;Y3;X1;K\"TestUpkeep\"\nC;Y3;X2;K\"Upkeep.wav\"\nC;Y3;X3;K\"Sound\\Interface\\\"\nC;Y3;X4;K127\nC;Y3;X5;K\"8\"\n"
        "C;Y3;X6;K0\n"
        "C;Y4;X1;K\"TestTypo\"\nC;Y4;X2;K\"Typo.wav\"\nC;Y4;X3;K\"Sound\\Interface\\\"\nC;Y4;X4;K127\nC;Y4;X5;K\"8\"\n"
        "C;Y4;X6;K\"NODUPLICATE\"\n"
        "E\n";
    static char const dialog[] =
        "ID;PWXL;N;E\n"
        "B;X5;Y2;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y1;X5;K\"Flags\"\n"
        "C;Y2;X1;K\"T01Arthas01\"\nC;Y2;X2;K\"T01Arthas01.mp3\"\nC;Y2;X3;K\"Sound\\Dialogue\\Test\\\"\nC;Y2;X4;K120\n"
        "C;Y2;X5;K\"CHANNELFULLPREEMPT|LISTFULLPREEMPT\"\n"
        "E\n";
    static char const ambience[] =
        "ID;PWXL;N;E\n"
        "B;X4;Y2;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestRooster\"\nC;Y2;X2;K\"Rooster.wav\"\nC;Y2;X3;K\"Sound\\Time\\\"\nC;Y2;X4;K32\n"
        "E\n";
    reset_entities(); setup_test_world();
    fix->media = game_test_media;
    game_test_media.SoundIndex = sb_sound_index;
    game_test_media.SoundIndexAlias = sb_sound_alias;
    game_test_media.SoundPolicy = sb_policy;
    game_test_media.Sound = sb_plain;
    game_test_media.PositionedSound = sb_positioned;
    fix->ui = parse_slk_string(ui); fix->uiold = G_SetSLKRows("UISounds", fix->ui);
    fix->dlg = parse_slk_string(dialog); fix->dlgold = G_SetSLKRows("DialogSounds", fix->dlg);
    fix->amb = parse_slk_string(ambience); fix->ambold = G_SetSLKRows("AmbienceSounds", fix->amb);
    g_edicts[0].client->connected = true;
    sb_seen = (busCapture_t){ 0 };
}

static void sb_done(busFix_t *fix) {
    G_SetSLKRows("UISounds", fix->uiold); free_slk_rows(fix->ui);
    G_SetSLKRows("DialogSounds", fix->dlgold); free_slk_rows(fix->dlg);
    G_SetSLKRows("AmbienceSounds", fix->ambold); free_slk_rows(fix->amb);
    game_test_media = fix->media;
}

TEST(wc3_sound_bus, ui_sound_for_a_player_is_an_interface_sound) {
    busFix_t fix;

    sb_setup(&fix);
    G_PlayUISoundForPlayer(&g_edicts[0], "TestClick");
    T_EQ(sb_seen.calls, 1u);
    T_EQ(sb_seen.index, SB_INDEX);
    T_ASSERT(sb_seen.flags & SOUND_INTERFACE);
    T_ASSERT(!(sb_seen.flags & SOUND_VOICE));
    sb_done(&fix);
}

/* 1.29.2 ends a word of Flags at a blank or a comma and reads it whatever its case, but not at the '|' that the rows of
 * DialogSounds.slk have: their CHANNELFULLPREEMPT|LISTFULLPREEMPT is one word it has no flag for (#2927). */
TEST(wc3_sound_bus, a_flag_ends_at_a_blank_or_a_comma_and_not_at_a_bar) {
    busFix_t fix;

    sb_setup(&fix);
    G_PlayUISoundForPlayer(&g_edicts[0], "TestClick");
    T_EQ(sb_seen.flags & (SOUND_CHANNEL_PREEMPT | SOUND_NO_DUPLICATES), SOUND_CHANNEL_PREEMPT | SOUND_NO_DUPLICATES);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call StartSound(CreateSoundFromLabel(\"T01Arthas01\", false, false, false, 10, 10))\n"
        "endfunction\n"));
    T_EQ(sb_seen.calls, 2u);
    T_EQ(sb_seen.flags & (SOUND_CHANNEL_PREEMPT | SOUND_LIST_PREEMPT), 0);
    sb_done(&fix);
}

/* 58 of the 134 rows of 1.29.2's UISounds.slk have the number 0 where the others name their flags. Every such sound put
 * "unknown flag '0'" into the log each time it played. A word that is in no stock row is still named there. */
TEST(wc3_sound_bus, the_number_0_is_no_unknown_flag) {
    busFix_t fix;

    sb_setup(&fix);
    T_ASSERT(test_log_begin());
    G_PlayUISoundForPlayer(&g_edicts[0], "TestUpkeep");
    uint16_t const flags = sb_seen.flags;
    G_PlayUISoundForPlayer(&g_edicts[0], "TestTypo");
    cstring_t const log = test_log_end();
    T_EQ(sb_seen.calls, 2u);
    T_EQ(flags, SOUND_INTERFACE);
    T_STREQ(log, "WC3 sound TestTypo: unknown flag 'NODUPLICATE'\n");
    sb_done(&fix);
}

/* World Editor's war3map.j: CreateSound of the dialogue file, then SetSoundParamsFromLabel with its label. */
TEST(wc3_sound_bus, map_dialogue_with_a_dialog_label_is_speech) {
    busFix_t fix;

    sb_setup(&fix);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local sound s = CreateSound(\"Sound\\\\Dialogue\\\\Test\\\\T01Arthas01.mp3\", false, false, false, 10, 10, "
        "\"DefaultEAXON\")\n"
        "  call SetSoundParamsFromLabel(s, \"T01Arthas01\")\n"
        "  call StartSound(s)\n"
        "  call StartSound(CreateSoundFromLabel(\"T01Arthas01\", false, false, false, 10, 10))\n"
        "endfunction\n"));
    T_EQ(sb_seen.calls, 2u);
    T_ASSERT(sb_seen.flags & SOUND_VOICE);
    T_ASSERT(!(sb_seen.flags & SOUND_INTERFACE));
    sb_done(&fix);
}

/* The first StartSound above is checked on its own here, and a label of neither catalog keeps the effects bus. */
TEST(wc3_sound_bus, params_from_label_alone_marks_speech_and_other_labels_stay_effects) {
    busFix_t fix;

    sb_setup(&fix);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local sound s = CreateSound(\"Sound\\\\Dialogue\\\\Test\\\\T01Arthas01.mp3\", false, false, false, 10, 10, "
        "\"DefaultEAXON\")\n"
        "  call SetSoundParamsFromLabel(s, \"T01Arthas01\")\n"
        "  call StartSound(s)\n"
        "endfunction\n"));
    T_EQ(sb_seen.calls, 1u);
    T_ASSERT(sb_seen.flags & SOUND_VOICE);
    sb_seen = (busCapture_t){ 0 };
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call StartSound(CreateSoundFromLabel(\"TestRooster\", false, false, false, 10, 10))\n"
        "endfunction\n"));
    T_EQ(sb_seen.calls, 1u);
    T_ASSERT(!(sb_seen.flags & (SOUND_VOICE | SOUND_INTERFACE)));
    sb_done(&fix);
}

#endif
