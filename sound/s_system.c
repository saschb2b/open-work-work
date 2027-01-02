#include "s_local.h"

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>

#include <limits.h>

/* A file in memory, for the system's reads. */
typedef struct {
    uint8_t const *data;
    uint32_t size;
} systemFile_t;

static OSStatus S_SystemRead(void *ctx, SInt64 at, UInt32 want, void *out, UInt32 *got) {
    systemFile_t const *f = ctx;
    *got = at >= 0 && at < f->size ? MIN(want, f->size - (uint32_t)at) : 0;
    memcpy(out, f->data + (*got ? at : 0), *got);
    return noErr;
}

static SInt64 S_SystemSize(void *ctx) { return ((systemFile_t const *)ctx)->size; }

/* Every sample as mono PCM16 at the mixer's rate, the source's channels averaged as S_ResampleWav does. */
static sfxcache_t *S_SystemSamples(ExtAudioFileRef file) {
    enum { FRAMES = 4096 }; // sample frames read at a time
    AudioStreamBasicDescription in = { 0 }, out = { .mSampleRate = 44100, .mFormatID = kAudioFormatLinearPCM };
    UInt32 size = sizeof(in);
    sfxcache_t *sc = NULL, *grown;
    size_t length = 0;
    short *block;

    if (ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &size, &in) || !in.mChannelsPerFrame) return NULL;
    uint32_t const ch = in.mChannelsPerFrame;
    out.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    out.mFramesPerPacket = 1, out.mChannelsPerFrame = ch, out.mBitsPerChannel = 16;
    out.mBytesPerFrame = out.mBytesPerPacket = 2 * ch;
    if (ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(out), &out)) return NULL;
    if (!(block = malloc(FRAMES * 2 * ch))) return NULL;
    while (length < INT_MAX - FRAMES) {
        AudioBufferList list = { 1, { { ch, FRAMES * 2 * ch, block } } };
        UInt32 n = FRAMES;
        if (ExtAudioFileRead(file, &n, &list) || !n) break;
        if (!(grown = realloc(sc, sizeof(*sc) + (length + n) * sizeof(short)))) break;
        sc = grown;
        FOR_LOOP(i, n) {
            int sum = 0;
            FOR_LOOP(c, ch) sum += block[i * ch + c];
            sc->data[length++] = (short)(sum / (int)ch);
        }
    }
    free(block);
    if (sc) sc->length = (int)length, sc->loopstart = -1;
    return sc;
}

/* Ogg Vorbis and FLAC, which Reforged's sounds are, by the system's own decoder: no library of ours reads them. */
sfxcache_t *S_SystemDecode(uint8_t const *data, uint32_t size) {
    systemFile_t mem = { data, size };
    AudioFileID id = NULL;
    ExtAudioFileRef file = NULL;
    sfxcache_t *sc = NULL;

    if (AudioFileOpenWithCallbacks(&mem, S_SystemRead, NULL, S_SystemSize, NULL, 0, &id)) return NULL;
    if (!ExtAudioFileWrapAudioFileID(id, false, &file)) {
        sc = S_SystemSamples(file);
        ExtAudioFileDispose(file);
    }
    AudioFileClose(id);
    return sc;
}
#else
/* TODO: Ogg Vorbis and FLAC elsewhere. The caller then takes the classic recording and logs a sound that has none. */
sfxcache_t *S_SystemDecode(uint8_t const *data, uint32_t size) { return (void)data, (void)size, NULL; }
#endif
