#ifndef WC3_ATTACH_WORDS_H
#define WC3_ATTACH_WORDS_H

#include "common/shared.h"
#include <strings.h>

/* The words 1.29.2 knows in the name of a model's attachment point ("Hand Left Ref") and in what the data, a unit type
 * or a script asks for ("hand,left"). It compares their first four letters (Warcraft III.exe, table at 0x6db670). The
 * game module writes the asked name with them (units/effect_socket.c), the game's renderer finds the point
 * (renderer/r_socket.c). A new one must keep the four letters unique. */
#define WC3_ATTACH_KEY 4 // letters of a word that count
#define WC3_ATTACH_EXACT '=' // first letter of an asked name that only a point with these words and no others answers
#define WC3_ATTACH_UNKNOWN "?" // an asked first word 1.29.2 does not know, which no point answers
#define WC3_ATTACH_FIRST '*' // the whole asked name of art whose data names no point: the first one of the model's file

static cstring_t const wc3_attach_words[] = {
    "chest", "feet", "foot", "hand", "head", "origin", "overhead", "sprite", "weapon", "alternate", "left", "right",
    "mount", "rear", "smart", "first", "second", "third", "fourth", "fifth", "sixth", "small", "medium", "large", "gold",
    "rallypoint", "eattree",
};
#define WC3_ATTACH_WORDS (sizeof(wc3_attach_words) / sizeof(*wc3_attach_words)) // 27; each is a bit in the renderer

/* Index of the word that text begins with, -1 for none. Models spell theirs in any case, the asked ones count in lower
 * case only. */
static inline int WC3_AttachWord(cstring_t text, bool any_case) {
    FOR_LOOP(i, WC3_ATTACH_WORDS) {
        cstring_t const word = wc3_attach_words[i];
        if (!(any_case ? strncasecmp(text, word, WC3_ATTACH_KEY) : strncmp(text, word, WC3_ATTACH_KEY))) return (int)i;
    }
    return -1;
}

/* The words it knows in the name of a bone ("Bone_Head Alternate") and in the one a script gives SetUnitLookAt: whole
 * ones, in any case (table at 0x6db590). The game module writes the asked name with them (units/look_at.c), the game's
 * renderer finds the bone (renderer/mdx/r_mdx_aim.c). */
static cstring_t const wc3_bone_words[] = {
    "bone_chest", "bone_foot", "bone_hand", "bone_head", "bone_turret", "alternate", "left", "right", "mount", "smart",
};
#define WC3_BONE_WORDS (sizeof(wc3_bone_words) / sizeof(*wc3_bone_words)) // 10; each is a bit in the renderer
#define WC3_BONE_HEAD 3 // index; "bone_head", which it also takes for every asked word it does not know (0x6db06d)
#define WC3_BONE_TURRET 4 // index; "bone_turret", alone on the bone a tower turns to what it attacks (0xb19010)
#define WC3_BONE_ASKED_MAX 4 // words of an asked name; a script names one or two, a unit type adds one at most
#define WC3_BONE_BREAKS " \t\r\n\",;" // characters; between the words of a bone's name (0xe90604)

/* Takes the next word off a text: its index in wc3_bone_words, -1 for an unknown one. False at the end. */
static inline bool WC3_NextBoneWord(cstring_t *text, cstring_t breaks, int *word) {
    cstring_t const start = *text + strspn(*text, breaks);
    size_t const len = strcspn(start, breaks);
    *text = start + len, *word = -1;
    FOR_LOOP(i, WC3_BONE_WORDS)
        if (strlen(wc3_bone_words[i]) == len && !strncasecmp(start, wc3_bone_words[i], len)) *word = (int)i;
    return len > 0;
}

/* How well a name with the words of `own` answers the asked ones, each word a bit; 0 for not at all. It must have the
 * first. Then it is the asked words it has, the earlier the heavier, and among equals the fewer words nobody asked for.
 * 1.29.2 picks a point and a bone this way, the first in the file among equals (0x963760, 0x9630f0). */
static inline uint32_t WC3_NameRank(uint32_t own, uint32_t const *asked, uint32_t count) {
    uint32_t rank = 0, spare = own;
    if (!count || !(own & asked[0])) return 0;
    FOR_LOOP(i, count) rank = rank * 2 + ((own & asked[i]) != 0), spare &= ~asked[i];
    rank = rank * 32 + 31;
    for (; spare; spare &= spare - 1) rank--;
    return rank;
}

#endif
