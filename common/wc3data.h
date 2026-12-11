#ifndef wc3data_h
#define wc3data_h

#include "shared.h"

/* Finding and checking the player's own Warcraft III files for the first-run setup (docs/first-run-setup.md). */

#define WC3DATA_MAX_FOUND 16

typedef struct {
    PATHSTR path;
    bool roc;          /* War3.mpq: Reign of Chaos plays */
    bool tft;          /* War3x.mpq too: The Frozen Throne plays */
    bool localized;    /* War3Local.mpq (and War3xLocal.mpq with TFT) present */
    bool reforged;     /* a Reforged (CASC) install without classic MPQs: not playable */
    bool old_patch;    /* War3Patch.mpq: patch 1.27 or older (1.28+ folded it into the main archives) */
    char version[32];  /* from .build.info when Battle.net installed it, e.g. "1.29.2.9232"; empty otherwise */
    char problem[200]; /* why it cannot play, or what is missing even though it can; empty when all is well */
    char where[40];    /* where it was found, for the setup list: "Battle.net", "Wine prefix", "SD card or USB" ... */
} wc3Data_t;

/* Inspect one folder. Returns true when it holds War3.mpq (so the game can start from it). `out` is filled either
 * way, so a Reforged folder or one without MPQs can be explained to the player. */
bool WC3Data_Probe(cstring_t dir, wc3Data_t *out);

/* Look in the usual install places for this OS (Battle.net, Wine/Lutris/Bottles/Heroic/Proton prefixes, removable
 * media, next to the executable). Fills `out` with playable folders first, then Reforged-only ones; returns the
 * count. Never scans whole disks. */
uint32_t WC3Data_Find(wc3Data_t *out, uint32_t max);

/* Outcome of checking a single MPQ archive header and length against disk size (common/wc3data.c). */
typedef enum { WC3_MPQ_OK, WC3_MPQ_MISSING, WC3_MPQ_NOT_MPQ, WC3_MPQ_TRUNCATED } wc3MpqState_t;

/* Check one archive in `dir` (matched case-insensitively) for an MPQ header and full on-disk length. */
wc3MpqState_t WC3Data_CheckMpq(cstring_t dir, cstring_t name, uint32_t *have_mb, uint32_t *want_mb);

/* The real path of one file in a Warcraft III folder, matched without regard to letter case ("War3.mpq" finds
 * "war3.mpq"). False when it is not there. */
bool WC3Data_ArchivePath(cstring_t dir, cstring_t name, string_t out, size_t out_size);

/* One line for the player about what a probed folder can run, e.g. "Reign of Chaos + The Frozen Throne (1.29.2)". */
void WC3Data_Describe(wc3Data_t const *data, string_t out, size_t out_size);

#endif
