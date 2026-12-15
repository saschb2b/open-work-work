#include "g_local.h"
#include "g_unitrow.h"
#include "jass/jass.h"
#include "audio/script_playback.h"
#include "audio/sound_handle.h"

enum { SCRIPT_SOUND_FADE_STEP_MS = 100 };

typedef struct {
    soundPlayback_t playback;
    double elapsed;
    uint32_t updated;
    uint32_t stopping;
    bool fading;
} scriptPlayback_t;

typedef struct {
    uint32_t time;
    uint32_t group;
} scriptSoundFrame_t;

static scriptSoundFrame_t file_starts[MAX_SOUNDS];
static uint32_t pitch_seed;

/* Registry rebuilds on load must not replay the original pitch sequence. */
void G_SeedScriptPitch(uint32_t seed) { pitch_seed = seed; }

void G_ResetScriptPlayback(void) {
    memset(file_starts, 0, sizeof(file_starts));
}

static scriptPlayback_t *G_ScriptSoundState(jass_t *j, bool create) {
    return jass_ownedhandletransient(j, 1, "sound", create ? sizeof(scriptPlayback_t) : 0);
}

/* A raw sound given the same row's parameters keeps its own pitch. Match whole catalog flags. */
static UnitAckSounds_t const *G_VariedLabel(gsound_t const *sound) {
    if (!sound->creationLabel[0]) return NULL;
    UnitAckSounds_t const *row = G_KeyedSound(sound->creationLabel);
    if (!row || !isfinite(row->PitchVariance) || row->PitchVariance <= 0) return NULL;
    char flag[32];
    for (unsigned i = 0; G_CsvToken(row->Flags, i, flag, sizeof(flag)); i++)
        if (!strcmp(flag, "RANDOMPITCH")) return row;
    return NULL;
}

/* One independent draw per handle, shared by aliases. Retail's spread is additive, even away from
 * pitch 1. Use the high bits of a private LCG so audio never advances either simulation stream. */
static float G_VaryPitch(UnitAckSounds_t const *row) {
    float const base = isfinite(row->Pitch) && row->Pitch > 0 ? row->Pitch : 1.0f;
    pitch_seed = pitch_seed * 1664525u + 1013904223u;
    float const rate = base + row->PitchVariance * ((pitch_seed >> 8) / 8388608.0f - 1.0f);
    if (isfinite(rate) && rate > 0) return rate;
    fprintf(stderr, "WC3 sound %s: invalid varied pitch %g, using %g\n", row->name, rate, base);
    return base;
}

/* The constructor's result is on top of the VM stack. Only the transient playback owns the draw. */
void G_InitScriptLabelPitch(jass_t *j, gsound_t const *sound) {
    UnitAckSounds_t const *row = G_VariedLabel(sound);
    if (!row) return;
    scriptPlayback_t *state = jass_ownedhandletransient(j, -1, "sound", sizeof(*state));
    if (state) state->playback.rate = G_VaryPitch(row);
}

static void G_SendScriptSoundControl(edict_t *recipient) {
    if (recipient) gi.unicast(recipient);
    else gi.multicast(NULL, MULTICAST_ALL_R);
}

static void G_WriteScriptSoundControl(soundPlayback_t const *playback, int operation) {
    gi.Write(PF_BYTE, &(int32_t){ svc_sound_control });
    gi.Write(PF_BYTE, &(int32_t){ operation });
    gi.Write(PF_LONG, &playback->group);
    gi.Write(PF_LONG, &playback->sequence);
}

static edict_t *G_ScriptSoundRecipient(void) {
    edict_t *recipient = currentplayer ? PLAYER_ENT(currentplayer) : NULL;
    return recipient && recipient->client && recipient->client->connected ? recipient : NULL;
}

/* The asset duration remains in source time; accrue only the portion already played at the old rate. */
static double G_ScriptSoundElapsed(scriptPlayback_t const *state) {
    return state->elapsed + (double)(G_Time() - state->updated) * state->playback.rate;
}

void G_SetScriptSoundPitch(jass_t *j, gsound_t *sound, float pitch) {
    if (sound->ambient || !isfinite(pitch) || pitch <= 0 || pitch == 1) return;
    /* A varied label retained its own rate even through a live setter and restart (#2655). */
    if (G_VariedLabel(sound)) return;
    edict_t *recipient = G_ScriptSoundRecipient();
    if (currentplayer && !recipient) return;
    scriptPlayback_t *state = G_ScriptSoundState(j, true);
    if (!state || state->playback.rate == pitch) return;
    if (state->playback.group) {
        state->elapsed = G_ScriptSoundElapsed(state);
        state->updated = G_Time();
        G_WriteScriptSoundControl(&state->playback, SOUND_CONTROL_RATE);
        gi.Write(PF_FLOAT, &pitch);
        G_SendScriptSoundControl(recipient);
    }
    state->playback.rate = pitch;
}

bool G_ScriptSoundIsPlaying(jass_t *j, gsound_t *sound) {
    scriptPlayback_t const *state = G_ScriptSoundState(j, false);
    if (!state || !state->playback.sequence) return G_JassSoundIsPlaying(sound);
    if (!sound || !sound->started) return false;
    int32_t const length = G_JassSoundLength(sound);
    return length > 0 && (!state->fading || (int32_t)(G_Time() - state->stopping) < 0) &&
           (sound->looping || G_ScriptSoundElapsed(state) < length);
}

void G_SeekScriptSound(jass_t *j, gsound_t *sound, int32_t position) {
    if (position < 0 || !sound->started || sound->ambient) return;
    edict_t *recipient = G_ScriptSoundRecipient();
    if (currentplayer && !recipient) return;
    scriptPlayback_t *state = G_ScriptSoundState(j, false);
    if (!state || !state->playback.group || state->fading) return;
    int32_t const length = G_JassSoundLength(sound);
    /* A loop still accepts source offsets after wrapping. Only a one-shot expires at the first end. */
    if (position >= length || (!sound->looping && G_ScriptSoundElapsed(state) >= length)) return;

    G_WriteScriptSoundControl(&state->playback, SOUND_CONTROL_SEEK);
    gi.Write(PF_LONG, &position);
    G_SendScriptSoundControl(recipient);
    /* A player-local presentation command leaves the shared JASS clock alone. */
    if (!recipient) {
        state->elapsed = position;
        state->updated = G_Time();
    }
}

void G_StartScriptSound(jass_t *j, gsound_t *sound) {
    edict_t *recipient = G_ScriptSoundRecipient();
    if (currentplayer && !recipient) return;
    if (!sound->fileName[0]) return;
    scriptPlayback_t *state = G_ScriptSoundState(j, true);
    if (!state) return;
    float base_rate = 1.0f;
    if (!state->playback.sequence) sound->soundIndex = G_ResolveScriptSoundSource(sound, &base_rate);
    int const index = sound->soundIndex;
    if (index <= 0 || index >= MAX_SOUNDS) return;
    soundPolicy_t const *registered = G_SoundIndexPolicy(index);
    /* Warm raw one-shots sent together admit their first start. The other measured playback paths keep their
     * existing policies. An explicit stop permits that handle to restart in the same frame. */
    scriptSoundFrame_t *frame = !recipient && !sound->looping && !sound->is3D && !registered ? &file_starts[index] : NULL;
    if (frame && frame->group && frame->time == G_Time() &&
        (frame->group != state->playback.group || (sound->started && !state->fading))) return;
    /* A later StartSound on the same live one-shot used to stack a voice and reset its clock. Retail
     * ignores it, leaving the file available to another handle and allowing a restart after StopSound. */
    if (frame && state->playback.sequence && sound->started && !state->fading && G_ScriptSoundIsPlaying(j, sound))
        return;
    if (state->playback.sequence == UINT32_MAX) {
        fprintf(stderr, "WC3 sound: exhausted start sequences for %s\n", sound->fileName);
        return;
    }
    state->playback.sequence++;
    if (!state->playback.rate) {
        /* Loading restores the label without running its constructor. Draw once on first use. */
        UnitAckSounds_t const *row = G_VariedLabel(sound);
        state->playback.rate = row ? G_VaryPitch(row) : base_rate;
    }
    state->playback.flags = sound->looping ? SOUND_PLAYBACK_LOOP : 0;
    state->updated = G_Time();
    state->elapsed = 0;
    state->fading = false;

    jassSoundPlayback_t start;
    G_JassSoundPlayback(sound, &start);
    edict_t *emitter = recipient ? recipient : start.emitter;
    soundPolicy_t policy;
    if (registered) {
        policy = *registered;
        policy.user = emitter ? emitter->s.number : 0;
    }
    GI_EmitSoundPlayback(&gi, start.positioned ? &start.origin : NULL, emitter,
                         CHAN_RELIABLE | (recipient ? CHAN_OWNER : 0), index, start.volume,
                         sound->is3D ? 1.0f : 0.0f, 0, registered ? &policy : NULL, &state->playback);
    if (frame) *frame = (scriptSoundFrame_t){ G_Time(), state->playback.group };
    G_JassSoundMarkStarted(sound);
}

/* Script fades step through authored volume levels. Recover the level from the descriptor (including a loaded one)
 * and send ratios so the mixer can apply an envelope without knowing the game's volume scale. */
static unsigned G_ScriptSoundFade(gsound_t const *sound, uint8_t *gains) {
    int level = 0;
    while (level < 127 && G_JassSoundGainForVolume(level) < sound->volume) level++;
    unsigned count = 0;
    for (level -= sound->fadeOutRate; level > 0; level -= sound->fadeOutRate) {
        float const gain = G_JassSoundGainForVolume(level) / sound->volume;
        gains[count++] = lroundf(UINT8_MAX * gain);
    }
    return count;
}

void G_StopScriptSound(jass_t *j, gsound_t *sound, bool kill_when_done, bool fade) {
    edict_t *recipient = G_ScriptSoundRecipient();
    if (currentplayer && !recipient) return;
    scriptPlayback_t *state = G_ScriptSoundState(j, false);
    if (fade && sound->fadeOutRate <= 0) {
        if (kill_when_done) jass_invalidateownedhandle(j, 1, "sound");
        return;
    }
    if (state && state->playback.group) {
        uint8_t gains[SOUND_MAX_FADE_STEPS];
        unsigned const count = fade ? G_ScriptSoundFade(sound, gains) : 0;
        G_WriteScriptSoundControl(&state->playback, SOUND_CONTROL_STOP);
        gi.Write(PF_SHORT, &(int32_t){ count ? SCRIPT_SOUND_FADE_STEP_MS : 0 });
        gi.Write(PF_BYTE, &(int32_t){ count });
        FOR_LOOP(i, count) gi.Write(PF_BYTE, &(int32_t){ gains[i] });
        G_SendScriptSoundControl(recipient);
        if (fade && !kill_when_done) {
            state->stopping = G_Time() + (count + 1) * SCRIPT_SOUND_FADE_STEP_MS;
            state->fading = true;
            return;
        }
    }
    sound->started = false;
    if (kill_when_done) jass_invalidateownedhandle(j, 1, "sound");
}
